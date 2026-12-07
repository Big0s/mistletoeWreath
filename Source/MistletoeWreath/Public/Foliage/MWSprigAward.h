#pragma once

#include "CoreMinimal.h"
#include "FGInventoryComponent.h"

class AActor;
class AFGCharacterPlayer;
class UWorld;

/**
 * Summary of awarding Mistletoe Sprigs to a player's inventory with crate overflow.
 */
struct MISTLETOEWREATH_API FMWSprigAwardResult
{
	int32 TotalRolled = 0;
	int32 AddedToInventory = 0;
	int32 OverflowedToCrate = 0;
	bool bSpawnedCrate = false;
};

/**
 * Awarding Mistletoe Sprigs: into the player's inventory first, the excess into a dismantle-style crate.
 * Shared by manual harvest and by the host tree removal (chainsaw) paths.
 */
namespace MWSprigAward
{
	/**
	 * Adds Count sprigs to the player's inventory and routes the excess into a CT_DismantleCrate spawned at the player's
	 * location (crate merging follows the player's setting). Without a player (or without an inventory) everything goes to
	 * the crate, spawned at FallbackLocation with merging allowed.
	 *
	 * @param ExtraIgnoredActor Actor ignored (besides the player) when placing the crate, e.g. the harvested clump.
	 * @param bNotifyPickUp     Calls Player->OnPickUpItem() when something was added to the inventory (chainsaw path).
	 */
	MISTLETOEWREATH_API FMWSprigAwardResult AwardToPlayer(
		UWorld* World,
		AFGCharacterPlayer* Player,
		int32 Count,
		const FVector& FallbackLocation,
		AActor* ExtraIgnoredActor = nullptr,
		bool bNotifyPickUp = false);

	/**
	 * Pure distribution (test seam): tries to add Count sprigs via AddToInventoryFn and routes any excess into an
	 * overflow crate via SpawnCrateFn.
	 */
	MISTLETOEWREATH_API FMWSprigAwardResult Distribute(
		int32 Count,
		TFunctionRef<int32(const FInventoryStack&)> AddToInventoryFn,
		TFunctionRef<bool(const TArray<FInventoryStack>&)> SpawnCrateFn);
}
