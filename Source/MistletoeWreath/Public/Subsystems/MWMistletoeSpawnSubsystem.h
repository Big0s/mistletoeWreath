#pragma once

#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "Foliage/MWActiveMistletoeRegistry.h"
#include "Foliage/MWHarvestLedger.h"
#include "Foliage/MWMistletoeTreePlacement.h"
#include "Foliage/MWSprigAward.h"
#include "Subsystem/ModSubsystem.h"
#include "MWMistletoeSpawnSubsystem.generated.h"

class AFGChainsaw;
class AFGCharacterPlayer;
class APlayerController;
class AFGFoliageRemovalSubsystem;
class AMWMistletoeFoliage;
class AInstancedFoliageActor;
class UFoliageType;
class UHierarchicalInstancedStaticMeshComponent;
class ULevel;
class UWorld;

DECLARE_LOG_CATEGORY_EXTERN(LogMistletoeWreathSpawn, Log, All);

UENUM()
enum class EMWMistletoeTreeRemovalCause : uint8
{
	Chainsaw,
	Destroyed
};

/** Snapshot of spawn counters (debug console, diagnostics). */
struct MISTLETOEWREATH_API FMWSpawnStats
{
	/** Currently active spawned mistletoe actors tracked across loaded levels. */
	int32 ActiveMistletoes = 0;
	/** Host trees that currently have at least one active mistletoe clump. */
	int32 ActiveTrees = 0;
	/** Eligible deciduous tree instances across currently scanned loaded levels. */
	int32 EligibleTrees = 0;
	/** Cumulative number of clumps spawned by this subsystem during the session. */
	int32 TotalSpawned = 0;
	/** Collected/destroyed slots persisted by this subsystem. */
	int32 CollectedSlots = 0;
};

/**
 * One host tree instance of a level, as produced by the tree enumeration adapter (production: IFA/HISM, tests: a
 * hand-built array). Already excludes trees felled in the save.
 * Not to be stored across frames: SnapComponent is a raw pointer to a HISM.
 */
struct MISTLETOEWREATH_API FMWHostTreeRecord
{
	uint32 TreeHash = 0;
	FTransform TreeWorldTransform = FTransform::Identity;
	FBox MeshLocalBounds = FBox(ForceInit);
	/** Optional snap handle (HISM + InstanceIndex); when null the planned canopy transform is used unchanged. */
	const UHierarchicalInstancedStaticMeshComponent* SnapComponent = nullptr;
	int32 InstanceIndex = INDEX_NONE;
};

/**
 * Server-authoritative SML subsystem that procedurally spawns harvestable mistletoe
 * in deciduous tree crowns per streamed World Partition cell, persists only harvested/destroyed
 * (TreeLocationHash, SlotIndex) pairs, handles host tree cutting/destruction, and honors
 * the FICSMAS seasonal configuration toggle.
 */
UCLASS()
class MISTLETOEWREATH_API AMWMistletoeSpawnSubsystem
	: public AModSubsystem
	, public IFGSaveInterface
{
	GENERATED_BODY()

public:
	AMWMistletoeSpawnSubsystem();

	/** Returns the server-authoritative spawn subsystem in the given world, or nullptr on clients/unavailable. */
	static AMWMistletoeSpawnSubsystem* Get(const UObject* WorldContext);

	//~ Begin AActor interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End AActor interface

	//~ Begin IFGSaveInterface
	virtual bool ShouldSave_Implementation() const override;
	//~ End IFGSaveInterface

	/** Returns a snapshot of the spawn counters. */
	FMWSpawnStats GetStats() const;

	/** Registers an externally spawned mistletoe clump (used by scanning and automated tests). */
	void RegisterActiveMistletoe(
		AMWMistletoeFoliage* Mistletoe,
		ULevel* SourceLevel,
		uint32 TreeLocationHash,
		int32 SlotIndex);

	/** Called by AMWMistletoeFoliage when harvested or destroyed directly. */
	void NotifyMistletoeSlotHarvested(
		uint32 TreeLocationHash,
		int32 SlotIndex,
		AMWMistletoeFoliage* SourceActor = nullptr);

	/**
	 * Handles removal of a host tree from the world:
	 * - Chainsaw: harvests remaining unharvested clumps (1-3 Mistletoe Sprigs each, overflowing to crate) and persists slots.
	 * - Destroyed (Nobelisk/vehicle/etc.): destroys remaining clumps without drop and persists slots.
	 */
	FMWSprigAwardResult HandleHostTreeRemoved(
		uint32 TreeLocationHash,
		EMWMistletoeTreeRemovalCause Cause,
		AFGCharacterPlayer* ChainsawPlayer = nullptr);

	/**
	 * Single seam for host tree removals. Decides the removal cause once: Chainsaw while a
	 * FScopedChainsawContext is active, Destroyed otherwise (Nobelisk/vehicle/etc.), and resolves the
	 * chainsaw player (scoped player, else the Instigator's pawn). Calls HandleHostTreeRemoved per hash.
	 * Returns the cause that was applied.
	 */
	EMWMistletoeTreeRemovalCause HandleHostTreesRemoved(TArrayView<const uint32> TreeHashes, APlayerController* InstigatorController = nullptr);

	/** True while at least one FScopedChainsawContext is alive for this subsystem. */
	bool IsInChainsawContext() const { return ChainsawContextDepth > 0; }

	/** Player attributed to the active chainsaw context (null when none). */
	AFGCharacterPlayer* GetChainsawContextPlayer() const { return ChainsawContextPlayer.Get(); }

	/**
	 * RAII guard marking that AFGChainsaw is executing a tree removal on the authority, so removals
	 * observed meanwhile are attributed to the chainsaw. Restores the previous state on destruction.
	 */
	struct MISTLETOEWREATH_API FScopedChainsawContext
	{
		/** Resolves the subsystem from the chainsaw's world; no-op for null chainsaw, no authority or no subsystem. */
		explicit FScopedChainsawContext(AFGChainsaw* Chainsaw);

		/** TEST-ONLY: enters the context for an explicit subsystem/player. Production code must use the AFGChainsaw overload. */
		FScopedChainsawContext(AMWMistletoeSpawnSubsystem* InSubsystem, AFGCharacterPlayer* Player);

		~FScopedChainsawContext();

		UE_NONCOPYABLE(FScopedChainsawContext);

	private:
		void Enter(AMWMistletoeSpawnSubsystem* InSubsystem, AFGCharacterPlayer* Player);

		TWeakObjectPtr<AMWMistletoeSpawnSubsystem> Subsystem;
		int32 PrevDepth = 0;
		TWeakObjectPtr<AFGCharacterPlayer> PrevPlayer;
		bool bActive = false;
	};

	/**
	 * Installs the native tree removal hooks (AFGChainsaw only) exactly once per process.
	 * Called from UMWGameInstanceModule at INITIALIZATION; compiled out in editor builds.
	 */
	static void RegisterTreeRemovalHooks();

	/**
	 * Single entry point for the FICSMAS season. Applies the season rule to the persisted ledger and then the spawning
	 * consequence in a fixed order: collected slots are reset first, then clumps are despawned (event ended) or levels are
	 * queued for a rescan (event started or slots reset). Call only with an event state that is known to be valid
	 * (see UMWConfigLibrary::TryGetFicsmasEventActive).
	 */
	void ObserveFicsmas(bool bActive, int32 SeasonId);

	/** Scans a single loaded ULevel for eligible deciduous trees and spawns unharvested mistletoes (if seasonal rules allow). */
	void ScanLevel(ULevel* Level, bool bBypassSeasonalCheck = false);

	/** Despawns all unharvested mistletoes belonging to a level without marking them as harvested. */
	void DespawnLevelMistletoes(ULevel* Level);

	/** Despawns all unharvested mistletoes across all loaded levels without marking them as harvested. */
	void DespawnAllActiveMistletoes();

private:
	friend struct FMWSpawnSubsystemTestAccess;

	/**
	 * Scan core: plans slots for the given host tree records, skips collected (ledger) and already active slots, resolves
	 * transforms (snap when a handle is present, else the planned fallback) and spawns clumps. Returns the number spawned.
	 */
	int32 SpawnForHostTrees(ULevel* Level, TConstArrayView<FMWHostTreeRecord> Trees);

	/** Persisted set of packed (TreeLocationHash, SlotIndex) pairs for harvested or destroyed mistletoes. */
	UPROPERTY(SaveGame)
	TSet<uint64> HarvestedSlotKeys;

	/** Last observed FICSMAS season state (persisted so a new FICSMAS can reset collected slots exactly once). */
	UPROPERTY(SaveGame)
	EMWFicsmasSeasonState FicsmasSeasonState = EMWFicsmasSeasonState::Unknown;

	/** Start year of the last observed active FICSMAS season (0 = unknown/legacy save). */
	UPROPERTY(SaveGame)
	int32 FicsmasSeasonId = 0;

	/**
	 * Session-only (NOT SaveGame) flag: whether spawning was enabled the last time this session observed the event.
	 * It cannot be derived from the persisted season state, which describes a previous session; ObserveFicsmas compares
	 * against it to detect true -> false (despawn) and false -> true (rescan) changes. Set in BeginPlay from
	 * UMWConfigLibrary::IsFicsmasEventActive.
	 */
	bool bSpawningEnabled = false;

	/** Single source of truth for active spawned clumps. */
	FMWActiveMistletoeRegistry ActiveRegistry;

	/** Count of eligible deciduous tree instances scanned per currently loaded level. */
	TMap<TWeakObjectPtr<ULevel>, int32> EligibleTreesByLevel;

	/** Cumulative count of mistletoe clumps spawned by SpawnMistletoeForTreeSlot during this session. */
	int32 TotalSpawnedMistletoeCount = 0;

	/** Queued levels waiting for next-tick scan (after AFGFoliageRemovalSubsystem::ApplyInitialRemovals). */
	TArray<TWeakObjectPtr<ULevel>> PendingLevelsToScan;
	bool bPendingScanScheduled = false;

	/** World delegate handles. */
	FDelegateHandle LevelAddedHandle;
	FDelegateHandle PreLevelRemovedHandle;
	FDelegateHandle FoliageBucketRemovedHandle;
	TWeakObjectPtr<AFGFoliageRemovalSubsystem> BoundRemovalSubsystem;
	FTimerHandle SeasonalCheckTimerHandle;

	/** Chainsaw attribution state while AFGChainsaw executes tree removal on authority. */
	int32 ChainsawContextDepth = 0;
	TWeakObjectPtr<AFGCharacterPlayer> ChainsawContextPlayer;

	void OnWorldLevelAdded(ULevel* InLevel, UWorld* InWorld);
	void OnWorldPreLevelRemoved(ULevel* InLevel, UWorld* InWorld);

	void QueueLevelForScan(ULevel* Level);
	void QueueAllLoadedLevelsForScan();
	void ProcessPendingLevelScans();

	void EnsureFoliageRemovalDelegateBound();
	void RefreshSeasonalState();

	void OnFoliageBucketRemoved(const FIntVector& Cell, const UFoliageType* FoliageType, int32 BucketId);

	AMWMistletoeFoliage* SpawnMistletoeForTreeSlot(
		ULevel* SourceLevel,
		uint32 TreeLocationHash,
		int32 SlotIndex,
		const FTransform& SpawnTransform);

	/** View over the SaveGame fields (see FMWHarvestLedger); the fields stay on this actor for save compatibility. */
	FMWHarvestLedger Ledger();

	/** Resolves the current season id from the event subsystem date (UTC now when unavailable). */
	int32 ResolveCurrentFicsmasSeasonId() const;
};
