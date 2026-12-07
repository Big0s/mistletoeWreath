#pragma once

#include "CoreMinimal.h"
#include "FGFoliageResourceUserData.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;
class UWorld;

/**
 * Planned deterministic placement slot for a single mistletoe clump in a host tree's canopy.
 */
struct MISTLETOEWREATH_API FMWMistletoeSlotPlan
{
	int32 SlotIndex = 0;
	FTransform WorldTransform = FTransform::Identity;
};

/**
 * Pure deterministic helpers for deciduous host tree filtering, canopy placement,
 * branch collision snapping with fallback.
 */
struct MISTLETOEWREATH_API FMWMistletoeTreePlacement
{
	/** Fraction of eligible deciduous trees that host mistletoe (~35%, roughly 1 in 3 trees). */
	static constexpr float TreeSpawnProbability = 0.35f;

	/** Probability that a selected host tree gets 2 clumps instead of 1. */
	static constexpr float TwoClumpProbability = 0.45f;

	/** Mid-upper canopy height range expressed as fractions of the tree instance world bounding box height. */
	static constexpr float MinCanopyHeightFraction = 0.48f;
	static constexpr float MaxCanopyHeightFraction = 0.72f;

	/** Radial offset from trunk expressed as fractions of horizontal canopy radius (kept tight to branches). */
	static constexpr float MinRadialFraction = 0.12f;
	static constexpr float MaxRadialFraction = 0.34f;

	/** Maximum snap distance to a tree branch/trunk collision hit before falling back to canopy point. */
	static constexpr float MaxBranchSnapDistance = 260.0f;

	/** Outward offset along hit surface normal when snapping onto branch collision (root sits snugly on bark). */
	static constexpr float BranchSurfaceNormalOffset = 2.0f;

	/** Returns true if the given static mesh path or asset name belongs to the deciduous broadleaf tree whitelist. */
	static bool IsWhitelistedDeciduousTreePath(const FString& MeshPathOrName);

	/** Returns true if a foliage mesh with the given path/name and proximity category qualifies as a host tree. */
	static bool IsEligibleHostTree(const FString& MeshPathOrName, EProximityEffectTypes EffectCategory);

	/** Checks UFGFoliageResourceUserData (PET_Tree or PET_None) and the deciduous whitelist on a UStaticMesh asset. */
	static bool IsEligibleHostTreeMesh(const UStaticMesh* StaticMesh);

	/** Computes the stable uint32 location hash via AFGFoliageRemovalSubsystem (with Editor stub fallback). */
	static uint32 ComputeTreeLocationHash(const FVector& Location);

	/** Avalanches a uint32 tree location hash into a well-distributed deterministic PRNG seed. */
	static uint32 MixTreeSeed(uint32 TreeLocationHash);

	/** Deterministically selects whether a tree hosts 0, 1, or 2 mistletoe clumps and computes canopy fallback transforms. */
	static void BuildTreeMistletoePlan(
		uint32 TreeLocationHash,
		const FTransform& TreeWorldTransform,
		const FBox& MeshLocalBounds,
		TArray<FMWMistletoeSlotPlan>& OutSlots);

	/**
	 * Applies an optional branch collision snap result to a canopy fallback transform,
	 * verifying the hit is within MaxSnapDistance and the upper canopy height band.
	 */
	static FTransform ComputeBranchSnapOrFallbackTransform(
		const FTransform& FallbackTransform,
		bool bHitBranch,
		const FVector& HitLocation,
		const FVector& HitNormal,
		const FBox& TreeWorldBounds,
		float MaxSnapDistance = MaxBranchSnapDistance);

	/**
	 * Resolves the best world-space branch attachment transform for a mistletoe slot:
	 * 1) Real bark/branch anchors extracted & cached from the tree's UStaticMesh (RenderData / BodySetup),
	 * 2) Multi-ray complex/simple collision snap against the foliage HISM,
	 * 3) Outward-angled canopy fallback transform.
	 */
	static FTransform ResolveSpawnTransformInWorld(
		const UHierarchicalInstancedStaticMeshComponent* FoliageComponent,
		int32 InstanceIndex,
		const FTransform& TreeWorldTransform,
		const FBox& TreeWorldBounds,
		const FTransform& FallbackTransform,
		uint32 TreeLocationHash = 0,
		int32 SlotIndex = 0);
};
