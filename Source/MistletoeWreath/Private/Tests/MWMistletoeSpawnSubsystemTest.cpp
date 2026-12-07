#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGCharacterPlayer.h"
#include "FGFoliageResourceUserData.h"
#include "FGVehicle.h"
#include "FGSaveInterface.h"
#include "Foliage/MWActiveMistletoeRegistry.h"
#include "Foliage/MWHarvestLedger.h"
#include "Foliage/MWMistletoeFoliage.h"
#include "Foliage/MWMistletoeTreePlacement.h"
#include "Foliage/MWSprigAward.h"
#include "Misc/AutomationTest.h"
#include "MWFoliageTestAccess.h"
#include "MWScopedTestWorld.h"
#include "MWTestContentAssets.h"
#include "MWGameWorldModule.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Subsystems/MWMistletoeSpawnSubsystem.h"
#include "UObject/UnrealType.h"

/** Narrow test-only window into the subsystem's private state (declared as friend in the subsystem header). */
struct FMWSpawnSubsystemTestAccess
{
	static FMWHarvestLedger Ledger(AMWMistletoeSpawnSubsystem* Subsystem) { return Subsystem->Ledger(); }
	static TArray<TWeakObjectPtr<ULevel>>& PendingScans(AMWMistletoeSpawnSubsystem* Subsystem) { return Subsystem->PendingLevelsToScan; }
	static bool& SpawningEnabled(AMWMistletoeSpawnSubsystem* Subsystem) { return Subsystem->bSpawningEnabled; }
	static EMWFicsmasSeasonState& SeasonState(AMWMistletoeSpawnSubsystem* Subsystem) { return Subsystem->FicsmasSeasonState; }
	static int32& SeasonId(AMWMistletoeSpawnSubsystem* Subsystem) { return Subsystem->FicsmasSeasonId; }
	static const FMWActiveMistletoeRegistry& Registry(AMWMistletoeSpawnSubsystem* Subsystem) { return Subsystem->ActiveRegistry; }
	static int32 SpawnForHostTrees(AMWMistletoeSpawnSubsystem* Subsystem, ULevel* Level, TConstArrayView<FMWHostTreeRecord> Trees)
	{
		return Subsystem->SpawnForHostTrees(Level, Trees);
	}
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWDeciduousTreeWhitelistTest,
	"MistletoeWreath.Foliage.TreePlacement.DeciduousWhitelist",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWDeciduousTreeWhitelistTest::RunTest(const FString& Parameters)
{
	const TArray<const TCHAR*> EligiblePaths = {
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/GreenTree/SM_GreenTree_01.SM_GreenTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/GreenTree/GreenTree_02.GreenTree_02"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/DioTree/DioTree_02.DioTree_02"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/DiospyrosTree/SM_DiospyrosTree_01.SM_DiospyrosTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/AmberTree/AmberTree_01.AmberTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/Kapok/SM_Kapok_02.SM_Kapok_02"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/TitanTree/SM_TitanTree_01.SM_TitanTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/PollenTree/SM_PollenTree_01.SM_PollenTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/HuegelainenTree/SM_BalloonTree_01.SM_BalloonTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/HuegelainenTree/SM_BalloonTree_02_T.SM_BalloonTree_02_T"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/PurpleTree_01/SM_PurpleTree_01.SM_PurpleTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/Mangrove/SM_Mangrove_01.SM_Mangrove_01")
	};

	for (const TCHAR* Path : EligiblePaths)
	{
		TestTrue(
			FString::Printf(TEXT("Deciduous tree '%s' with PET_Tree should qualify"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_Tree));
		TestTrue(
			FString::Printf(TEXT("Deciduous tree '%s' with PET_None should qualify"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_None));
		TestFalse(
			FString::Printf(TEXT("Deciduous tree '%s' with PET_Bush must not qualify"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_Bush));
		TestFalse(
			FString::Printf(TEXT("Deciduous tree '%s' with PET_Rock must not qualify"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_Rock));
		TestFalse(
			FString::Printf(TEXT("Deciduous tree '%s' with PET_Flower must not qualify"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_Flower));
		TestFalse(
			FString::Printf(TEXT("Deciduous tree '%s' with PET_Mushroom must not qualify"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_Mushroom));
	}

	const TArray<const TCHAR*> ExcludedPaths = {
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/AncientPineTree/SM_AncientPineTree_01.SM_AncientPineTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/LowLandsPine_01/Lowlands_Pine_01.Lowlands_Pine_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/Cypress/Cypress_01.Cypress_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/BaileyPalm/Bailey_palm.Bailey_palm"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/BluePalm/BluePalm_01.BluePalm_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/CatPalm/CatPalm_01.CatPalm_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/DypsisPalm/SM_DypsisPalm_01.SM_DypsisPalm_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/LatanPalm/SM_LatanPalm_01.SM_LatanPalm_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/OrangePalm/Orange_palm1.Orange_palm1"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/ScrewPalm/SM_ScrewPalm_01.SM_ScrewPalm_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/YuccaPalm/SM_Yucca_01.SM_Yucca_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/Bamboo/SM_Bamboo_01.SM_Bamboo_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/DeadSwampTree/SM_SwampTree_01.SM_SwampTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/DeadSwampTree/SM_SwampStump_01.SM_SwampStump_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/BananaTree/BananaTree_01.BananaTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/FunnelTree/FunnelTree_01.FunnelTree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/SnailBottomTree/SM_SnailBottom_01.SM_SnailBottom_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/SnakeLegs/SM_SnakeLegs_Tree_01.SM_SnakeLegs_Tree_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/Uppochner_01/SM_Uppochner_01.SM_Uppochner_01"),
		TEXT("/Game/FactoryGame/World/Environment/Foliage/Trees/TitanTree/SM_TitanTree_Leaves_01.SM_TitanTree_Leaves_01")
	};

	for (const TCHAR* Path : ExcludedPaths)
	{
		TestFalse(
			FString::Printf(TEXT("Non-deciduous/excluded mesh '%s' must be rejected even with PET_Tree"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_Tree));
		TestFalse(
			FString::Printf(TEXT("Non-deciduous/excluded mesh '%s' must be rejected with PET_None"), Path),
			FMWMistletoeTreePlacement::IsEligibleHostTree(Path, EProximityEffectTypes::PET_None));
	}

	TestFalse(
		TEXT("Null UStaticMesh must not qualify"),
		FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(nullptr));

	UStaticMesh* MockTreeMesh = NewObject<UStaticMesh>(GetTransientPackage(), TEXT("SM_GreenTree_TestMock"));
	if (TestNotNull(TEXT("Transient UStaticMesh should be created"), MockTreeMesh))
	{
		TestTrue(
			TEXT("Whitelisted deciduous mesh without UFGFoliageResourceUserData (PET_None) should qualify"),
			FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(MockTreeMesh));

		UFGFoliageResourceUserData* UserData = NewObject<UFGFoliageResourceUserData>(MockTreeMesh);
		MockTreeMesh->AddAssetUserData(UserData);

		TestTrue(
			TEXT("Whitelisted deciduous mesh with default PET_None UserData should qualify"),
			FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(MockTreeMesh));

		if (FByteProperty* CategoryProp = CastField<FByteProperty>(
			UFGFoliageResourceUserData::StaticClass()->FindPropertyByName(TEXT("EffectCategory"))))
		{
			CategoryProp->SetPropertyValue_InContainer(
				UserData,
				static_cast<uint8>(EProximityEffectTypes::PET_Bush));
			TestFalse(
				TEXT("Deciduous mesh with PET_Bush UserData must be rejected via IsEligibleHostTreeMesh"),
				FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(MockTreeMesh));

			CategoryProp->SetPropertyValue_InContainer(
				UserData,
				static_cast<uint8>(EProximityEffectTypes::PET_Rock));
			TestFalse(
				TEXT("Deciduous mesh with PET_Rock UserData must be rejected via IsEligibleHostTreeMesh"),
				FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(MockTreeMesh));

			CategoryProp->SetPropertyValue_InContainer(
				UserData,
				static_cast<uint8>(EProximityEffectTypes::PET_Tree));
			TestTrue(
				TEXT("Deciduous mesh with PET_Tree UserData should qualify via IsEligibleHostTreeMesh"),
				FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(MockTreeMesh));
		}

		// Verify reading EffectCategory directly via AssetUserData + path whitelist.
		TestTrue(
			TEXT("Deciduous mesh name with PET_Tree should qualify"),
			FMWMistletoeTreePlacement::IsEligibleHostTree(MockTreeMesh->GetPathName(), EProximityEffectTypes::PET_Tree));
	}

	UStaticMesh* MockExcludedMesh = NewObject<UStaticMesh>(GetTransientPackage(), TEXT("SM_AncientPineTree_TestMock"));
	if (TestNotNull(TEXT("Transient excluded UStaticMesh should be created"), MockExcludedMesh))
	{
		TestFalse(
			TEXT("Excluded non-deciduous mesh without UserData (PET_None) must be rejected"),
			FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(MockExcludedMesh));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWTreePlacementDeterminismAndCanopyTest,
	"MistletoeWreath.Foliage.TreePlacement.DeterminismDensityAndCanopyBounds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWTreePlacementDeterminismAndCanopyTest::RunTest(const FString& Parameters)
{
	const FBox TreeLocalBounds(FVector(-350.0, -350.0, -100.0), FVector(350.0, 350.0, 1100.0));
	const FTransform TreeTransform(
		FRotator(0.0f, 37.0f, 0.0f),
		FVector(12500.0, -8400.0, 320.0),
		FVector(1.25, 1.25, 1.4));
	const FBox TreeWorldBounds = TreeLocalBounds.TransformBy(TreeTransform);
	const double TreeHeight = TreeWorldBounds.Max.Z - TreeWorldBounds.Min.Z;
	const double MinExpectedZ = TreeWorldBounds.Min.Z + TreeHeight * FMWMistletoeTreePlacement::MinCanopyHeightFraction - 0.1;
	const double MaxExpectedZ = TreeWorldBounds.Min.Z + TreeHeight * FMWMistletoeTreePlacement::MaxCanopyHeightFraction + 0.1;
	const FVector LocalExtent = TreeLocalBounds.GetExtent();
	const FVector AbsScale = TreeTransform.GetScale3D().GetAbs();
	const double CanopyRadiusXY = 0.5 * (LocalExtent.X * AbsScale.X + LocalExtent.Y * AbsScale.Y);

	constexpr int32 TotalSampleTrees = 2000;
	int32 HostTreesCount = 0;
	int32 OneClumpTrees = 0;
	int32 TwoClumpTrees = 0;
	uint32 SampleHostHash = 0;

	TArray<FMWMistletoeSlotPlan> FirstPlan;
	TArray<FMWMistletoeSlotPlan> RepeatPlan;

	for (int32 Index = 0; Index < TotalSampleTrees; ++Index)
	{
		const uint32 TreeHash = static_cast<uint32>((Index + 1) * 2654435761u);
		FMWMistletoeTreePlacement::BuildTreeMistletoePlan(TreeHash, TreeTransform, TreeLocalBounds, FirstPlan);

		if (FirstPlan.IsEmpty())
		{
			continue;
		}

		++HostTreesCount;
		if (SampleHostHash == 0)
		{
			SampleHostHash = TreeHash;
		}

		TestTrue(
			TEXT("Host tree must receive 1 or 2 mistletoe clumps"),
			FirstPlan.Num() == 1 || FirstPlan.Num() == 2);

		if (FirstPlan.Num() == 1)
		{
			++OneClumpTrees;
		}
		else if (FirstPlan.Num() == 2)
		{
			++TwoClumpTrees;
		}

		// Verify determinism on repeated evaluations.
		FMWMistletoeTreePlacement::BuildTreeMistletoePlan(TreeHash, TreeTransform, TreeLocalBounds, RepeatPlan);
		TestEqual(TEXT("Repeated plan must produce identical clump count"), RepeatPlan.Num(), FirstPlan.Num());

		for (int32 SlotIdx = 0; SlotIdx < FirstPlan.Num(); ++SlotIdx)
		{
			const FMWMistletoeSlotPlan& Plan = FirstPlan[SlotIdx];
			TestEqual(TEXT("SlotIndex should match sequential slot index"), Plan.SlotIndex, SlotIdx);
			TestFalse(TEXT("Spawn transform must not contain NaN"), Plan.WorldTransform.ContainsNaN());

			if (SlotIdx < RepeatPlan.Num())
			{
				TestTrue(
					TEXT("Repeated plan location must be bit-accurate/identical"),
					Plan.WorldTransform.GetLocation().Equals(RepeatPlan[SlotIdx].WorldTransform.GetLocation(), 0.001));
				TestTrue(
					TEXT("Repeated plan rotation must be identical"),
					Plan.WorldTransform.GetRotation().Equals(RepeatPlan[SlotIdx].WorldTransform.GetRotation(), 0.001));
			}

			const FVector Loc = Plan.WorldTransform.GetLocation();
			TestTrue(
				TEXT("Clump Z must fall within canopy height fraction of tree instance world bounding box"),
				Loc.Z >= MinExpectedZ && Loc.Z <= MaxExpectedZ);

			const double RadialDist = FVector::Dist2D(Loc, TreeTransform.GetLocation());
			TestTrue(
				TEXT("Clump must be radially offset away from the trunk"),
				RadialDist >= CanopyRadiusXY * FMWMistletoeTreePlacement::MinRadialFraction - 0.1);
			TestTrue(
				TEXT("Clump must remain inside the canopy radial envelope"),
				RadialDist <= CanopyRadiusXY * FMWMistletoeTreePlacement::MaxRadialFraction + 0.1);
		}

		if (FirstPlan.Num() == 2)
		{
			const double Separation = FVector::Dist2D(
				FirstPlan[0].WorldTransform.GetLocation(),
				FirstPlan[1].WorldTransform.GetLocation());
			TestTrue(
				TEXT("Two clumps on the same tree must be meaningfully separated"),
				Separation > 50.0);
		}
	}

	const double SpawnRatio = static_cast<double>(HostTreesCount) / static_cast<double>(TotalSampleTrees);
	TestTrue(
		FString::Printf(TEXT("Host tree spawn rate %.3f should be within [0.30, 0.40]"), SpawnRatio),
		SpawnRatio >= 0.30 && SpawnRatio <= 0.40);
	TestTrue(TEXT("Should generate at least some 1-clump host trees"), OneClumpTrees > 0);
	TestTrue(TEXT("Should generate at least some 2-clump host trees"), TwoClumpTrees > 0);
	TestTrue(TEXT("Should find a sample host hash"), SampleHostHash != 0);

	// Degenerate bounds must safely yield zero clumps.
	TArray<FMWMistletoeSlotPlan> EmptyPlan;
	FMWMistletoeTreePlacement::BuildTreeMistletoePlan(SampleHostHash, TreeTransform, FBox(ForceInit), EmptyPlan);
	TestEqual(TEXT("Invalid local bounds must produce 0 clumps"), EmptyPlan.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBranchSnapFallbackTest,
	"MistletoeWreath.Foliage.TreePlacement.BranchSnapAndFallback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBranchSnapFallbackTest::RunTest(const FString& Parameters)
{
	const FBox TreeWorldBounds(FVector(-300.0, -300.0, 0.0), FVector(300.0, 300.0, 1000.0));
	const FTransform FallbackTransform(FRotator(5.0f, 45.0f, -3.0f), FVector(120.0, 80.0, 750.0));

	// 1. No branch hit -> exact fallback transform.
	{
		const FTransform Result = FMWMistletoeTreePlacement::ComputeBranchSnapOrFallbackTransform(
			FallbackTransform,
			false,
			FVector::ZeroVector,
			FVector::UpVector,
			TreeWorldBounds);
		TestTrue(
			TEXT("Miss must return exact fallback location"),
			Result.GetLocation().Equals(FallbackTransform.GetLocation(), 0.01));
		TestTrue(
			TEXT("Miss must return exact fallback rotation"),
			Result.GetRotation().Equals(FallbackTransform.GetRotation(), 0.001));
	}

	// 2. Valid branch hit inside canopy and within MaxSnapDistance -> snaps with outward normal offset.
	{
		const FVector HitPoint(135.0, 90.0, 770.0);
		const FVector HitNormal(0.0, 0.0, 1.0);
		const FTransform Result = FMWMistletoeTreePlacement::ComputeBranchSnapOrFallbackTransform(
			FallbackTransform,
			true,
			HitPoint,
			HitNormal,
			TreeWorldBounds);
		const FVector ExpectedLoc = HitPoint + HitNormal * FMWMistletoeTreePlacement::BranchSurfaceNormalOffset;
		TestTrue(
			TEXT("Valid branch hit should snap to HitPoint + Normal * Offset"),
			Result.GetLocation().Equals(ExpectedLoc, 0.01));
		TestFalse(TEXT("Snapped transform must not contain NaN"), Result.ContainsNaN());
	}

	// 3. Hit outside MaxSnapDistance -> falls back to canopy point.
	{
		const FTransform Result = FMWMistletoeTreePlacement::ComputeBranchSnapOrFallbackTransform(
			FallbackTransform,
			true,
			FVector(500.0, 80.0, 750.0),
			FVector::UpVector,
			TreeWorldBounds);
		TestTrue(
			TEXT("Distant hit must fall back to canopy point"),
			Result.GetLocation().Equals(FallbackTransform.GetLocation(), 0.01));
	}

	// 4. Hit too low on trunk (outside upper canopy band) -> falls back to canopy point.
	{
		const FTransform Result = FMWMistletoeTreePlacement::ComputeBranchSnapOrFallbackTransform(
			FallbackTransform,
			true,
			FVector(120.0, 80.0, 200.0),
			FVector::UpVector,
			TreeWorldBounds);
		TestTrue(
			TEXT("Low trunk hit must fall back to canopy point"),
			Result.GetLocation().Equals(FallbackTransform.GetLocation(), 0.01));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSpawnSubsystemSavePersistenceTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.ModuleRegistrationAndSavePersistence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSpawnSubsystemSavePersistenceTest::RunTest(const FString& Parameters)
{
	// Verify module registration and CDO flags.
	const UMWGameWorldModule* WorldModuleCDO = GetDefault<UMWGameWorldModule>();
	if (TestNotNull(TEXT("UMWGameWorldModule CDO should exist"), WorldModuleCDO))
	{
		TestTrue(
			TEXT("UMWGameWorldModule must register AMWMistletoeSpawnSubsystem in ModSubsystems"),
			WorldModuleCDO->ModSubsystems.Contains(AMWMistletoeSpawnSubsystem::StaticClass()));
	}

	const AMWMistletoeSpawnSubsystem* SubsystemCDO = GetDefault<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem CDO should exist"), SubsystemCDO))
	{
		return false;
	}

	TestTrue(
		TEXT("AMWMistletoeSpawnSubsystem must implement UFGSaveInterface"),
		AMWMistletoeSpawnSubsystem::StaticClass()->ImplementsInterface(UFGSaveInterface::StaticClass()));
	TestTrue(
		TEXT("ReplicationPolicy must be SpawnOnServer (server-authoritative)"),
		SubsystemCDO->ReplicationPolicy == ESubsystemReplicationPolicy::SpawnOnServer);
	TestTrue(
		TEXT("ShouldSave must return true"),
		IFGSaveInterface::Execute_ShouldSave(const_cast<AMWMistletoeSpawnSubsystem*>(SubsystemCDO)));
	TestFalse(
		TEXT("NeedTransform must return false"),
		IFGSaveInterface::Execute_NeedTransform(const_cast<AMWMistletoeSpawnSubsystem*>(SubsystemCDO)));

	// Verify PackSlotKey / UnpackSlotKey round-trip.
	const uint32 TestHashes[] = { 0u, 1u, 123456789u, 0xFFFFFFFFu };
	for (const uint32 Hash : TestHashes)
	{
		for (int32 Slot = 0; Slot <= 1; ++Slot)
		{
			const uint64 Key = FMWActiveMistletoeRegistry::PackSlotKey(Hash, Slot);
			uint32 OutHash = 0;
			int32 OutSlot = -1;
			FMWActiveMistletoeRegistry::UnpackSlotKey(Key, OutHash, OutSlot);
			TestEqual(TEXT("Unpacked TreeLocationHash must match"), OutHash, Hash);
			TestEqual(TEXT("Unpacked SlotIndex must match"), OutSlot, Slot);
		}
	}

	// Verify SaveGame archive serialization round-trip of (TreeLocationHash, SlotIndex) pairs.
	AMWMistletoeSpawnSubsystem* SavedSubsystem = NewObject<AMWMistletoeSpawnSubsystem>();
	AMWMistletoeSpawnSubsystem* LoadedSubsystem = NewObject<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("Source subsystem should be created"), SavedSubsystem)
		|| !TestNotNull(TEXT("Destination subsystem should be created"), LoadedSubsystem))
	{
		return false;
	}

	const uint32 TreeHashA = 0x11223344u;
	const uint32 TreeHashB = 0xAABBCCDDu;
	SavedSubsystem->NotifyMistletoeSlotHarvested(TreeHashA, 0);
	SavedSubsystem->NotifyMistletoeSlotHarvested(TreeHashB, 0);
	SavedSubsystem->NotifyMistletoeSlotHarvested(TreeHashB, 1);
	SavedSubsystem->ObserveFicsmas(true, 2027);
	SavedSubsystem->ObserveFicsmas(false, 2027);

	TArray<uint8> SerializedBytes;
	{
		FMemoryWriter MemWriter(SerializedBytes, true);
		FObjectAndNameAsStringProxyArchive SaveArchive(MemWriter, false);
		SaveArchive.ArIsSaveGame = true;
		SavedSubsystem->Serialize(SaveArchive);
	}

	TestTrue(TEXT("Serialized SaveGame payload should be non-empty"), SerializedBytes.Num() > 0);

	{
		FMemoryReader MemReader(SerializedBytes, true);
		FObjectAndNameAsStringProxyArchive LoadArchive(MemReader, false);
		LoadArchive.ArIsSaveGame = true;
		LoadedSubsystem->Serialize(LoadArchive);
	}

	FMWHarvestLedger LoadedLedger = FMWSpawnSubsystemTestAccess::Ledger(LoadedSubsystem);
	TestEqual(TEXT("Loaded collected slot count must match saved count (3)"), LoadedSubsystem->GetStats().CollectedSlots, 3);
	TestTrue(TEXT("(TreeHashA, 0) must remain collected after load"), LoadedLedger.IsCollected(TreeHashA, 0));
	TestFalse(TEXT("(TreeHashA, 1) must remain uncollected after load"), LoadedLedger.IsCollected(TreeHashA, 1));
	TestTrue(TEXT("(TreeHashB, 0) must remain collected after load"), LoadedLedger.IsCollected(TreeHashB, 0));
	TestTrue(TEXT("(TreeHashB, 1) must remain collected after load"), LoadedLedger.IsCollected(TreeHashB, 1));
	TestEqual(TEXT("Season state survives save/load"), LoadedLedger.GetSeasonState(), EMWFicsmasSeasonState::Inactive);
	TestEqual(TEXT("Season id survives save/load"), LoadedLedger.GetSeasonId(), 2027);

	// The persisted Inactive state is honored: observing Active resets the slots exactly once.
	LoadedSubsystem->ObserveFicsmas(true, 2027);
	TestEqual(TEXT("Persisted Inactive -> Active resets slots after load"), LoadedSubsystem->GetStats().CollectedSlots, 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSeasonalAndUnloadLifecycleTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.SeasonalFicsmasAndUnloadLifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSeasonalAndUnloadLifecycleTest::RunTest(const FString& Parameters)
{
	FMWScopedTestWorld ScopedWorld;
	UWorld* World = ScopedWorld.World;
	if (!TestNotNull(TEXT("Transient test world should be created"), World))
	{
		return false;
	}

	AMWMistletoeSpawnSubsystem* Subsystem = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem should spawn in test world"), Subsystem))
	{
		return false;
	}

	ULevel* PersistentLevel = World->PersistentLevel;
	const uint32 TreeHashA = 0x1001u;
	const uint32 TreeHashB = 0x2002u;

	AMWMistletoeFoliage* ClumpA0 = World->SpawnActor<AMWMistletoeFoliage>(FVector(100.0, 0.0, 500.0), FRotator::ZeroRotator);
	AMWMistletoeFoliage* ClumpB0 = World->SpawnActor<AMWMistletoeFoliage>(FVector(500.0, 0.0, 600.0), FRotator::ZeroRotator);
	AMWMistletoeFoliage* ConsoleClump = World->SpawnActor<AMWMistletoeFoliage>(FVector(900.0, 0.0, 100.0), FRotator::ZeroRotator);

	if (!TestNotNull(TEXT("ClumpA0 should spawn"), ClumpA0)
		|| !TestNotNull(TEXT("ClumpB0 should spawn"), ClumpB0)
		|| !TestNotNull(TEXT("ConsoleClump should spawn"), ConsoleClump))
	{
		return false;
	}

	// Spawning is enabled in this session (as BeginPlay would have set it when FICSMAS is active).
	FMWSpawnSubsystemTestAccess::SpawningEnabled(Subsystem) = true;

	Subsystem->RegisterActiveMistletoe(ClumpA0, PersistentLevel, TreeHashA, 0);
	Subsystem->RegisterActiveMistletoe(ClumpB0, PersistentLevel, TreeHashB, 0);

	TestEqual(TEXT("Subsystem should track 2 active tree-bound mistletoes"), Subsystem->GetStats().ActiveMistletoes, 2);
	TestTrue(TEXT("ClumpA0 should know its host tree hash"), ClumpA0->HasSourceTreeSlot());
	TestFalse(TEXT("Console-spawned clump must not be linked to any host tree"), ConsoleClump->HasSourceTreeSlot());

	// Console-spawned clump destroyed without tree link must NOT persist anything.
	ConsoleClump->Destroy();
	TestEqual(TEXT("Destroying console-spawned clump must not record collected slots"), Subsystem->GetStats().CollectedSlots, 0);

	// 1. Simulate level unload: despawns active clumps without marking them collected.
	Subsystem->DespawnLevelMistletoes(PersistentLevel);
	TestEqual(TEXT("Level unload must despawn all clumps in that level"), Subsystem->GetStats().ActiveMistletoes, 0);
	TestEqual(TEXT("Level unload must NOT mark unharvested clumps as collected"), Subsystem->GetStats().CollectedSlots, 0);
	TestFalse(TEXT("(TreeHashA, 0) must remain uncollected after level unload"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(TreeHashA, 0));

	// 2. Respawn ClumpA0 & ClumpB0, harvest ClumpA0 directly, then simulate FICSMAS off -> on.
	AMWMistletoeFoliage* RespawnedA0 = World->SpawnActor<AMWMistletoeFoliage>(FVector(100.0, 0.0, 500.0), FRotator::ZeroRotator);
	AMWMistletoeFoliage* RespawnedB0 = World->SpawnActor<AMWMistletoeFoliage>(FVector(500.0, 0.0, 600.0), FRotator::ZeroRotator);
	Subsystem->RegisterActiveMistletoe(RespawnedA0, PersistentLevel, TreeHashA, 0);
	Subsystem->RegisterActiveMistletoe(RespawnedB0, PersistentLevel, TreeHashB, 0);

	// Direct harvest on RespawnedA0 via radial/explosive damage (Nobelisk path on the clump itself).
	FRadialDamageEvent RadialDamage;
	RadialDamage.Origin = RespawnedA0->GetActorLocation();
	RespawnedA0->TakeDamage(100.0f, RadialDamage, nullptr, nullptr);
	TestTrue(TEXT("Radial damage on tree-bound clump must mark it harvested"), RespawnedA0->IsHarvested());
	// The clump reports to the owner it was bound to by RegisterActiveMistletoe (no manual notification).
	TestTrue(TEXT("Direct harvest must persist (TreeHashA, 0)"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(TreeHashA, 0));
	TestEqual(TEXT("Only unharvested RespawnedB0 should remain active"), Subsystem->GetStats().ActiveMistletoes, 1);

	// Turn FICSMAS off outside event: remaining unharvested RespawnedB0 despawns without marking collected.
	Subsystem->ObserveFicsmas(false, 2026);
	TestEqual(TEXT("FICSMAS off must despawn remaining unharvested clumps"), Subsystem->GetStats().ActiveMistletoes, 0);
	TestFalse(TEXT("FICSMAS despawn must NOT mark RespawnedB0 as collected"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(TreeHashB, 0));
	TestTrue(TEXT("Already harvested (TreeHashA, 0) must stay collected while FICSMAS is off"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(TreeHashA, 0));

	// Turn FICSMAS back on (Inactive -> Active): a new FICSMAS resets collected slots.
	Subsystem->ObserveFicsmas(true, 2026);
	TestFalse(TEXT("(TreeHashA, 0) is reset when a new FICSMAS starts"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(TreeHashA, 0));
	TestEqual(TEXT("Season state must be Active"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).GetSeasonState(), EMWFicsmasSeasonState::Active);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWHostTreeRemovalAndOverflowTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.HostTreeCutAndDestruction",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWHostTreeRemovalAndOverflowTest::RunTest(const FString& Parameters)
{
	// 1. Test sprig distribution & overflow crate behavior.
	{
		int32 CrateCallCount = 0;
		int32 CrateSprigCount = 0;
		TSubclassOf<UFGItemDescriptor> ReceivedItemClass;
		const FMWSprigAwardResult FullSpace = MWSprigAward::Distribute(
			5,
			[&](const FInventoryStack& Stack)
			{
				ReceivedItemClass = Stack.Item.GetItemClass();
				return Stack.NumItems;
			},
			[&](const TArray<FInventoryStack>& Stacks)
			{
				++CrateCallCount;
				for (const FInventoryStack& S : Stacks) { CrateSprigCount += S.NumItems; }
				return true;
			});

		TestEqual(TEXT("TotalRolled should be 5"), FullSpace.TotalRolled, 5);
		TestEqual(TEXT("AddedToInventory should be 5"), FullSpace.AddedToInventory, 5);
		TestTrue(
			TEXT("Added stack item class should be Desc_MistletoeSprig (Blueprint)"),
			MWTestContent::Sprig(*this) && ReceivedItemClass && ReceivedItemClass->IsChildOf(MWTestContent::Sprig(*this)));
		TestEqual(TEXT("OverflowedToCrate should be 0"), FullSpace.OverflowedToCrate, 0);
		TestFalse(TEXT("No crate should be spawned when inventory fits all sprigs"), FullSpace.bSpawnedCrate);
		TestEqual(TEXT("Crate callback should not run"), CrateCallCount, 0);
	}

	{
		int32 CrateCallCount = 0;
		int32 CrateSprigCount = 0;
		TSubclassOf<UFGItemDescriptor> CrateItemClass;
		const FMWSprigAwardResult PartialSpace = MWSprigAward::Distribute(
			5,
			[](const FInventoryStack&) { return 2; },
			[&](const TArray<FInventoryStack>& Stacks)
			{
				++CrateCallCount;
				for (const FInventoryStack& S : Stacks)
				{
					CrateSprigCount += S.NumItems;
					CrateItemClass = S.Item.GetItemClass();
				}
				return true;
			});

		TestEqual(TEXT("Partial space: AddedToInventory should be 2"), PartialSpace.AddedToInventory, 2);
		TestEqual(TEXT("Partial space: OverflowedToCrate should be 3"), PartialSpace.OverflowedToCrate, 3);
		TestTrue(TEXT("Partial space: bSpawnedCrate should be true"), PartialSpace.bSpawnedCrate);
		TestEqual(TEXT("Crate should receive 3 excess sprigs"), CrateSprigCount, 3);
		TestTrue(
			TEXT("Crate item class should be Desc_MistletoeSprig (Blueprint)"),
			MWTestContent::Sprig(*this) && CrateItemClass && CrateItemClass->IsChildOf(MWTestContent::Sprig(*this)));
	}

	{
		int32 CrateSprigCount = 0;
		const FMWSprigAwardResult ZeroSpace = MWSprigAward::Distribute(
			4,
			[](const FInventoryStack&) { return 0; },
			[&](const TArray<FInventoryStack>& Stacks)
			{
				for (const FInventoryStack& S : Stacks) { CrateSprigCount += S.NumItems; }
				return true;
			});

		TestEqual(TEXT("Full inventory: AddedToInventory should be 0"), ZeroSpace.AddedToInventory, 0);
		TestEqual(TEXT("Full inventory: OverflowedToCrate should be 4"), ZeroSpace.OverflowedToCrate, 4);
		TestTrue(TEXT("Full inventory: bSpawnedCrate should be true"), ZeroSpace.bSpawnedCrate);
		TestEqual(TEXT("Full inventory: Crate should receive all 4 sprigs"), CrateSprigCount, 4);
	}

	// 2. Test chainsaw cutting vs Nobelisk/vehicle destruction of a host tree in a transient UWorld.
	FMWScopedTestWorld ScopedWorld;
	UWorld* World = ScopedWorld.World;
	if (!TestNotNull(TEXT("Transient test world should be created"), World))
	{
		return false;
	}

	AMWMistletoeSpawnSubsystem* Subsystem = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem should spawn"), Subsystem))
	{
		return false;
	}

	ULevel* Level = World->PersistentLevel;

	// Host tree 1: 2 clumps; Slot 0 already harvested manually, Slot 1 still hanging when chainsawed.
	const uint32 ChainsawTreeHash = 0x55551111u;
	AMWMistletoeFoliage* Tree1Slot0 = World->SpawnActor<AMWMistletoeFoliage>();
	AMWMistletoeFoliage* Tree1Slot1 = World->SpawnActor<AMWMistletoeFoliage>();
	Subsystem->RegisterActiveMistletoe(Tree1Slot0, Level, ChainsawTreeHash, 0);
	Subsystem->RegisterActiveMistletoe(Tree1Slot1, Level, ChainsawTreeHash, 1);

	Tree1Slot0->MarkHarvested();
	Subsystem->NotifyMistletoeSlotHarvested(ChainsawTreeHash, 0, Tree1Slot0);

	const FMWSprigAwardResult ChainsawResult = Subsystem->HandleHostTreeRemoved(
		ChainsawTreeHash,
		EMWMistletoeTreeRemovalCause::Chainsaw,
		nullptr);

	TestTrue(
		TEXT("Chainsawing host tree with 1 unharvested clump must roll [MinDropCount, MaxDropCount] (4-10) sprigs"),
		ChainsawResult.TotalRolled >= AMWMistletoeFoliage::MinDropCount
			&& ChainsawResult.TotalRolled <= AMWMistletoeFoliage::MaxDropCount);
	TestTrue(TEXT("Remaining clump must be marked harvested after chainsawing host tree"), Tree1Slot1->IsHarvested());
	TestTrue(TEXT("Slot 0 must be marked collected"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(ChainsawTreeHash, 0));
	TestTrue(TEXT("Slot 1 must be marked collected"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(ChainsawTreeHash, 1));
	TestEqual(TEXT("No active clumps should remain on chainsawed tree"), Subsystem->GetStats().ActiveMistletoes, 0);

	// Repeated removal of the same tree hash must be a no-op (no double drops).
	const FMWSprigAwardResult RepeatResult = Subsystem->HandleHostTreeRemoved(
		ChainsawTreeHash,
		EMWMistletoeTreeRemovalCause::Chainsaw,
		nullptr);
	TestEqual(TEXT("Repeated tree removal must yield 0 sprigs"), RepeatResult.TotalRolled, 0);

	// Host tree 2: 2 clumps destroyed by Nobelisk / vehicle -> 0 sprigs dropped, both slots persisted as destroyed.
	const uint32 DestroyedTreeHash = 0x99992222u;
	AMWMistletoeFoliage* Tree2Slot0 = World->SpawnActor<AMWMistletoeFoliage>();
	AMWMistletoeFoliage* Tree2Slot1 = World->SpawnActor<AMWMistletoeFoliage>();
	Subsystem->RegisterActiveMistletoe(Tree2Slot0, Level, DestroyedTreeHash, 0);
	Subsystem->RegisterActiveMistletoe(Tree2Slot1, Level, DestroyedTreeHash, 1);

	const FMWSprigAwardResult DestroyResult = Subsystem->HandleHostTreeRemoved(
		DestroyedTreeHash,
		EMWMistletoeTreeRemovalCause::Destroyed,
		nullptr);

	TestEqual(TEXT("Destroying host tree (Nobelisk/vehicle) must drop 0 sprigs"), DestroyResult.TotalRolled, 0);
	TestFalse(TEXT("Destroying host tree must not spawn an overflow crate"), DestroyResult.bSpawnedCrate);
	TestTrue(TEXT("Tree2Slot0 must be marked harvested/destroyed"), Tree2Slot0->IsHarvested());
	TestTrue(TEXT("Tree2Slot1 must be marked harvested/destroyed"), Tree2Slot1->IsHarvested());
	TestTrue(TEXT("Destroyed tree Slot 0 must be persisted"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(DestroyedTreeHash, 0));
	TestTrue(TEXT("Destroyed tree Slot 1 must be persisted"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(DestroyedTreeHash, 1));
	TestEqual(TEXT("All active clumps across both trees should now be gone"), Subsystem->GetStats().ActiveMistletoes, 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWClumpSlotProtocolPathsTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.ClumpSlotProtocolPaths",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWClumpSlotProtocolPathsTest::RunTest(const FString& Parameters)
{
	FMWScopedTestWorld ScopedWorld;
	ScopedWorld.InitializeActors();
	ScopedWorld.AddWorldContext();
	UWorld* World = ScopedWorld.World;
	if (!TestNotNull(TEXT("Transient test world should be created"), World))
	{
		return false;
	}

	AMWMistletoeSpawnSubsystem* Subsystem = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem should spawn"), Subsystem))
	{
		return false;
	}

	ULevel* Level = World->PersistentLevel;
	auto Bind = [&](uint32 Hash, int32 Slot)
	{
		AMWMistletoeFoliage* Clump = World->SpawnActor<AMWMistletoeFoliage>();
		// EndPlay (the chainsaw and teardown paths) only runs for actors that began play.
		Clump->DispatchBeginPlay();
		Subsystem->RegisterActiveMistletoe(Clump, Level, Hash, Slot);
		return Clump;
	};
	auto IsCollected = [&](uint32 Hash, int32 Slot)
	{
		return FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(Hash, Slot);
	};

	// 1. Manual harvest (E): slot saved, sprigs as rolled by the caller.
	{
		AMWMistletoeFoliage* Clump = Bind(0xA001u, 0);
		const FMWSprigAwardResult Result = Clump->HarvestManuallyWithCallbacks(
			6,
			nullptr,
			[](const FInventoryStack& Stack) { return Stack.NumItems; },
			[](const TArray<FInventoryStack>&) { return true; });
		TestEqual(TEXT("Manual harvest awards the rolled count"), Result.TotalRolled, 6);
		TestTrue(TEXT("Manual harvest marks the clump harvested"), Clump->IsHarvested());
		TestTrue(TEXT("Manual harvest saves the slot"), IsCollected(0xA001u, 0));
		TestEqual(TEXT("Manual harvest removes the clump from the registry"), Subsystem->GetStats().ActiveMistletoes, 0);
	}

	// 1b. Failed manual harvest (neither inventory nor crate accepted): nothing saved, clump intact.
	{
		AMWMistletoeFoliage* Clump = Bind(0xA002u, 0);
		Clump->HarvestManuallyWithCallbacks(
			5,
			nullptr,
			[](const FInventoryStack&) { return 0; },
			[](const TArray<FInventoryStack>&) { return false; });
		TestFalse(TEXT("Failed manual harvest keeps the clump"), Clump->IsHarvested());
		TestFalse(TEXT("Failed manual harvest saves nothing"), IsCollected(0xA002u, 0));
		TestEqual(TEXT("Failed manual harvest keeps the clump active"), Subsystem->GetStats().ActiveMistletoes, 1);
		Subsystem->DespawnAllActiveMistletoes();
	}

	// 2. Chainsaw on the clump itself: the chainsaw reads the return stack then destroys the actor (EndPlay).
	{
		AMWMistletoeFoliage* Clump = Bind(0xA003u, 1);
		IFGChainsawableInterface::Execute_GetActorChainsawReturn(Clump);
		TestFalse(TEXT("Chainsaw return query does not save the slot"), IsCollected(0xA003u, 1));
		Clump->Destroy();
		TestTrue(TEXT("Chainsawing the clump (EndPlay Destroyed) saves the slot"), IsCollected(0xA003u, 1));
		TestEqual(TEXT("Chainsawed clump leaves the registry"), Subsystem->GetStats().ActiveMistletoes, 0);
	}

	// 3. Chainsaw cut of the host tree: slots saved, one rolled drop count per unharvested clump, no second report.
	{
		const int32 CollectedBeforeTreeCut = Subsystem->GetStats().CollectedSlots;
		AMWMistletoeFoliage* ClumpA = Bind(0xA004u, 0);
		AMWMistletoeFoliage* ClumpB = Bind(0xA004u, 1);
		const FMWSprigAwardResult Result = Subsystem->HandleHostTreeRemoved(0xA004u, EMWMistletoeTreeRemovalCause::Chainsaw, nullptr);
		TestTrue(
			TEXT("Tree chainsaw cut rolls two clumps' worth of sprigs"),
			Result.TotalRolled >= 2 * AMWMistletoeFoliage::MinDropCount && Result.TotalRolled <= 2 * AMWMistletoeFoliage::MaxDropCount);
		TestTrue(TEXT("Tree chainsaw cut consumes clump A"), ClumpA->IsHarvested());
		TestTrue(TEXT("Tree chainsaw cut consumes clump B"), ClumpB->IsHarvested());
		TestTrue(TEXT("Tree chainsaw cut saves slot 0"), IsCollected(0xA004u, 0));
		TestTrue(TEXT("Tree chainsaw cut saves slot 1"), IsCollected(0xA004u, 1));
		TestEqual(TEXT("Tree chainsaw cut empties the registry"), Subsystem->GetStats().ActiveMistletoes, 0);
		ClumpA->Destroy();
		ClumpB->Destroy();
		TestEqual(TEXT("Destroying consumed clumps afterwards changes nothing"), Subsystem->GetStats().CollectedSlots, CollectedBeforeTreeCut + 2);
	}

	// 4. Nobelisk/explosion: on the clump (radial damage) and on the host tree (Destroyed cause).
	{
		AMWMistletoeFoliage* Clump = Bind(0xA005u, 0);
		FRadialDamageEvent RadialDamage;
		RadialDamage.Origin = Clump->GetActorLocation();
		Clump->TakeDamage(100.0f, RadialDamage, nullptr, nullptr);
		TestTrue(TEXT("Radial damage harvests the clump"), Clump->IsHarvested());
		TestTrue(TEXT("Radial damage saves the slot via the bound owner"), IsCollected(0xA005u, 0));

		AMWMistletoeFoliage* TreeClump = Bind(0xA006u, 0);
		const FMWSprigAwardResult Result = Subsystem->HandleHostTreeRemoved(0xA006u, EMWMistletoeTreeRemovalCause::Destroyed, nullptr);
		TestEqual(TEXT("Destroyed host tree yields no sprigs"), Result.TotalRolled, 0);
		TestTrue(TEXT("Destroyed host tree consumes the clump"), TreeClump->IsHarvested());
		TestTrue(TEXT("Destroyed host tree saves the slot"), IsCollected(0xA006u, 0));
	}

	// 5. Vehicle overlap: same server path as destruction.
	{
		AMWMistletoeFoliage* Clump = Bind(0xA007u, 0);
		AFGVehicle* Vehicle = World->SpawnActor<AFGVehicle>();
		if (TestNotNull(TEXT("AFGVehicle must spawn in the test world for the vehicle path"), Vehicle))
		{
			FMWFoliageTestAccess::SimulateVehicleOverlap(Clump, Vehicle);
			TestTrue(TEXT("Vehicle overlap harvests the clump"), Clump->IsHarvested());
			TestTrue(TEXT("Vehicle overlap saves the slot"), IsCollected(0xA007u, 0));
		}
	}

	// 6. Level unload and FICSMAS end: despawn without saving the slot.
	{
		const int32 CollectedBefore = Subsystem->GetStats().CollectedSlots;
		Bind(0xA008u, 0);
		Subsystem->DespawnLevelMistletoes(Level);
		TestFalse(TEXT("Level unload does not save the slot"), IsCollected(0xA008u, 0));

		Bind(0xA009u, 0);
		FMWSpawnSubsystemTestAccess::SpawningEnabled(Subsystem) = true;
		Subsystem->ObserveFicsmas(false, 2026);
		TestEqual(TEXT("FICSMAS end despawns the clump"), Subsystem->GetStats().ActiveMistletoes, 0);
		TestFalse(TEXT("FICSMAS end does not save the slot"), IsCollected(0xA009u, 0));
		TestEqual(TEXT("Despawn paths save nothing"), Subsystem->GetStats().CollectedSlots, CollectedBefore);
	}

	// 7. Console-spawned (unbound) clump: nothing is ever persisted.
	{
		const int32 CollectedBefore = Subsystem->GetStats().CollectedSlots;
		AMWMistletoeFoliage* ConsoleClump = World->SpawnActor<AMWMistletoeFoliage>();
		ConsoleClump->DispatchBeginPlay();
		FRadialDamageEvent RadialDamage;
		ConsoleClump->TakeDamage(100.0f, RadialDamage, nullptr, nullptr);
		TestTrue(TEXT("Console clump is harvested by radial damage"), ConsoleClump->IsHarvested());
		ConsoleClump->Destroy();
		TestFalse(TEXT("Console clump went through destruction (EndPlay)"), IsValid(ConsoleClump));
		TestEqual(TEXT("Console clump persists nothing"), Subsystem->GetStats().CollectedSlots, CollectedBefore);
	}

	// 8. World teardown: no report while tearing down, and no dangling owner when the subsystem dies first.
	{
		AMWMistletoeFoliage* TearingDownClump = Bind(0xA00Au, 0);
		World->bIsTearingDown = true;
		TearingDownClump->Destroy();
		World->bIsTearingDown = false;
		TestFalse(TEXT("Clump was destroyed (EndPlay ran) during teardown"), IsValid(TearingDownClump));
		TestFalse(TEXT("EndPlay during world teardown does not save the slot"), IsCollected(0xA00Au, 0));

		AMWMistletoeFoliage* OrphanClump = Bind(0xA00Bu, 0);
		Subsystem->Destroy();
		OrphanClump->Destroy();
		TestFalse(TEXT("Clump outliving its owner was destroyed (EndPlay ran)"), IsValid(OrphanClump));
		TestFalse(TEXT("Clump outliving its owner reports nothing"), IsCollected(0xA00Bu, 0));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWChainsawContextSeamTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.ChainsawContextSeam",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWChainsawContextSeamTest::RunTest(const FString& Parameters)
{
	FMWScopedTestWorld ScopedWorld;
	UWorld* World = ScopedWorld.World;
	if (!TestNotNull(TEXT("Transient test world should be created"), World))
	{
		return false;
	}

	AMWMistletoeSpawnSubsystem* Subsystem = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem should spawn"), Subsystem))
	{
		return false;
	}

	ULevel* Level = World->PersistentLevel;
	const uint32 ChainsawHash = 0x1111AAAAu;
	const uint32 DestroyedHash = 0x2222BBBBu;
	AMWMistletoeFoliage* ChainsawClump = World->SpawnActor<AMWMistletoeFoliage>();
	AMWMistletoeFoliage* DestroyedClump = World->SpawnActor<AMWMistletoeFoliage>();
	Subsystem->RegisterActiveMistletoe(ChainsawClump, Level, ChainsawHash, 0);
	Subsystem->RegisterActiveMistletoe(DestroyedClump, Level, DestroyedHash, 0);

	TestFalse(TEXT("No chainsaw context initially"), Subsystem->IsInChainsawContext());

	// Inside the guard the removal is attributed to the chainsaw (the sprig roll itself is stubbed in editor
	// builds, so only observable state is asserted).
	{
		AMWMistletoeSpawnSubsystem::FScopedChainsawContext Context(Subsystem, nullptr);
		TestTrue(TEXT("Chainsaw context active inside guard"), Subsystem->IsInChainsawContext());

		const uint32 Hashes[] = { ChainsawHash };
		TestTrue(
			TEXT("Inside guard the seam applies the Chainsaw cause"),
			Subsystem->HandleHostTreesRemoved(Hashes) == EMWMistletoeTreeRemovalCause::Chainsaw);

		TestTrue(TEXT("Chainsaw-cut clump consumed"), ChainsawClump->IsHarvested());
		TestTrue(TEXT("Chainsaw-cut slot collected"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(ChainsawHash, 0));
		TestEqual(TEXT("Chainsaw-cut tree removed from registry"), Subsystem->GetStats().ActiveMistletoes, 1);
	}
	TestFalse(TEXT("Chainsaw context cleared after guard"), Subsystem->IsInChainsawContext());

	// Outside the guard the removal is a plain destruction.
	{
		const uint32 Hashes[] = { DestroyedHash };
		TestTrue(
			TEXT("Outside guard the seam applies the Destroyed cause"),
			Subsystem->HandleHostTreesRemoved(Hashes) == EMWMistletoeTreeRemovalCause::Destroyed);
		TestTrue(TEXT("Destroyed clump consumed"), DestroyedClump->IsHarvested());
		TestTrue(TEXT("Destroyed slot collected"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(DestroyedHash, 0));
		TestEqual(TEXT("No active clumps remain"), Subsystem->GetStats().ActiveMistletoes, 0);
	}

	// Nested guards restore the previous depth.
	{
		AMWMistletoeSpawnSubsystem::FScopedChainsawContext Outer(Subsystem, nullptr);
		{
			AMWMistletoeSpawnSubsystem::FScopedChainsawContext Inner(Subsystem, nullptr);
			TestTrue(TEXT("Inner guard keeps context active"), Subsystem->IsInChainsawContext());
		}
		TestTrue(TEXT("Outer guard still active after inner guard ends"), Subsystem->IsInChainsawContext());
	}
	TestFalse(TEXT("Context cleared after both guards end"), Subsystem->IsInChainsawContext());

	// Player propagation: an outer guard's player survives an inner null-player guard and is restored afterwards.
	if (AFGCharacterPlayer* Player = World->SpawnActor<AFGCharacterPlayer>())
	{
		{
			AMWMistletoeSpawnSubsystem::FScopedChainsawContext Outer(Subsystem, Player);
			TestTrue(TEXT("Outer guard sets player"), Subsystem->GetChainsawContextPlayer() == Player);
			{
				AMWMistletoeSpawnSubsystem::FScopedChainsawContext Inner(Subsystem, nullptr);
				TestTrue(TEXT("Inner null-player guard keeps outer player"), Subsystem->GetChainsawContextPlayer() == Player);
			}
			TestTrue(TEXT("Player kept after inner guard ends"), Subsystem->GetChainsawContextPlayer() == Player);
		}
		TestTrue(TEXT("Player cleared after outer guard ends"), Subsystem->GetChainsawContextPlayer() == nullptr);
	}
	else
	{
		AddInfo(TEXT("AFGCharacterPlayer could not be spawned in the transient world; player propagation check skipped"));
	}

	// A guard built from a null chainsaw is a no-op.
	{
		AMWMistletoeSpawnSubsystem::FScopedChainsawContext NullContext(static_cast<AFGChainsaw*>(nullptr));
		TestFalse(TEXT("Null chainsaw guard must not activate context"), Subsystem->IsInChainsawContext());
	}
	TestFalse(TEXT("Context still inactive after null guard"), Subsystem->IsInChainsawContext());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWActiveRegistryTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.ActiveRegistry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWActiveRegistryTest::RunTest(const FString& Parameters)
{
	FMWScopedTestWorld WorldA;
	FMWScopedTestWorld WorldB;
	if (!TestNotNull(TEXT("World A"), WorldA.World) || !TestNotNull(TEXT("World B"), WorldB.World))
	{
		return false;
	}

	ULevel* LevelA = WorldA.World->PersistentLevel;
	ULevel* LevelB = WorldB.World->PersistentLevel;
	auto SpawnClump = [&]() { return WorldA.World->SpawnActor<AMWMistletoeFoliage>(); };

	const uint32 Tree1 = 0x101u;
	const uint32 Tree2 = 0x202u;

	// Add / IsActive / counts; null actor rejected.
	{
		FMWActiveMistletoeRegistry Registry;
		TestFalse(TEXT("Null actor must be rejected"), Registry.Add(nullptr, LevelA, Tree1, 0));
		AMWMistletoeFoliage* A0 = SpawnClump();
		AMWMistletoeFoliage* A1 = SpawnClump();
		AMWMistletoeFoliage* B0 = SpawnClump();
		TestTrue(TEXT("Add A0"), Registry.Add(A0, LevelA, Tree1, 0));
		TestTrue(TEXT("Add A1"), Registry.Add(A1, LevelA, Tree1, 1));
		TestTrue(TEXT("Add B0"), Registry.Add(B0, LevelB, Tree2, 0));
		TestTrue(TEXT("(Tree1,0) active"), Registry.IsActive(Tree1, 0));
		TestFalse(TEXT("(Tree2,1) not active"), Registry.IsActive(Tree2, 1));
		TestEqual(TEXT("Active count"), Registry.GetActiveCount(), 3);
		TestEqual(TEXT("Active tree count"), Registry.GetActiveTreeCount(), 2);
		TestTrue(TEXT("HasTree Tree1"), Registry.HasTree(Tree1));

		TArray<AMWMistletoeFoliage*> Actors;
		Registry.GetActiveActors(Actors);
		TestEqual(TEXT("GetActiveActors count"), Actors.Num(), 3);
		Registry.GetActiveForTree(Tree1, Actors);
		TestEqual(TEXT("GetActiveForTree(Tree1) count"), Actors.Num(), 2);
		Registry.GetActiveForTree(0xDEADu, Actors);
		TestEqual(TEXT("GetActiveForTree(unknown) empty"), Actors.Num(), 0);

		// RemoveTree removes only that tree and keeps indices consistent.
		const TArray<FMWActiveMistletoeRecord> RemovedTree = Registry.RemoveTree(Tree1);
		TestEqual(TEXT("RemoveTree returns both slots"), RemovedTree.Num(), 2);
		TestFalse(TEXT("HasTree Tree1 gone"), Registry.HasTree(Tree1));
		TestEqual(TEXT("Remaining count after RemoveTree"), Registry.GetActiveCount(), 1);
		TestEqual(TEXT("RemoveLevel(A) after RemoveTree finds nothing"), Registry.RemoveLevel(LevelA).Num(), 0);
		TestEqual(TEXT("RemoveTree on unknown tree is empty"), Registry.RemoveTree(Tree1).Num(), 0);
	}

	// RemoveLevel only removes the matching level.
	{
		FMWActiveMistletoeRegistry Registry;
		Registry.Add(SpawnClump(), LevelA, Tree1, 0);
		Registry.Add(SpawnClump(), LevelA, Tree2, 0);
		Registry.Add(SpawnClump(), LevelB, Tree2, 1);
		const TArray<FMWActiveMistletoeRecord> RemovedLevel = Registry.RemoveLevel(LevelA);
		TestEqual(TEXT("RemoveLevel(A) returns 2"), RemovedLevel.Num(), 2);
		TestEqual(TEXT("Level B record remains"), Registry.GetActiveCount(), 1);
		TestTrue(TEXT("(Tree2,1) in level B still active"), Registry.IsActive(Tree2, 1));
		TestFalse(TEXT("(Tree2,0) removed with level A"), Registry.IsActive(Tree2, 0));
		TestEqual(TEXT("Tree2 still counted once"), Registry.GetActiveTreeCount(), 1);
		TestEqual(TEXT("RemoveLevel(null) is empty"), Registry.RemoveLevel(nullptr).Num(), 0);
	}

	// RemoveSlot with ExpectedActor semantics and re-Add replacing.
	{
		FMWActiveMistletoeRegistry Registry;
		AMWMistletoeFoliage* Original = SpawnClump();
		AMWMistletoeFoliage* Other = SpawnClump();
		Registry.Add(Original, LevelA, Tree1, 0);

		TestFalse(TEXT("Mismatched expected actor is a no-op"), Registry.RemoveSlot(Tree1, 0, Other));
		TestTrue(TEXT("Slot still active after mismatched removal"), Registry.IsActive(Tree1, 0));

		FMWActiveMistletoeRecord Removed;
		TestTrue(TEXT("Matching expected actor removes"), Registry.RemoveSlot(Tree1, 0, Original, &Removed));
		TestEqual(TEXT("Removed record slot key"), Removed.SlotKey, FMWActiveMistletoeRegistry::PackSlotKey(Tree1, 0));
		TestFalse(TEXT("Slot gone"), Registry.IsActive(Tree1, 0));
		TestFalse(TEXT("HasTree gone"), Registry.HasTree(Tree1));
		TestFalse(TEXT("Removing again returns false"), Registry.RemoveSlot(Tree1, 0));

		// Replacing a still-valid different actor trips an ensure by design, so replace a stale record here.
		Registry.Add(Original, LevelA, Tree1, 0);
		Original->Destroy();
		Registry.Add(Other, LevelA, Tree1, 0);
		TestEqual(TEXT("Re-adding the same slot replaces (count 1)"), Registry.GetActiveCount(), 1);
		TArray<AMWMistletoeFoliage*> Actors;
		Registry.GetActiveForTree(Tree1, Actors);
		TestEqual(TEXT("Tree has one actor after replace"), Actors.Num(), 1);
		TestTrue(TEXT("Replacement actor is tracked"), Actors.Num() == 1 && Actors[0] == Other);
		TestEqual(TEXT("Level index has no duplicate"), Registry.RemoveLevel(LevelA).Num(), 1);
	}

	// RemoveSlot with ExpectedActor set while the tracked actor is stale still removes.
	{
		FMWActiveMistletoeRegistry Registry;
		AMWMistletoeFoliage* Stale = SpawnClump();
		AMWMistletoeFoliage* Expected = SpawnClump();
		Registry.Add(Stale, LevelA, Tree1, 0);
		Stale->Destroy();
		TestTrue(TEXT("Stale tracked actor does not block removal"), Registry.RemoveSlot(Tree1, 0, Expected));
		TestFalse(TEXT("HasTree gone"), Registry.HasTree(Tree1));
	}

	// Reset drops everything.
	{
		FMWActiveMistletoeRegistry Registry;
		Registry.Add(SpawnClump(), LevelA, Tree1, 0);
		Registry.Reset();
		TestEqual(TEXT("Reset empties"), Registry.GetActiveCount(), 0);
		TestFalse(TEXT("Reset clears tree index"), Registry.HasTree(Tree1));
		TestEqual(TEXT("Reset clears level index"), Registry.RemoveLevel(LevelA).Num(), 0);
	}

	// Destroyed actor is not active but its record is still returned by RemoveTree.
	{
		FMWActiveMistletoeRegistry Registry;
		AMWMistletoeFoliage* Doomed = SpawnClump();
		Registry.Add(Doomed, LevelA, Tree1, 0);
		Doomed->Destroy();
		TestFalse(TEXT("Destroyed actor is not active"), Registry.IsActive(Tree1, 0));
		TestEqual(TEXT("Destroyed actor not counted"), Registry.GetActiveCount(), 0);
		TestEqual(TEXT("Tree with only stale actors not counted"), Registry.GetActiveTreeCount(), 0);
		TestTrue(TEXT("HasTree still true for stale record"), Registry.HasTree(Tree1));
		TestEqual(TEXT("RemoveTree still returns stale record"), Registry.RemoveTree(Tree1).Num(), 1);
	}

	// RemoveAll empties everything.
	{
		FMWActiveMistletoeRegistry Registry;
		Registry.Add(SpawnClump(), LevelA, Tree1, 0);
		Registry.Add(SpawnClump(), LevelB, Tree2, 0);
		TestEqual(TEXT("RemoveAll returns all records"), Registry.RemoveAll().Num(), 2);
		TestEqual(TEXT("Count is 0"), Registry.GetActiveCount(), 0);
		TestEqual(TEXT("Tree count is 0"), Registry.GetActiveTreeCount(), 0);
		TestFalse(TEXT("HasTree false"), Registry.HasTree(Tree1));
		TestEqual(TEXT("Level index empty"), Registry.RemoveLevel(LevelA).Num(), 0);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWScanCoreHostTreeRecordsTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.ScanCoreHostTreeRecords",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWScanCoreHostTreeRecordsTest::RunTest(const FString& Parameters)
{
	FMWScopedTestWorld ScopedWorld;
	UWorld* World = ScopedWorld.World;
	if (!TestNotNull(TEXT("Transient test world should be created"), World))
	{
		return false;
	}

	AMWMistletoeSpawnSubsystem* Subsystem = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem should spawn in test world"), Subsystem))
	{
		return false;
	}

	ULevel* Level = World->PersistentLevel;
	const FBox LocalBounds(FVector(-350.0, -350.0, -100.0), FVector(350.0, 350.0, 1100.0));

	// Build tree records (no snap handle) and the expected slot set straight from the placement plan.
	TArray<FMWHostTreeRecord> Trees;
	TSet<uint64> ExpectedSlots;
	int32 TotalPlannedSlots = 0;
	TArray<TPair<uint32, int32>> ExpectedKeys;
	TMap<uint32, TArray<FVector>> ExpectedLocations;
	TArray<FMWMistletoeSlotPlan> Plan;
	for (uint32 Index = 0; Index < 40; ++Index)
	{
		FMWHostTreeRecord& Record = Trees.AddDefaulted_GetRef();
		Record.TreeWorldTransform = FTransform(FRotator(0.0f, 11.0f * Index, 0.0f), FVector(1000.0 * Index, 250.0 * Index, 100.0));
		Record.TreeHash = FMWMistletoeTreePlacement::ComputeTreeLocationHash(Record.TreeWorldTransform.GetLocation());
		Record.MeshLocalBounds = LocalBounds;

		FMWMistletoeTreePlacement::BuildTreeMistletoePlan(Record.TreeHash, Record.TreeWorldTransform, Record.MeshLocalBounds, Plan);
		for (const FMWMistletoeSlotPlan& Slot : Plan)
		{
			++TotalPlannedSlots;
			ExpectedSlots.Add((static_cast<uint64>(Record.TreeHash) << 32) | static_cast<uint32>(Slot.SlotIndex));
			ExpectedKeys.Emplace(Record.TreeHash, Slot.SlotIndex);
			ExpectedLocations.FindOrAdd(Record.TreeHash).Add(Slot.WorldTransform.GetLocation());
		}
	}
	TestEqual(TEXT("Sum of plan sizes equals the distinct expected slot keys"), TotalPlannedSlots, ExpectedSlots.Num());
	if (!TestTrue(TEXT("Sample trees must yield at least one planned slot"), ExpectedSlots.Num() > 0))
	{
		return false;
	}

	// 1. Spawned count matches the plan.
	const int32 Spawned = FMWSpawnSubsystemTestAccess::SpawnForHostTrees(Subsystem, Level, Trees);
	TestEqual(TEXT("Spawned clump count must match BuildTreeMistletoePlan for the records"), Spawned, ExpectedSlots.Num());
	TestEqual(TEXT("All spawned clumps are active"), Subsystem->GetStats().ActiveMistletoes, ExpectedSlots.Num());

	auto ExpectAllActive = [&](const TCHAR* Context)
	{
		for (const TPair<uint32, int32>& Key : ExpectedKeys)
		{
			TestTrue(FString::Printf(TEXT("%s: slot (%08x, %d) must be active"), Context, Key.Key, Key.Value),
				FMWSpawnSubsystemTestAccess::Registry(Subsystem).IsActive(Key.Key, Key.Value));
		}
	};
	ExpectAllActive(TEXT("After first scan"));

	// Without a snap handle each clump stands exactly on its planned fallback location.
	for (const TPair<uint32, TArray<FVector>>& Entry : ExpectedLocations)
	{
		TArray<AMWMistletoeFoliage*> Actors;
		FMWSpawnSubsystemTestAccess::Registry(Subsystem).GetActiveForTree(Entry.Key, Actors);
		TestEqual(TEXT("Active clumps per tree match the plan"), Actors.Num(), Entry.Value.Num());
		for (const AMWMistletoeFoliage* Actor : Actors)
		{
			bool bMatches = false;
			for (const FVector& Expected : Entry.Value)
			{
				bMatches |= Actor && Actor->GetActorLocation().Equals(Expected, 0.5);
			}
			TestTrue(TEXT("Clump without snap handle stands on the planned fallback location"), bMatches);
		}
	}

	// 2. Idempotency.
	TestEqual(TEXT("Rescanning the same records must not duplicate clumps"), FMWSpawnSubsystemTestAccess::SpawnForHostTrees(Subsystem, Level, Trees), 0);
	TestEqual(TEXT("Active count unchanged after rescan"), Subsystem->GetStats().ActiveMistletoes, ExpectedSlots.Num());

	// 3. Level despawn + rescan restores the same slots (nothing marked collected).
	Subsystem->DespawnLevelMistletoes(Level);
	TestEqual(TEXT("Despawn leaves no active clumps"), Subsystem->GetStats().ActiveMistletoes, 0);
	TestEqual(TEXT("Despawn does not collect slots"), Subsystem->GetStats().CollectedSlots, 0);
	TestEqual(TEXT("Rescan after despawn recreates the same number of clumps"), FMWSpawnSubsystemTestAccess::SpawnForHostTrees(Subsystem, Level, Trees), ExpectedSlots.Num());
	TestEqual(TEXT("Active count restored after rescan"), Subsystem->GetStats().ActiveMistletoes, ExpectedSlots.Num());
	ExpectAllActive(TEXT("After despawn + rescan"));

	// 4. A collected slot is not spawned again.
	Subsystem->DespawnLevelMistletoes(Level);
	uint32 CollectedHash = 0;
	int32 CollectedSlot = 0;
	for (const FMWHostTreeRecord& Record : Trees)
	{
		FMWMistletoeTreePlacement::BuildTreeMistletoePlan(Record.TreeHash, Record.TreeWorldTransform, Record.MeshLocalBounds, Plan);
		if (!Plan.IsEmpty())
		{
			CollectedHash = Record.TreeHash;
			CollectedSlot = Plan[0].SlotIndex;
			break;
		}
	}
	Subsystem->NotifyMistletoeSlotHarvested(CollectedHash, CollectedSlot);
	TestTrue(TEXT("Slot is collected in the ledger"), FMWSpawnSubsystemTestAccess::Ledger(Subsystem).IsCollected(CollectedHash, CollectedSlot));
	TestFalse(TEXT("Collected slot must not be active"), FMWSpawnSubsystemTestAccess::Registry(Subsystem).IsActive(CollectedHash, CollectedSlot));
	TestEqual(TEXT("Collected slot is skipped by the scan core"), FMWSpawnSubsystemTestAccess::SpawnForHostTrees(Subsystem, Level, Trees), ExpectedSlots.Num() - 1);
	TestFalse(TEXT("Collected slot stays inactive after rescan"), FMWSpawnSubsystemTestAccess::Registry(Subsystem).IsActive(CollectedHash, CollectedSlot));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSeasonOrchestrationTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.SeasonOrchestrationAfterLoad",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSeasonOrchestrationTest::RunTest(const FString& Parameters)
{
	FMWScopedTestWorld ScopedWorld;
	UWorld* World = ScopedWorld.World;
	if (!TestNotNull(TEXT("Transient test world should be created"), World))
	{
		return false;
	}

	AMWMistletoeSpawnSubsystem* Subsystem = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("AMWMistletoeSpawnSubsystem should spawn"), Subsystem))
	{
		return false;
	}

	ULevel* Level = World->PersistentLevel;
	Level->bIsVisible = true;

	// Case 1: save says Active, but BeginPlay did not see a known/active event (spawning disabled this session, nothing queued).
	// The first known-active observation in the same season must still queue a scan.
	FMWSpawnSubsystemTestAccess::SeasonState(Subsystem) = EMWFicsmasSeasonState::Active;
	FMWSpawnSubsystemTestAccess::SeasonId(Subsystem) = 2026;
	FMWSpawnSubsystemTestAccess::SpawningEnabled(Subsystem) = false;
	FMWSpawnSubsystemTestAccess::PendingScans(Subsystem).Empty();

	Subsystem->ObserveFicsmas(true, 2026);
	TestTrue(TEXT("Saved Active + first known-active observation must queue a scan"), FMWSpawnSubsystemTestAccess::PendingScans(Subsystem).Contains(Level));
	TestEqual(TEXT("No slot reset in the same season"), Subsystem->GetStats().CollectedSlots, 0);

	// A further observation of the same state queues nothing new.
	FMWSpawnSubsystemTestAccess::PendingScans(Subsystem).Empty();
	Subsystem->ObserveFicsmas(true, 2026);
	TestEqual(TEXT("Repeated active observation must not queue again"), FMWSpawnSubsystemTestAccess::PendingScans(Subsystem).Num(), 0);

	// Case 2 (mirror): save says Inactive, but BeginPlay saw spawning enabled. A known-inactive observation must despawn.
	AMWMistletoeSpawnSubsystem* Mirror = World->SpawnActor<AMWMistletoeSpawnSubsystem>();
	if (!TestNotNull(TEXT("Second subsystem should spawn"), Mirror))
	{
		return false;
	}
	FMWSpawnSubsystemTestAccess::SeasonState(Mirror) = EMWFicsmasSeasonState::Inactive;
	FMWSpawnSubsystemTestAccess::SeasonId(Mirror) = 2025;
	FMWSpawnSubsystemTestAccess::SpawningEnabled(Mirror) = true;

	AMWMistletoeFoliage* Clump = World->SpawnActor<AMWMistletoeFoliage>();
	Mirror->RegisterActiveMistletoe(Clump, Level, 0x7001u, 0);
	TestEqual(TEXT("Clump is active before the observation"), Mirror->GetStats().ActiveMistletoes, 1);

	Mirror->ObserveFicsmas(false, 2026);
	TestEqual(TEXT("Saved Inactive + spawning enabled + known-inactive observation must despawn"), Mirror->GetStats().ActiveMistletoes, 0);
	TestEqual(TEXT("Despawn must not mark the clump collected"), Mirror->GetStats().CollectedSlots, 0);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
