#include "Foliage/MWMistletoeTreePlacement.h"

#include "CollisionQueryParams.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "FGFoliageResourceUserData.h"
#include "FGFoliageRemovalSubsystem.h"
#include "Math/RandomStream.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"
#if WITH_EDITOR
#include "UObject/UnrealType.h"
#endif

namespace
{
	uint32 MixUint32(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x85EBCA6Bu;
		Value ^= Value >> 13;
		Value *= 0xC2B2AE35u;
		Value ^= Value >> 16;
		return Value;
	}

	// Explicit exclusions for non-deciduous foliage and non-canopy sub-parts under Foliage/Trees/.
	const TCHAR* const ExcludedTreeTokens[] = {
		TEXT("Palm"),
		TEXT("Bamboo"),
		TEXT("Pine"),
		TEXT("Cypress"),
		TEXT("DeadSwamp"),
		TEXT("SwampTree"),
		TEXT("Stump"),
		TEXT("Banana"),
		TEXT("Funnel"),
		TEXT("SnailBottom"),
		TEXT("SnakeLegs"),
		TEXT("Uppochner"),
		TEXT("Leaves"),
		TEXT("Bulb")
	};

	// Broadleaf deciduous tree species verified against Content/FactoryGame/World/Environment/Foliage/Trees/.
	// Includes both directory names (e.g. HuegelainenTree) and static mesh names (e.g. SM_BalloonTree_01).
	const TCHAR* const WhitelistedDeciduousTokens[] = {
		TEXT("AmberTree"),
		TEXT("DioTree"),
		TEXT("DiospyrosTree"),
		TEXT("GreenTree"),
		TEXT("HuegelainenTree"),
		TEXT("SM_BalloonTree"),
		TEXT("Kapok"),
		TEXT("Mangrove"),
		TEXT("PollenTree"),
		TEXT("PurpleTree_01"),
		TEXT("PurpleTree_02"),
		TEXT("TitanTree")
	};

	struct FMWBranchAnchor
	{
		FVector LocalPosition = FVector::ZeroVector;
		FVector LocalNormal = FVector::UpVector;
	};

#include "MWMistletoeTreeBranchAnchors.inl"

	bool IsFoliageLeafMaterialName(const FString& Name)
	{
		static const TCHAR* const LeafTokens[] = {
			TEXT("Leaf"),
			TEXT("Leaves"),
			TEXT("Foliage"),
			TEXT("Frond"),
			TEXT("Crown"),
			TEXT("Mushroom")
		};

		for (const TCHAR* Token : LeafTokens)
		{
			if (Name.Contains(Token, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}

		return false;
	}

	FQuat BuildNormalAlignedRotation(const FVector& SurfaceNormal, const FVector& ReferenceForward)
	{
		const FVector AlignUp = SurfaceNormal.IsNearlyZero() ? FVector::UpVector : SurfaceNormal.GetSafeNormal();
		FVector Forward = ReferenceForward.IsNearlyZero() ? FVector::ForwardVector : ReferenceForward.GetSafeNormal();
		if (FMath::Abs(FVector::DotProduct(AlignUp, Forward)) > 0.99f)
		{
			Forward = (FMath::Abs(AlignUp.Z) > 0.99f) ? FVector::ForwardVector : FVector::UpVector;
		}

		return FRotationMatrix::MakeFromZX(AlignUp, Forward).ToQuat().GetNormalized();
	}

	FQuat ComputeOutwardCanopyRotation(const FVector& RadialDirection, float AzimuthRad, FRandomStream& Stream)
	{
		const FVector OutwardNormal = (RadialDirection + FVector(0.0, 0.0, Stream.FRandRange(0.25f, 0.55f))).GetSafeNormal();
		const float SpinYaw = FMath::UnwindDegrees(FMath::RadiansToDegrees(AzimuthRad) + Stream.FRandRange(-45.0f, 45.0f));
		const FVector RefForward(FMath::Cos(FMath::DegreesToRadians(SpinYaw)), FMath::Sin(FMath::DegreesToRadians(SpinYaw)), 0.0);
		return BuildNormalAlignedRotation(OutwardNormal, RefForward);
	}

	void ExtractBranchAnchorsForMesh(const UStaticMesh* StaticMesh, TArray<FMWBranchAnchor>& OutAnchors)
	{
		OutAnchors.Reset();
		if (!StaticMesh)
		{
			return;
		}

		const FBox LocalBounds = StaticMesh->GetBoundingBox();
		const double LocalHeight = LocalBounds.Max.Z - LocalBounds.Min.Z;
		if (!LocalBounds.IsValid || LocalHeight <= 10.0)
		{
			return;
		}

		const FVector LocalExtent = LocalBounds.GetExtent();
		const double LocalRadiusXY = 0.5 * (LocalExtent.X + LocalExtent.Y);
		const double MinZ = LocalBounds.Min.Z + LocalHeight * 0.45;
		const double MaxZ = LocalBounds.Min.Z + LocalHeight * 0.85;
		const double MinSepSq = FMath::Square(FMath::Max(60.0, LocalRadiusXY * 0.22));
		constexpr int32 MaxAnchors = 16;

		auto TryAddAnchor = [&](const FVector& Pos, const FVector& Normal)
		{
			if (OutAnchors.Num() >= MaxAnchors)
			{
				return;
			}
			for (const FMWBranchAnchor& Existing : OutAnchors)
			{
				if (FVector::DistSquared(Existing.LocalPosition, Pos) < MinSepSq)
				{
					return;
				}
			}

			FMWBranchAnchor& Anchor = OutAnchors.AddDefaulted_GetRef();
			Anchor.LocalPosition = Pos;
			Anchor.LocalNormal = Normal.IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
		};

		// 1. Try CPU-accessible RenderData vertices from bark/branch material sections.
		if (const FStaticMeshRenderData* RenderData = StaticMesh->GetRenderData())
		{
			const TArray<FStaticMaterial>& StaticMaterials = StaticMesh->GetStaticMaterials();

			for (int32 LodIdx = 0; LodIdx < RenderData->LODResources.Num(); ++LodIdx)
			{
				const FStaticMeshLODResources& LOD = RenderData->LODResources[LodIdx];
				const FPositionVertexBuffer& PosBuffer = LOD.VertexBuffers.PositionVertexBuffer;
				if (!PosBuffer.GetAllowCPUAccess() || PosBuffer.GetNumVertices() == 0)
				{
					continue;
				}

				const FStaticMeshVertexBuffer& MeshVertBuffer = LOD.VertexBuffers.StaticMeshVertexBuffer;
				const bool bHasNormals = MeshVertBuffer.GetNumVertices() == PosBuffer.GetNumVertices()
					&& MeshVertBuffer.GetNumTexCoords() > 0
					&& MeshVertBuffer.GetAllowCPUAccess();

				// Check if we have any non-leaf (bark/branch) sections.
				bool bHasBarkSection = false;
				for (const FStaticMeshSection& Section : LOD.Sections)
				{
					FString MatName;
					if (StaticMaterials.IsValidIndex(Section.MaterialIndex))
					{
						MatName = StaticMaterials[Section.MaterialIndex].MaterialSlotName.ToString();
						if (StaticMaterials[Section.MaterialIndex].MaterialInterface)
						{
							MatName += TEXT("_");
							MatName += StaticMaterials[Section.MaterialIndex].MaterialInterface->GetName();
						}
					}
					if (!IsFoliageLeafMaterialName(MatName))
					{
						bHasBarkSection = true;
						break;
					}
				}

				const double MinRadial = LocalRadiusXY * 0.06;
				const double MaxRadial = LocalRadiusXY * 0.68;

				for (const FStaticMeshSection& Section : LOD.Sections)
				{
					if (bHasBarkSection && StaticMaterials.IsValidIndex(Section.MaterialIndex))
					{
						FString MatName = StaticMaterials[Section.MaterialIndex].MaterialSlotName.ToString();
						if (StaticMaterials[Section.MaterialIndex].MaterialInterface)
						{
							MatName += TEXT("_");
							MatName += StaticMaterials[Section.MaterialIndex].MaterialInterface->GetName();
						}
						if (IsFoliageLeafMaterialName(MatName))
						{
							continue;
						}
					}

					const uint32 MinVert = Section.MinVertexIndex;
					const uint32 MaxVert = FMath::Min(Section.MaxVertexIndex, PosBuffer.GetNumVertices() - 1);
					if (MaxVert <= MinVert)
					{
						continue;
					}

					const uint32 Span = MaxVert - MinVert + 1;
					const uint32 Stride = FMath::Max<uint32>(1, Span / 256);
					for (uint32 VertIdx = MinVert; VertIdx <= MaxVert && OutAnchors.Num() < MaxAnchors; VertIdx += Stride)
					{
						const FVector Pos(PosBuffer.VertexPosition(VertIdx));
						if (Pos.Z < MinZ || Pos.Z > MaxZ)
						{
							continue;
						}

						const double RadialXY = FVector2D(Pos.X, Pos.Y).Size();
						if (RadialXY < MinRadial || RadialXY > MaxRadial)
						{
							continue;
						}

						FVector Normal;
						if (bHasNormals)
						{
							const FVector4f TanZ = MeshVertBuffer.VertexTangentZ(VertIdx);
							Normal = FVector(TanZ.X, TanZ.Y, TanZ.Z).GetSafeNormal();
						}
						else
						{
							Normal = FVector(Pos.X, Pos.Y, RadialXY * 0.35).GetSafeNormal();
						}
						TryAddAnchor(Pos, Normal);
					}
				}

				if (!OutAnchors.IsEmpty())
				{
					return;
				}
			}
		}

		// 2. Fallback: sample upper-canopy simple collision primitives from UBodySetup (always CPU-accessible in Shipping).
		if (const UBodySetup* BodySetup = StaticMesh->GetBodySetup())
		{
			for (const FKSphylElem& Capsule : BodySetup->AggGeom.SphylElems)
			{
				const FVector Axis = Capsule.Rotation.RotateVector(FVector::UpVector);
				const FVector TopEnd = Capsule.Center + Axis * (Capsule.Length * 0.5f);
				const FVector MidPoint = FMath::Lerp(Capsule.Center, TopEnd, 0.65f);
				if (MidPoint.Z >= MinZ && MidPoint.Z <= MaxZ)
				{
					const FVector SideDir = FVector::CrossProduct(Axis, FVector::ForwardVector).IsNearlyZero()
						? FVector::RightVector
						: FVector::CrossProduct(Axis, FVector::ForwardVector).GetSafeNormal();
					TryAddAnchor(MidPoint + SideDir * Capsule.Radius, SideDir);
					TryAddAnchor(MidPoint - SideDir * Capsule.Radius, -SideDir);
				}
			}

			for (const FKConvexElem& Convex : BodySetup->AggGeom.ConvexElems)
			{
				const int32 NumVerts = Convex.VertexData.Num();
				const int32 Stride = FMath::Max(1, NumVerts / 32);
				for (int32 Idx = 0; Idx < NumVerts && OutAnchors.Num() < MaxAnchors; Idx += Stride)
				{
					const FVector Pos = Convex.GetTransform().TransformPosition(Convex.VertexData[Idx]);
					if (Pos.Z >= MinZ && Pos.Z <= MaxZ)
					{
						const FVector Outward = FVector(Pos.X, Pos.Y, 20.0).GetSafeNormal();
						TryAddAnchor(Pos, Outward);
					}
				}
			}
		}
	}

	const TArray<FMWBranchAnchor>& GetOrExtractBranchAnchors(const UStaticMesh* StaticMesh)
	{
		static TMap<TWeakObjectPtr<const UStaticMesh>, TArray<FMWBranchAnchor>> AnchorCache;
		static const TArray<FMWBranchAnchor> EmptyAnchors;

		if (!StaticMesh)
		{
			return EmptyAnchors;
		}

		const TWeakObjectPtr<const UStaticMesh> Key(StaticMesh);
		if (const TArray<FMWBranchAnchor>* Found = AnchorCache.Find(Key))
		{
			return *Found;
		}

		// Cache miss: purge entries whose mesh was unloaded so the process-wide cache does not grow across world reloads.
		// Note: references returned by this function are valid only until the next cache miss (Add/purge may rehash).
		for (auto It = AnchorCache.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}

		// 0. Prefer exact pre-baked branch anchors extracted from real cooked Satisfactory tree meshes.
		const FString MeshName = StaticMesh->GetName();
		for (const FMWPrebakedTreeAnchors& Entry : GPrebakedTreeAnchorsTable)
		{
			if (MeshName.Equals(Entry.MeshName, ESearchCase::IgnoreCase) && Entry.Anchors && Entry.Count > 0)
			{
				TArray<FMWBranchAnchor> Prebaked;
				Prebaked.Reserve(Entry.Count);
				for (int32 Idx = 0; Idx < Entry.Count; ++Idx)
				{
					Prebaked.Add(Entry.Anchors[Idx]);
				}
				return AnchorCache.Add(Key, MoveTemp(Prebaked));
			}
		}

		TArray<FMWBranchAnchor> Extracted;
		ExtractBranchAnchorsForMesh(StaticMesh, Extracted);
		return AnchorCache.Add(Key, MoveTemp(Extracted));
	}
}

bool FMWMistletoeTreePlacement::IsWhitelistedDeciduousTreePath(const FString& MeshPathOrName)
{
	if (MeshPathOrName.IsEmpty())
	{
		return false;
	}

	for (const TCHAR* Excluded : ExcludedTreeTokens)
	{
		if (MeshPathOrName.Contains(Excluded, ESearchCase::IgnoreCase))
		{
			return false;
		}
	}

	for (const TCHAR* Allowed : WhitelistedDeciduousTokens)
	{
		if (MeshPathOrName.Contains(Allowed, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}

	return false;
}

bool FMWMistletoeTreePlacement::IsEligibleHostTree(const FString& MeshPathOrName, EProximityEffectTypes EffectCategory)
{
	// Many real deciduous tree assets (e.g. SM_BalloonTree_01/02/Kid, SM_PollenTree_01/02,
	// GreenTree_02, SM_DiospyrosTree_02, SM_TitanTree_01) have EffectCategory == PET_None
	// or omit UFGFoliageResourceUserData; accept PET_Tree and PET_None while rejecting
	// explicit non-tree categories (PET_Bush, PET_Rock, PET_Flower, PET_Mushroom).
	if (EffectCategory != EProximityEffectTypes::PET_Tree
		&& EffectCategory != EProximityEffectTypes::PET_None)
	{
		return false;
	}

	return IsWhitelistedDeciduousTreePath(MeshPathOrName);
}

bool FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(const UStaticMesh* StaticMesh)
{
	if (!StaticMesh)
	{
		return false;
	}

	// Query UFGFoliageResourceUserData directly from the mesh's AssetUserData list so both
	// Shipping and Editor builds (where FG static helper functions are stubbed) evaluate consistently.
	UStaticMesh* MutableMesh = const_cast<UStaticMesh*>(StaticMesh);
	const UFGFoliageResourceUserData* UserData = Cast<UFGFoliageResourceUserData>(
		MutableMesh->GetAssetUserDataOfClass(UFGFoliageResourceUserData::StaticClass()));
	const EProximityEffectTypes EffectCategory = UserData
		? UserData->GetEffectCategory()
		: UFGFoliageResourceUserData::GetProximityEffectTypeByMesh(MutableMesh);

	return IsEligibleHostTree(StaticMesh->GetPathName(), EffectCategory);
}

uint32 FMWMistletoeTreePlacement::ComputeTreeLocationHash(const FVector& Location)
{
	const uint32 NativeHash = AFGFoliageRemovalSubsystem::HashFoliageInstanceLocation(Location);
#if WITH_EDITOR
	// FactoryGame static functions are compiled as stubs returning 0 in the Editor SDK;
	// provide a deterministic fallback so Editor PIE testing hashes trees uniquely.
	if (NativeHash == 0)
	{
		const FIntVector QuantizedLocation(
			FMath::RoundToInt(Location.X),
			FMath::RoundToInt(Location.Y),
			FMath::RoundToInt(Location.Z));
		const uint32 Fallback = GetTypeHash(QuantizedLocation);
		return Fallback != 0 ? Fallback : 1u;
	}
#endif
	return NativeHash;
}

uint32 FMWMistletoeTreePlacement::MixTreeSeed(uint32 TreeLocationHash)
{
	const uint32 Mixed = MixUint32(TreeLocationHash ^ 0x4D575254u); // "MWRT" mod salt
	return Mixed != 0 ? Mixed : 0x9E3779B9u;
}

void FMWMistletoeTreePlacement::BuildTreeMistletoePlan(
	uint32 TreeLocationHash,
	const FTransform& TreeWorldTransform,
	const FBox& MeshLocalBounds,
	TArray<FMWMistletoeSlotPlan>& OutSlots)
{
	OutSlots.Reset();

	if (!MeshLocalBounds.IsValid)
	{
		return;
	}

	const FBox TreeWorldBounds = MeshLocalBounds.TransformBy(TreeWorldTransform);
	const double TreeHeight = TreeWorldBounds.Max.Z - TreeWorldBounds.Min.Z;
	if (!TreeWorldBounds.IsValid || TreeHeight <= 10.0)
	{
		return;
	}

	const uint32 TreeSeed = MixTreeSeed(TreeLocationHash);
	FRandomStream Stream(static_cast<int32>(TreeSeed));

	if (Stream.GetFraction() >= TreeSpawnProbability)
	{
		return;
	}

	const int32 ClumpCount = (Stream.GetFraction() < TwoClumpProbability) ? 2 : 1;
	const float BaseAzimuthRad = Stream.FRandRange(0.0f, 2.0f * UE_PI);
	const float SecondSlotOffsetRad = Stream.FRandRange((2.0f * UE_PI) / 3.0f, (4.0f * UE_PI) / 3.0f);

	const FVector TreeBaseLocation = TreeWorldTransform.GetLocation();
	const FVector LocalExtent = MeshLocalBounds.GetExtent();
	const FVector AbsScale = TreeWorldTransform.GetScale3D().GetAbs();
	const double CanopyRadiusXY = 0.5 * (LocalExtent.X * AbsScale.X + LocalExtent.Y * AbsScale.Y);

	OutSlots.Reserve(ClumpCount);

	for (int32 SlotIndex = 0; SlotIndex < ClumpCount; ++SlotIndex)
	{
		const uint32 SlotSeed = MixUint32(TreeSeed ^ (static_cast<uint32>(SlotIndex + 1) * 0x9E3779B9u));
		FRandomStream SlotStream(static_cast<int32>(SlotSeed != 0 ? SlotSeed : 1u));

		const float AzimuthRad = (SlotIndex == 0) ? BaseAzimuthRad : (BaseAzimuthRad + SecondSlotOffsetRad);
		const float HeightFraction = SlotStream.FRandRange(MinCanopyHeightFraction, MaxCanopyHeightFraction);
		const float RadialFraction = SlotStream.FRandRange(MinRadialFraction, MaxRadialFraction);

		const double TargetZ = TreeWorldBounds.Min.Z + TreeHeight * HeightFraction;
		const double RadialDistance = CanopyRadiusXY * RadialFraction;
		const FVector RadialDirection(FMath::Cos(AzimuthRad), FMath::Sin(AzimuthRad), 0.0);

		const FVector CanopyPoint(
			TreeBaseLocation.X + RadialDirection.X * RadialDistance,
			TreeBaseLocation.Y + RadialDirection.Y * RadialDistance,
			TargetZ);

		const FQuat CanopyRotation = ComputeOutwardCanopyRotation(RadialDirection, AzimuthRad, SlotStream);

		FMWMistletoeSlotPlan& Plan = OutSlots.AddDefaulted_GetRef();
		Plan.SlotIndex = SlotIndex;
		Plan.WorldTransform = FTransform(CanopyRotation, CanopyPoint);
	}
}

FTransform FMWMistletoeTreePlacement::ComputeBranchSnapOrFallbackTransform(
	const FTransform& FallbackTransform,
	bool bHitBranch,
	const FVector& HitLocation,
	const FVector& HitNormal,
	const FBox& TreeWorldBounds,
	float MaxSnapDistance)
{
	if (!bHitBranch || !TreeWorldBounds.IsValid)
	{
		return FallbackTransform;
	}

	const double TreeHeight = TreeWorldBounds.Max.Z - TreeWorldBounds.Min.Z;
	if (TreeHeight <= 10.0)
	{
		return FallbackTransform;
	}

	const FVector FallbackLocation = FallbackTransform.GetLocation();
	if (FVector::DistSquared(HitLocation, FallbackLocation) > FMath::Square(static_cast<double>(MaxSnapDistance)))
	{
		return FallbackTransform;
	}

	// Keep snapped points inside the canopy/bough zone rather than snapping near ground/trunk base.
	const double MinAllowedZ = TreeWorldBounds.Min.Z + TreeHeight * 0.42;
	const double MaxAllowedZ = TreeWorldBounds.Min.Z + TreeHeight * 0.82;
	if (HitLocation.Z < MinAllowedZ || HitLocation.Z > MaxAllowedZ)
	{
		return FallbackTransform;
	}

	const FVector SafeNormal = HitNormal.IsNearlyZero() ? FVector::UpVector : HitNormal.GetSafeNormal();
	const FVector SnappedLocation = HitLocation + SafeNormal * BranchSurfaceNormalOffset;

	// Align local +Z directly to the branch surface normal (works for top, sides, and underside of branches)
	// while preserving deterministic spin around the normal axis.
	const FQuat BaseRotation = FallbackTransform.GetRotation();
	const FQuat NormalAligned = BuildNormalAlignedRotation(SafeNormal, BaseRotation.GetAxisX());

	return FTransform(NormalAligned, SnappedLocation);
}

FTransform FMWMistletoeTreePlacement::ResolveSpawnTransformInWorld(
	const UHierarchicalInstancedStaticMeshComponent* FoliageComponent,
	int32 InstanceIndex,
	const FTransform& TreeWorldTransform,
	const FBox& TreeWorldBounds,
	const FTransform& FallbackTransform,
	uint32 TreeLocationHash,
	int32 SlotIndex)
{
	if (!FoliageComponent || !FoliageComponent->IsRegistered())
	{
		return FallbackTransform;
	}

	// 1. Prefer real bark/branch anchors extracted & cached from the tree's UStaticMesh.
	if (const UStaticMesh* TreeMesh = FoliageComponent->GetStaticMesh())
	{
		const TArray<FMWBranchAnchor>& Anchors = GetOrExtractBranchAnchors(TreeMesh);
		if (!Anchors.IsEmpty())
		{
			const uint32 Seed = MixTreeSeed(TreeLocationHash ^ (static_cast<uint32>(InstanceIndex + 1) * 0x85EBCA6Bu));
			const int32 BaseIdx = static_cast<int32>(Seed % static_cast<uint32>(Anchors.Num()));
			const int32 Step = FMath::Max(1, Anchors.Num() / 2);
			const int32 PickedIdx = (BaseIdx + SlotIndex * Step) % Anchors.Num();
			const FMWBranchAnchor& Anchor = Anchors[PickedIdx];

			const FVector WorldNormal = TreeWorldTransform.TransformVectorNoScale(Anchor.LocalNormal).GetSafeNormal();
			const FVector WorldPos = TreeWorldTransform.TransformPosition(Anchor.LocalPosition)
				+ WorldNormal * BranchSurfaceNormalOffset;
			const FQuat WorldRot = BuildNormalAlignedRotation(WorldNormal, FallbackTransform.GetRotation().GetAxisX());
			return FTransform(WorldRot, WorldPos);
		}
	}

	if (!FoliageComponent->IsPhysicsStateCreated())
	{
		return FallbackTransform;
	}

	UHierarchicalInstancedStaticMeshComponent* MutableHISM = const_cast<UHierarchicalInstancedStaticMeshComponent*>(FoliageComponent);
	const FVector FallbackLocation = FallbackTransform.GetLocation();
	const FVector TreeBase = TreeWorldTransform.GetLocation();
	const FVector TrunkAtCanopyHeight(TreeBase.X, TreeBase.Y, FallbackLocation.Z);
	const FVector ToTrunkXY(TreeBase.X - FallbackLocation.X, TreeBase.Y - FallbackLocation.Y, 0.0);

	auto TrySnapTrace = [&](const FVector& TraceStart, const FVector& TraceEnd, bool bTraceComplex, FTransform& OutSnapped) -> bool
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MistletoeBranchSnapTrace), bTraceComplex);
		FHitResult HitResult;
		if (MutableHISM->LineTraceComponent(HitResult, TraceStart, TraceEnd, QueryParams)
			&& HitResult.bBlockingHit
			&& (HitResult.Item == INDEX_NONE || HitResult.Item == InstanceIndex))
		{
			const FTransform Candidate = ComputeBranchSnapOrFallbackTransform(
				FallbackTransform,
				true,
				HitResult.ImpactPoint,
				HitResult.ImpactNormal,
				TreeWorldBounds);
			if (!Candidate.GetLocation().Equals(FallbackLocation, 0.01))
			{
				OutSnapped = Candidate;
				return true;
			}
		}
		return false;
	};

	// Try complex (per-poly branch geometry) first, then simple collision (trunk/bough capsules).
	for (const bool bTraceComplex : { true, false })
	{
		FTransform Snapped;

		// 1. Vertical trace around the canopy point to catch horizontal/angled branches.
		if (TrySnapTrace(
			FallbackLocation + FVector(0.0, 0.0, 120.0),
			FallbackLocation - FVector(0.0, 0.0, 120.0),
			bTraceComplex,
			Snapped))
		{
			return Snapped;
		}

		// 2. Horizontal inward trace all the way toward the trunk axis at canopy height.
		if (!ToTrunkXY.IsNearlyZero(10.0))
		{
			const FVector InwardDir = ToTrunkXY.GetSafeNormal();
			const FVector TraceStart = FallbackLocation - InwardDir * 40.0;
			if (TrySnapTrace(TraceStart, TrunkAtCanopyHeight, bTraceComplex, Snapped))
			{
				return Snapped;
			}

			// 3. Downward-inward diagonal trace to catch angled boughs / upper trunk fork.
			if (TrySnapTrace(
				TraceStart + FVector(0.0, 0.0, 40.0),
				TrunkAtCanopyHeight - FVector(0.0, 0.0, 120.0),
				bTraceComplex,
				Snapped))
			{
				return Snapped;
			}
		}
	}

	return FallbackTransform;
}
