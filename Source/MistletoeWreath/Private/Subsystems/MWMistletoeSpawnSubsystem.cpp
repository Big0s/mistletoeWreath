#include "Subsystems/MWMistletoeSpawnSubsystem.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Config/MWConfigLibrary.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Equipment/FGChainsaw.h"
#include "FGCharacterPlayer.h"
#include "FGEventSubsystem.h"
#include "FGFoliageRemovalSubsystem.h"
#include "FGInventoryComponent.h"
#include "FGWorldSettings.h"
#include "Foliage/MWMistletoeFoliage.h"
#include "Foliage/MWSprigAward.h"
#include "FoliageType_InstancedStaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "InstancedFoliage.h"
#include "InstancedFoliageActor.h"
#include "Patching/NativeHookManager.h"
#include "Subsystem/SubsystemActorManager.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogMistletoeWreathSpawn);

namespace
{
	constexpr float SeasonalPollIntervalSeconds = 2.0f;

	AFGFoliageRemovalSubsystem* ResolveFoliageRemovalSubsystem(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}

		if (AFGFoliageRemovalSubsystem* Subsystem = AFGFoliageRemovalSubsystem::Get(World))
		{
			return Subsystem;
		}

		if (const AFGWorldSettings* FGWorldSettings = Cast<AFGWorldSettings>(World->GetWorldSettings()))
		{
			return FGWorldSettings->GetFoliageRemovalSubsystem();
		}

		return nullptr;
	}

	AFGCharacterPlayer* ResolveChainsawPlayer(AFGChainsaw* Chainsaw)
	{
		if (!Chainsaw)
		{
			return nullptr;
		}

		if (AFGCharacterPlayer* InstigatorChar = Chainsaw->GetInstigatorCharacter())
		{
			return InstigatorChar;
		}

		if (AFGCharacterPlayer* OwnerPlayer = Cast<AFGCharacterPlayer>(Chainsaw->GetOwner()))
		{
			return OwnerPlayer;
		}

		return Cast<AFGCharacterPlayer>(Chainsaw->GetInstigator());
	}

	AFGCharacterPlayer* ResolvePlayerFromController(APlayerController* Controller)
	{
		return Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
	}
}

AMWMistletoeSpawnSubsystem::AMWMistletoeSpawnSubsystem()
{
	PrimaryActorTick.bCanEverTick = false;
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer;
}

AMWMistletoeSpawnSubsystem* AMWMistletoeSpawnSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext || !GEngine)
	{
		return nullptr;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	if (USubsystemActorManager* SubsystemManager = World->GetSubsystem<USubsystemActorManager>())
	{
		AMWMistletoeSpawnSubsystem* RegisteredSubsystem = SubsystemManager->GetSubsystemActor<AMWMistletoeSpawnSubsystem>();
		if (IsValid(RegisteredSubsystem))
		{
			return RegisteredSubsystem;
		}
	}

	return nullptr;
}

FMWHarvestLedger AMWMistletoeSpawnSubsystem::Ledger()
{
	return FMWHarvestLedger(HarvestedSlotKeys, FicsmasSeasonState, FicsmasSeasonId);
}

int32 AMWMistletoeSpawnSubsystem::ResolveCurrentFicsmasSeasonId() const
{
	FDateTime Now = FDateTime::UtcNow();
	if (const AFGEventSubsystem* EventSubsystem = AFGEventSubsystem::Get(GetWorld()))
	{
		const FDateTime EventDate = EventSubsystem->GetCurrentEventDateTime();
		if (EventDate.GetTicks() != 0)
		{
			Now = EventDate;
		}
	}
	return FMWHarvestLedger::ComputeSeasonId(Now);
}

void AMWMistletoeSpawnSubsystem::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !World->IsGameWorld() || World->GetNetMode() == NM_Client)
	{
		return;
	}

	LevelAddedHandle = FWorldDelegates::LevelAddedToWorld.AddUObject(
		this,
		&AMWMistletoeSpawnSubsystem::OnWorldLevelAdded);
	PreLevelRemovedHandle = FWorldDelegates::PreLevelRemovedFromWorld.AddUObject(
		this,
		&AMWMistletoeSpawnSubsystem::OnWorldPreLevelRemoved);

	EnsureFoliageRemovalDelegateBound();

	bSpawningEnabled = UMWConfigLibrary::IsFicsmasEventActive(World);

	// Reset collected slots for a new FICSMAS before any level is scanned (only when the event state is known).
	bool bFicsmasActiveKnown = false;
	if (UMWConfigLibrary::TryGetFicsmasEventActive(World, bFicsmasActiveKnown))
	{
		ObserveFicsmas(bFicsmasActiveKnown, ResolveCurrentFicsmasSeasonId());
	}

	UE_LOG(
		LogMistletoeWreathSpawn,
		Display,
		TEXT("BeginPlay: CanSpawnMistletoe=%s, LoadedLevels=%d, HarvestedSlots=%d"),
		bSpawningEnabled ? TEXT("true") : TEXT("false"),
		World->GetLevels().Num(),
		HarvestedSlotKeys.Num());

	World->GetTimerManager().SetTimer(
		SeasonalCheckTimerHandle,
		FTimerDelegate::CreateUObject(this, &AMWMistletoeSpawnSubsystem::RefreshSeasonalState),
		SeasonalPollIntervalSeconds,
		true,
		SeasonalPollIntervalSeconds);

	if (bSpawningEnabled)
	{
		QueueAllLoadedLevelsForScan();
	}
}

void AMWMistletoeSpawnSubsystem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (LevelAddedHandle.IsValid())
	{
		FWorldDelegates::LevelAddedToWorld.Remove(LevelAddedHandle);
		LevelAddedHandle.Reset();
	}

	if (PreLevelRemovedHandle.IsValid())
	{
		FWorldDelegates::PreLevelRemovedFromWorld.Remove(PreLevelRemovedHandle);
		PreLevelRemovedHandle.Reset();
	}

	if (FoliageBucketRemovedHandle.IsValid())
	{
		if (AFGFoliageRemovalSubsystem* RemovalSubsystem = BoundRemovalSubsystem.Get())
		{
			RemovalSubsystem->OnNewFoliageBucketRemoved.Remove(FoliageBucketRemovedHandle);
		}
		FoliageBucketRemovedHandle.Reset();
	}
	BoundRemovalSubsystem.Reset();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SeasonalCheckTimerHandle);
	}
	SeasonalCheckTimerHandle.Invalidate();

	PendingLevelsToScan.Empty();
	bPendingScanScheduled = false;

	// Clear active tracking without destroying actors during world teardown unless explicitly requested.
	ActiveRegistry.Reset();
	EligibleTreesByLevel.Empty();

	Super::EndPlay(EndPlayReason);
}

bool AMWMistletoeSpawnSubsystem::ShouldSave_Implementation() const
{
	return true;
}

FMWSpawnStats AMWMistletoeSpawnSubsystem::GetStats() const
{
	FMWSpawnStats Stats;
	Stats.ActiveMistletoes = ActiveRegistry.GetActiveCount();
	Stats.ActiveTrees = ActiveRegistry.GetActiveTreeCount();
	for (const TPair<TWeakObjectPtr<ULevel>, int32>& Pair : EligibleTreesByLevel)
	{
		if (Pair.Key.IsValid())
		{
			Stats.EligibleTrees += Pair.Value;
		}
	}
	Stats.TotalSpawned = TotalSpawnedMistletoeCount;
	Stats.CollectedSlots = HarvestedSlotKeys.Num();
	return Stats;
}

void AMWMistletoeSpawnSubsystem::RegisterActiveMistletoe(
	AMWMistletoeFoliage* Mistletoe,
	ULevel* SourceLevel,
	uint32 TreeLocationHash,
	int32 SlotIndex)
{
	if (!Mistletoe)
	{
		return;
	}

	Mistletoe->BindToSlot(this, TreeLocationHash, SlotIndex);

	ActiveRegistry.Add(Mistletoe, SourceLevel, TreeLocationHash, SlotIndex);
}

void AMWMistletoeSpawnSubsystem::NotifyMistletoeSlotHarvested(
	uint32 TreeLocationHash,
	int32 SlotIndex,
	AMWMistletoeFoliage* SourceActor)
{
	if (!HasAuthority())
	{
		return;
	}

	Ledger().MarkCollected(TreeLocationHash, SlotIndex);
	ActiveRegistry.RemoveSlot(TreeLocationHash, SlotIndex, SourceActor);
}

FMWSprigAwardResult AMWMistletoeSpawnSubsystem::HandleHostTreeRemoved(
	uint32 TreeLocationHash,
	EMWMistletoeTreeRemovalCause Cause,
	AFGCharacterPlayer* ChainsawPlayer)
{
	FMWSprigAwardResult AwardResult;
	if (!HasAuthority())
	{
		return AwardResult;
	}

	const TArray<FMWActiveMistletoeRecord> ActiveEntries = ActiveRegistry.RemoveTree(TreeLocationHash);
	if (ActiveEntries.IsEmpty())
	{
		return AwardResult;
	}

	int32 TotalSprigsToAward = 0;
	FVector FallbackDropLocation = ChainsawPlayer ? ChainsawPlayer->GetActorLocation() : FVector::ZeroVector;
	bool bHasFallbackLocation = ChainsawPlayer != nullptr;

	for (const FMWActiveMistletoeRecord& Entry : ActiveEntries)
	{
		Ledger().MarkCollected(Entry.TreeLocationHash, Entry.SlotIndex);

		AMWMistletoeFoliage* Mistletoe = Entry.Actor.Get();
		if (!IsValid(Mistletoe))
		{
			continue;
		}

		if (!bHasFallbackLocation)
		{
			FallbackDropLocation = Mistletoe->GetActorLocation();
			bHasFallbackLocation = true;
		}

		TotalSprigsToAward += Mistletoe->ConsumeForTreeRemoval(Cause == EMWMistletoeTreeRemovalCause::Chainsaw);
	}

	if (Cause == EMWMistletoeTreeRemovalCause::Chainsaw && TotalSprigsToAward > 0)
	{
		AwardResult = MWSprigAward::AwardToPlayer(GetWorld(), ChainsawPlayer, TotalSprigsToAward, FallbackDropLocation, nullptr, true);
	}

	return AwardResult;
}

void AMWMistletoeSpawnSubsystem::ObserveFicsmas(bool bActive, int32 SeasonId)
{
	FMWHarvestLedger LedgerView = Ledger();
	const int32 CollectedBefore = LedgerView.Num();
	const bool bReset = LedgerView.ObserveSeason(bActive, SeasonId);

	if (bReset)
	{
		UE_LOG(
			LogMistletoeWreathSpawn,
			Display,
			TEXT("New FICSMAS started: resetting %d collected mistletoe slots"),
			CollectedBefore);
	}

	const bool bWasEnabled = bSpawningEnabled;
	bSpawningEnabled = bActive;

	if (!HasAuthority())
	{
		return;
	}

	if (!bActive)
	{
		if (bWasEnabled)
		{
			PendingLevelsToScan.Empty();
			DespawnAllActiveMistletoes();
		}
		return;
	}

	// Slots were reset or spawning just became allowed: rescan (ScanLevel skips already active slots, so this is idempotent).
	if (bReset || !bWasEnabled)
	{
		QueueAllLoadedLevelsForScan();
	}
}

namespace
{
	/** Result of the production tree enumeration adapter (IFA/HISM + felled-tree filter) for a single level. */
	struct FMWLevelTreeEnumeration
	{
		TArray<FMWHostTreeRecord> Trees;
		int32 IFACount = 0;
		int32 HISMCount = 0;
		int32 EligibleHISMCount = 0;
		int32 EligibleTreeInstances = 0;
		TArray<FString> RejectedTreeMeshSamples;
		TArray<FString> RejectedOtherMeshSamples;
	};

	/** Production adapter: walks the level's AInstancedFoliageActor/HISM data and drops trees felled in the save. */
	FMWLevelTreeEnumeration EnumerateLevelHostTrees(ULevel* Level, AFGFoliageRemovalSubsystem* RemovalSubsystem)
	{
		FMWLevelTreeEnumeration Result;

		for (AActor* Actor : Level->Actors)
		{
			AInstancedFoliageActor* IFA = Cast<AInstancedFoliageActor>(Actor);
			if (!IsValid(IFA))
			{
				continue;
			}

			++Result.IFACount;

			const FIntVector CellCoord = RemovalSubsystem
				? RemovalSubsystem->GetFoliageCellForIFA(IFA)
				: FIntVector::ZeroValue;

			for (const auto& FoliagePair : IFA->GetFoliageInfos())
			{
				const UFoliageType* FoliageType = FoliagePair.Key;
				UHierarchicalInstancedStaticMeshComponent* HISM = FoliagePair.Value->GetComponent();
				if (!HISM)
				{
					continue;
				}

				++Result.HISMCount;

				UStaticMesh* TreeMesh = HISM->GetStaticMesh();
				if (!TreeMesh)
				{
					if (const UFoliageType_InstancedStaticMesh* MeshFoliageType = Cast<UFoliageType_InstancedStaticMesh>(FoliageType))
					{
						TreeMesh = MeshFoliageType->GetStaticMesh();
					}
				}

				if (!FMWMistletoeTreePlacement::IsEligibleHostTreeMesh(TreeMesh))
				{
					if (Result.EligibleHISMCount == 0)
					{
						const FString MeshPath = TreeMesh ? TreeMesh->GetPathName() : TEXT("<null>");
						if (MeshPath.Contains(TEXT("Tree"), ESearchCase::IgnoreCase))
						{
							if (Result.RejectedTreeMeshSamples.Num() < 5)
							{
								Result.RejectedTreeMeshSamples.AddUnique(MeshPath);
							}
						}
						else if (Result.RejectedOtherMeshSamples.Num() < 5)
						{
							Result.RejectedOtherMeshSamples.AddUnique(MeshPath);
						}
					}
					continue;
				}

				const FBox MeshLocalBounds = TreeMesh->GetBoundingBox();
				if (!MeshLocalBounds.IsValid)
				{
					continue;
				}

				++Result.EligibleHISMCount;

				// Pre-hash already removed instance locations for this cell & type to guarantee old saves
				// never spawn mistletoe on felled trees even if removal application is still pending.
				TSet<uint32> RemovedTreeHashes;
				if (const AFGFoliageRemovalSubsystem* ConstRemovalSubsystem = RemovalSubsystem)
				{
					if (FoliageType)
					{
						if (const FFoliageRemovalSaveDataForFoliageType* SaveData =
							ConstRemovalSubsystem->GetSaveDataForCellForFoliageType(CellCoord, FoliageType))
						{
							const TArray<FVector>& RemovedLocations = SaveData->Locations();
							RemovedTreeHashes.Reserve(RemovedLocations.Num());
							for (const FVector& RemovedLocation : RemovedLocations)
							{
								RemovedTreeHashes.Add(FMWMistletoeTreePlacement::ComputeTreeLocationHash(RemovedLocation));
							}
						}
					}
				}

				const int32 InstanceCount = HISM->GetInstanceCount();
				Result.EligibleTreeInstances += InstanceCount;
				Result.Trees.Reserve(Result.Trees.Num() + InstanceCount);

				for (int32 InstanceIndex = 0; InstanceIndex < InstanceCount; ++InstanceIndex)
				{
					FTransform TreeWorldTransform;
					if (!HISM->GetInstanceTransform(InstanceIndex, TreeWorldTransform, true))
					{
						continue;
					}

					const uint32 TreeHash = FMWMistletoeTreePlacement::ComputeTreeLocationHash(TreeWorldTransform.GetLocation());
					if (RemovedTreeHashes.Contains(TreeHash))
					{
						continue;
					}

					FMWHostTreeRecord& Record = Result.Trees.AddDefaulted_GetRef();
					Record.TreeHash = TreeHash;
					Record.TreeWorldTransform = TreeWorldTransform;
					Record.MeshLocalBounds = MeshLocalBounds;
					Record.SnapComponent = HISM;
					Record.InstanceIndex = InstanceIndex;
				}
			}
		}

		return Result;
	}
}

int32 AMWMistletoeSpawnSubsystem::SpawnForHostTrees(ULevel* Level, TConstArrayView<FMWHostTreeRecord> Trees)
{
	FMWHarvestLedger LedgerView = Ledger();
	int32 SpawnedCount = 0;
	TArray<FMWMistletoeSlotPlan> PlannedSlots;

	for (const FMWHostTreeRecord& Tree : Trees)
	{
		FMWMistletoeTreePlacement::BuildTreeMistletoePlan(
			Tree.TreeHash,
			Tree.TreeWorldTransform,
			Tree.MeshLocalBounds,
			PlannedSlots);

		if (PlannedSlots.IsEmpty())
		{
			continue;
		}

		const FBox TreeWorldBounds = Tree.MeshLocalBounds.TransformBy(Tree.TreeWorldTransform);

		for (const FMWMistletoeSlotPlan& Slot : PlannedSlots)
		{
			if (LedgerView.IsCollected(Tree.TreeHash, Slot.SlotIndex))
			{
				continue;
			}

			if (ActiveRegistry.IsActive(Tree.TreeHash, Slot.SlotIndex))
			{
				continue;
			}

			// Without a snap handle (null component) the planned canopy transform is used as-is.
			const FTransform FinalTransform = FMWMistletoeTreePlacement::ResolveSpawnTransformInWorld(
				Tree.SnapComponent,
				Tree.InstanceIndex,
				Tree.TreeWorldTransform,
				TreeWorldBounds,
				Slot.WorldTransform,
				Tree.TreeHash,
				Slot.SlotIndex);

			if (SpawnMistletoeForTreeSlot(Level, Tree.TreeHash, Slot.SlotIndex, FinalTransform) != nullptr)
			{
				++SpawnedCount;
			}
		}
	}

	return SpawnedCount;
}

void AMWMistletoeSpawnSubsystem::ScanLevel(ULevel* Level, bool bBypassSeasonalCheck)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !Level || !Level->GetWorld() || !World->GetLevels().Contains(Level))
	{
		return;
	}

	if (!bBypassSeasonalCheck && !UMWConfigLibrary::IsFicsmasEventActive(World))
	{
		return;
	}

	EnsureFoliageRemovalDelegateBound();
	AFGFoliageRemovalSubsystem* RemovalSubsystem = ResolveFoliageRemovalSubsystem(World);

	const FMWLevelTreeEnumeration Enumeration = EnumerateLevelHostTrees(Level, RemovalSubsystem);
	const int32 SpawnedCount = SpawnForHostTrees(Level, Enumeration.Trees);

	EligibleTreesByLevel.Add(Level, Enumeration.EligibleTreeInstances);

	if (Enumeration.IFACount > 0)
	{
		FString RejectedSamplesSuffix;
		if (Enumeration.HISMCount > 0 && Enumeration.EligibleHISMCount == 0)
		{
			TArray<FString> Samples = Enumeration.RejectedTreeMeshSamples;
			for (const FString& OtherSample : Enumeration.RejectedOtherMeshSamples)
			{
				if (Samples.Num() >= 5)
				{
					break;
				}
				Samples.AddUnique(OtherSample);
			}

			RejectedSamplesSuffix = FString::Printf(
				TEXT(", RejectedSamples=[%s]"),
				*FString::Join(Samples, TEXT(", ")));
		}

		UE_LOG(
			LogMistletoeWreathSpawn,
			Display,
			TEXT("ScanLevel(%s): IFAs=%d, HISMs=%d, EligibleHISMs=%d, EligibleInstances=%d, EligibleTreesTotal=%d, Spawned=%d, ActiveTotal=%d%s"),
			*GetNameSafe(Level),
			Enumeration.IFACount,
			Enumeration.HISMCount,
			Enumeration.EligibleHISMCount,
			Enumeration.EligibleTreeInstances,
			GetStats().EligibleTrees,
			SpawnedCount,
			ActiveRegistry.GetActiveCount(),
			*RejectedSamplesSuffix);
	}
}

void AMWMistletoeSpawnSubsystem::DespawnLevelMistletoes(ULevel* Level)
{
	if (!Level)
	{
		return;
	}

	EligibleTreesByLevel.Remove(Level);

	for (const FMWActiveMistletoeRecord& Record : ActiveRegistry.RemoveLevel(Level))
	{
		if (AMWMistletoeFoliage* MistletoeToDespawn = Record.Actor.Get())
		{
			MistletoeToDespawn->Despawn();
		}
	}
}

void AMWMistletoeSpawnSubsystem::DespawnAllActiveMistletoes()
{
	const TArray<FMWActiveMistletoeRecord> Removed = ActiveRegistry.RemoveAll();
	EligibleTreesByLevel.Empty();

	for (const FMWActiveMistletoeRecord& Record : Removed)
	{
		if (AMWMistletoeFoliage* Mistletoe = Record.Actor.Get())
		{
			Mistletoe->Despawn();
		}
	}
}

void AMWMistletoeSpawnSubsystem::OnWorldLevelAdded(ULevel* InLevel, UWorld* InWorld)
{
	if (!HasAuthority() || InWorld != GetWorld() || !InLevel)
	{
		return;
	}

	if (!UMWConfigLibrary::IsFicsmasEventActive(InWorld))
	{
		return;
	}

	QueueLevelForScan(InLevel);
}

void AMWMistletoeSpawnSubsystem::OnWorldPreLevelRemoved(ULevel* InLevel, UWorld* InWorld)
{
	if (!HasAuthority() || InWorld != GetWorld())
	{
		return;
	}

	if (!InLevel)
	{
		PendingLevelsToScan.Empty();
		DespawnAllActiveMistletoes();
		return;
	}

	PendingLevelsToScan.RemoveSwap(InLevel);
	DespawnLevelMistletoes(InLevel);
}

void AMWMistletoeSpawnSubsystem::QueueLevelForScan(ULevel* Level)
{
	UWorld* World = GetWorld();
	if (!World || !Level)
	{
		return;
	}

	PendingLevelsToScan.AddUnique(Level);

	if (!bPendingScanScheduled)
	{
		bPendingScanScheduled = true;
		World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				ProcessPendingLevelScans();
			}));
	}
}

void AMWMistletoeSpawnSubsystem::QueueAllLoadedLevelsForScan()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (ULevel* Level : World->GetLevels())
	{
		if (Level && Level->bIsVisible)
		{
			QueueLevelForScan(Level);
		}
	}
}

void AMWMistletoeSpawnSubsystem::ProcessPendingLevelScans()
{
	bPendingScanScheduled = false;

	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !UMWConfigLibrary::IsFicsmasEventActive(World))
	{
		PendingLevelsToScan.Empty();
		return;
	}

	TArray<TWeakObjectPtr<ULevel>> LevelsToProcess = MoveTemp(PendingLevelsToScan);
	PendingLevelsToScan.Empty();

	for (const TWeakObjectPtr<ULevel>& WeakLevel : LevelsToProcess)
	{
		if (ULevel* Level = WeakLevel.Get())
		{
			ScanLevel(Level);
		}
	}
}

void AMWMistletoeSpawnSubsystem::EnsureFoliageRemovalDelegateBound()
{
	if (FoliageBucketRemovedHandle.IsValid() && BoundRemovalSubsystem.IsValid())
	{
		return;
	}

	AFGFoliageRemovalSubsystem* RemovalSubsystem = ResolveFoliageRemovalSubsystem(GetWorld());
	if (!RemovalSubsystem)
	{
		return;
	}

	BoundRemovalSubsystem = RemovalSubsystem;
	FoliageBucketRemovedHandle = RemovalSubsystem->OnNewFoliageBucketRemoved.AddUObject(
		this,
		&AMWMistletoeSpawnSubsystem::OnFoliageBucketRemoved);
}

void AMWMistletoeSpawnSubsystem::RefreshSeasonalState()
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World)
	{
		return;
	}

	EnsureFoliageRemovalDelegateBound();

	bool bFicsmasActiveKnown = false;
	if (UMWConfigLibrary::TryGetFicsmasEventActive(World, bFicsmasActiveKnown))
	{
		ObserveFicsmas(bFicsmasActiveKnown, ResolveCurrentFicsmasSeasonId());
	}
}

void AMWMistletoeSpawnSubsystem::OnFoliageBucketRemoved(
	const FIntVector& Cell,
	const UFoliageType* FoliageType,
	int32 BucketId)
{
	if (!HasAuthority())
	{
		return;
	}

	const AFGFoliageRemovalSubsystem* RemovalSubsystem = BoundRemovalSubsystem.Get();
	if (!RemovalSubsystem || RemovalSubsystem->GetWorld() != GetWorld() || !FoliageType)
	{
		return;
	}

	const FFoliageRemovalSaveDataForFoliageType* SaveData =
		RemovalSubsystem->GetSaveDataForCellForFoliageType(Cell, FoliageType);
	if (!SaveData || BucketId < 0 || BucketId >= SaveData->NumBuckets())
	{
		return;
	}

	TArray<uint32, TInlineAllocator<8>> Hashes;
	for (const FVector& Location : SaveData->GetBucket(BucketId))
	{
		const uint32 TreeHash = FMWMistletoeTreePlacement::ComputeTreeLocationHash(Location);
		if (ActiveRegistry.HasTree(TreeHash))
		{
			Hashes.AddUnique(TreeHash);
		}
	}

	HandleHostTreesRemoved(Hashes);
}

EMWMistletoeTreeRemovalCause AMWMistletoeSpawnSubsystem::HandleHostTreesRemoved(TArrayView<const uint32> TreeHashes, APlayerController* InstigatorController)
{
	const bool bChainsaw = IsInChainsawContext();
	const EMWMistletoeTreeRemovalCause Cause = bChainsaw
		? EMWMistletoeTreeRemovalCause::Chainsaw
		: EMWMistletoeTreeRemovalCause::Destroyed;
	if (!HasAuthority() || TreeHashes.IsEmpty())
	{
		return Cause;
	}

	AFGCharacterPlayer* ChainsawPlayer = nullptr;
	if (bChainsaw)
	{
		ChainsawPlayer = ChainsawContextPlayer.Get();
		if (!ChainsawPlayer)
		{
			ChainsawPlayer = ResolvePlayerFromController(InstigatorController);
		}
	}

	for (const uint32 TreeHash : TreeHashes)
	{
		HandleHostTreeRemoved(TreeHash, Cause, ChainsawPlayer);
	}
	return Cause;
}

AMWMistletoeSpawnSubsystem::FScopedChainsawContext::FScopedChainsawContext(AFGChainsaw* Chainsaw)
{
	if (!Chainsaw || !Chainsaw->HasAuthority())
	{
		return;
	}

	if (AMWMistletoeSpawnSubsystem* Target = AMWMistletoeSpawnSubsystem::Get(Chainsaw->GetWorld()))
	{
		Enter(Target, ResolveChainsawPlayer(Chainsaw));
	}
}

AMWMistletoeSpawnSubsystem::FScopedChainsawContext::FScopedChainsawContext(
	AMWMistletoeSpawnSubsystem* InSubsystem,
	AFGCharacterPlayer* Player)
{
	Enter(InSubsystem, Player);
}

void AMWMistletoeSpawnSubsystem::FScopedChainsawContext::Enter(
	AMWMistletoeSpawnSubsystem* InSubsystem,
	AFGCharacterPlayer* Player)
{
	if (!IsValid(InSubsystem))
	{
		return;
	}

	Subsystem = InSubsystem;
	PrevDepth = InSubsystem->ChainsawContextDepth;
	PrevPlayer = InSubsystem->ChainsawContextPlayer;
	bActive = true;

	++InSubsystem->ChainsawContextDepth;
	if (Player)
	{
		InSubsystem->ChainsawContextPlayer = Player;
	}
}

AMWMistletoeSpawnSubsystem::FScopedChainsawContext::~FScopedChainsawContext()
{
	if (!bActive)
	{
		return;
	}

	if (AMWMistletoeSpawnSubsystem* Target = Subsystem.Get())
	{
		Target->ChainsawContextDepth = PrevDepth;
		Target->ChainsawContextPlayer = PrevPlayer;
	}
}

void AMWMistletoeSpawnSubsystem::RegisterTreeRemovalHooks()
{
#if !WITH_EDITOR
	static bool bHooksRegistered = false;
	if (bHooksRegistered)
	{
		return;
	}
	bHooksRegistered = true;

	// Chainsaw attribution: AFGChainsaw opens a scoped chainsaw context around its tree removal entry points, so
	// removals observed meanwhile (via OnNewFoliageBucketRemoved or the removal-subsystem hook below) are attributed
	// to the chainsaw. Whether the bucket delegate fires synchronously inside the removal call is NOT confirmed, which
	// is why the StableId removal hook below routes the removed hash through the seam directly. Removals outside any
	// context (Nobelisk, vehicles) are treated as Destroyed. HandleHostTreeRemoved is idempotent, so being notified by
	// both paths is safe.
	// Tick: context is opened only while the chainsaw is actually sawing (tree felling may complete from Tick).
	SUBSCRIBE_UOBJECT_METHOD(
		AFGChainsaw,
		Tick,
		[](auto& Scope, AFGChainsaw* Chainsaw, float DeltaTime)
		{
			if (Chainsaw && Chainsaw->IsSawing())
			{
				FScopedChainsawContext Context(Chainsaw);
				Scope(Chainsaw, DeltaTime);
				return;
			}
			Scope(Chainsaw, DeltaTime);
		});

	SUBSCRIBE_UOBJECT_METHOD(
		AFGChainsaw,
		Server_RemoveFoliageInstance_Implementation,
		[](auto& Scope, AFGChainsaw* Chainsaw, const FFoliageInstanceStableId& StableId, const FVector& EffectLocation, const FTransform& InstanceTransform)
		{
			FScopedChainsawContext Context(Chainsaw);
			Scope(Chainsaw, StableId, EffectLocation, InstanceTransform);
		});

	SUBSCRIBE_METHOD(
		AFGChainsaw::RemoveFoliageInstance,
		[](auto& Scope, AFGChainsaw* Chainsaw, const FFoliageInstanceStableId& StableId, const FVector& EffectLocation, const FTransform& InstanceTransform)
		{
			FScopedChainsawContext Context(Chainsaw);
			Scope(Chainsaw, StableId, EffectLocation, InstanceTransform);
		});

	SUBSCRIBE_METHOD(
		AFGChainsaw::RemoveCollateralFoliage,
		[](auto& Scope, AFGChainsaw* Chainsaw, AFGFoliageRemovalSubsystem* RemovalSubsystem, const FVector& Location)
		{
			FScopedChainsawContext Context(Chainsaw);
			Scope(Chainsaw, RemovalSubsystem, Location);
		});

	using RemoveByStableIdSig = bool (AFGFoliageRemovalSubsystem::*)(APlayerController*, FFoliageInstanceStableId);
	SUBSCRIBE_METHOD_EXPLICIT(
		RemoveByStableIdSig,
		AFGFoliageRemovalSubsystem::RemoveFoliageInstance,
		[](auto& Scope, AFGFoliageRemovalSubsystem* RemovalSubsystem, APlayerController* InstigatorController, FFoliageInstanceStableId StableId)
		{
			const uint32 InstanceHash = StableId.InstanceHash;
			const bool bRemoved = Scope(RemovalSubsystem, InstigatorController, StableId);
			if (bRemoved && InstanceHash != 0 && RemovalSubsystem)
			{
				if (AMWMistletoeSpawnSubsystem* Target = AMWMistletoeSpawnSubsystem::Get(RemovalSubsystem->GetWorld()))
				{
					const uint32 Hashes[] = { InstanceHash };
					Target->HandleHostTreesRemoved(Hashes, InstigatorController);
				}
			}
			return bRemoved;
		});
#endif // !WITH_EDITOR
}

AMWMistletoeFoliage* AMWMistletoeSpawnSubsystem::SpawnMistletoeForTreeSlot(
	ULevel* SourceLevel,
	uint32 TreeLocationHash,
	int32 SlotIndex,
	const FTransform& SpawnTransform)
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AMWMistletoeFoliage* Spawned = World->SpawnActor<AMWMistletoeFoliage>(
		AMWMistletoeFoliage::StaticClass(),
		SpawnTransform.GetLocation(),
		SpawnTransform.GetRotation().Rotator(),
		SpawnParams);

	if (Spawned)
	{
		++TotalSpawnedMistletoeCount;
		RegisterActiveMistletoe(Spawned, SourceLevel, TreeLocationHash, SlotIndex);
	}

	return Spawned;
}
