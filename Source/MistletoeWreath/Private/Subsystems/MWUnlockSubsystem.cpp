#include "Subsystems/MWUnlockSubsystem.h"

#include "Config/MWConfigLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGPlayerController.h"
#include "FGSchematicManager.h"
#include "MWContentClasses.h"
#include "Network/MWRemoteCallObject.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogMistletoeWreathUnlock);

namespace
{
	constexpr float PollIntervalSeconds = 2.0f;
	constexpr float InitialPollDelaySeconds = 1.0f;
}

FMWUnlockEvaluationResult UMWUnlockSubsystem::EvaluateUnlocks(const FMWUnlockEvaluationInput& Input)
{
	FMWUnlockEvaluationResult Result;
	if (Input.bFicsmasActive)
	{
		Result.bUnlockWreath = !Input.bWreathAlreadyUnlocked && Input.bAnyPlayerHasSprig;
		const bool bWreathUnlockedOrHasSprig =
			Input.bWreathAlreadyUnlocked || Result.bUnlockWreath || Input.bAnyPlayerHasSprig;
		Result.bUnlockBouquet =
			!Input.bBouquetAlreadyUnlocked && bWreathUnlockedOrHasSprig && Input.bAnyPlayerHasFicsmasBow;
	}

	const bool bWreathUnlockedAfter = Input.bWreathAlreadyUnlocked || Result.bUnlockWreath;
	const bool bBouquetUnlockedAfter = Input.bBouquetAlreadyUnlocked || Result.bUnlockBouquet;
	Result.bAllUnlockedAfter = bWreathUnlockedAfter && bBouquetUnlockedAfter;
	return Result;
}

TArray<FMWUnlockNotificationEntry> UMWUnlockSubsystem::BuildUnlockToastNotifications(
	bool bWreathFreshlyUnlocked,
	bool bBouquetFreshlyUnlocked)
{
	TArray<FMWUnlockNotificationEntry> Entries;
	if (bWreathFreshlyUnlocked)
	{
		FMWUnlockNotificationEntry Entry;
		Entry.Title = NSLOCTEXT("MistletoeWreath", "Unlock_MistletoeWreath_Title", "New Recipe Unlocked: Mistletoe Wreath");
		Entry.Description = NSLOCTEXT("MistletoeWreath", "Unlock_Recipe_Desc", "Available in the Assembler and Build Menu.");
		Entry.IconAssetPath = TEXT("/MistletoeWreath/UI/Icons/Icon_MistletoeWreath_256.Icon_MistletoeWreath_256");
		Entries.Add(MoveTemp(Entry));
	}
	if (bBouquetFreshlyUnlocked)
	{
		FMWUnlockNotificationEntry Entry;
		Entry.Title = NSLOCTEXT("MistletoeWreath", "Unlock_MistletoeBouquet_Title", "New Recipe Unlocked: Mistletoe Bouquet");
		Entry.Description = NSLOCTEXT("MistletoeWreath", "Unlock_Recipe_Desc", "Available in the Assembler and Build Menu.");
		Entry.IconAssetPath = TEXT("/MistletoeWreath/UI/Icons/Icon_MistletoeBouquet_256.Icon_MistletoeBouquet_256");
		Entries.Add(MoveTemp(Entry));
	}
	return Entries;
}

TSubclassOf<UFGItemDescriptor> UMWUnlockSubsystem::GetFicsmasBowDescriptorClass()
{
	return MWContentClasses::GetFicsmasBowDescriptor();
}

bool UMWUnlockSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World
		&& World->IsGameWorld()
		&& World->GetNetMode() != NM_Client
		&& Super::ShouldCreateSubsystem(Outer);
}

void UMWUnlockSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	InWorld.GetTimerManager().SetTimer(
		PollTimerHandle,
		FTimerDelegate::CreateUObject(this, &UMWUnlockSubsystem::PollAndBindPlayers),
		PollIntervalSeconds,
		true,
		InitialPollDelaySeconds);
}

void UMWUnlockSubsystem::Deinitialize()
{
	StopMonitoring();
	Super::Deinitialize();
}

void UMWUnlockSubsystem::OnPlayerItemAdded(
	TSubclassOf<UFGItemDescriptor> ItemClass,
	int32 NumAdded,
	UFGInventoryComponent* SourceInventory)
{
	if (NumAdded <= 0 || !ItemClass)
	{
		return;
	}

	const TSubclassOf<UFGItemDescriptor> SprigClass = MWContentClasses::GetSprigDescriptor();
	const bool bIsSprig = SprigClass && ItemClass->IsChildOf(SprigClass);
	const TSubclassOf<UFGItemDescriptor> BowClass = GetFicsmasBowDescriptorClass();
	const bool bIsFicsmasBow = BowClass && ItemClass->IsChildOf(BowClass);

	if (!bIsSprig && !bIsFicsmasBow)
	{
		return;
	}

	AFGCharacterPlayer* Instigator = SourceInventory ? Cast<AFGCharacterPlayer>(SourceInventory->GetOwner()) : nullptr;
	ScheduleUnlockCheck(Instigator);
}

void UMWUnlockSubsystem::PollAndBindPlayers()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		StopMonitoring();
		return;
	}

	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
	if (!SchematicManager)
	{
		return;
	}

	const bool bWreathUnlocked = SchematicManager->IsSchematicPurchased(MWContentClasses::GetWreathSchematic());
	const bool bBouquetUnlocked = SchematicManager->IsSchematicPurchased(MWContentClasses::GetBouquetSchematic());
	if (bWreathUnlocked && bBouquetUnlocked)
	{
		StopMonitoring();
		return;
	}

	if (!UMWConfigLibrary::IsFicsmasEventActive(World))
	{
		return;
	}

	// Prune stale inventory weak pointers (e.g. disconnected players).
	for (auto It = BoundInventories.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	for (TActorIterator<AFGCharacterPlayer> PlayerIt(World); PlayerIt; ++PlayerIt)
	{
		AFGCharacterPlayer* Player = *PlayerIt;
		UFGInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr;
		if (!Inventory)
		{
			continue;
		}

		if (!BoundInventories.Contains(Inventory))
		{
			Inventory->OnItemAddedDelegate.AddUniqueDynamic(this, &UMWUnlockSubsystem::OnPlayerItemAdded);
			BoundInventories.Add(Inventory);
		}
	}

	EvaluateAndUnlockSchematics(nullptr);
}

void UMWUnlockSubsystem::ScheduleUnlockCheck(AFGCharacterPlayer* Instigator)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	TWeakObjectPtr<AFGCharacterPlayer> WeakInstigator(Instigator);
	World->GetTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateWeakLambda(this, [this, WeakInstigator]()
		{
			EvaluateAndUnlockSchematics(WeakInstigator.Get());
		}));
}

void UMWUnlockSubsystem::EvaluateAndUnlockSchematics(AFGCharacterPlayer* PreferredInstigator)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
	if (!SchematicManager)
	{
		return;
	}

	const bool bWreathWasUnlocked = SchematicManager->IsSchematicPurchased(MWContentClasses::GetWreathSchematic());
	const bool bBouquetWasUnlocked = SchematicManager->IsSchematicPurchased(MWContentClasses::GetBouquetSchematic());
	if (bWreathWasUnlocked && bBouquetWasUnlocked)
	{
		StopMonitoring();
		return;
	}

	const bool bFicsmasActive = UMWConfigLibrary::IsFicsmasEventActive(World);
	if (!bFicsmasActive)
	{
		return;
	}

	const TSubclassOf<UFGItemDescriptor> SprigClass = MWContentClasses::GetSprigDescriptor();
	const TSubclassOf<UFGItemDescriptor> BowClass = GetFicsmasBowDescriptorClass();

	bool bAnyPlayerHasSprig = false;
	bool bAnyPlayerHasBow = false;
	AFGCharacterPlayer* SprigInstigator = PreferredInstigator;
	AFGCharacterPlayer* BowInstigator = PreferredInstigator;

	for (TActorIterator<AFGCharacterPlayer> PlayerIt(World); PlayerIt; ++PlayerIt)
	{
		AFGCharacterPlayer* Player = *PlayerIt;
		UFGInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr;
		if (!Inventory)
		{
			continue;
		}

		if (!bAnyPlayerHasSprig
			&& (SprigClass && Inventory->HasItems(SprigClass, 1)))
		{
			bAnyPlayerHasSprig = true;
			if (!SprigInstigator)
			{
				SprigInstigator = Player;
			}
		}

		if (!bAnyPlayerHasBow && BowClass && Inventory->HasItems(BowClass, 1))
		{
			bAnyPlayerHasBow = true;
			if (!BowInstigator)
			{
				BowInstigator = Player;
			}
		}
	}

	FMWUnlockEvaluationInput EvalInput;
	EvalInput.bFicsmasActive = bFicsmasActive;
	EvalInput.bWreathAlreadyUnlocked = bWreathWasUnlocked;
	EvalInput.bBouquetAlreadyUnlocked = bBouquetWasUnlocked;
	EvalInput.bAnyPlayerHasSprig = bAnyPlayerHasSprig;
	EvalInput.bAnyPlayerHasFicsmasBow = bAnyPlayerHasBow;

	const FMWUnlockEvaluationResult EvalResult = EvaluateUnlocks(EvalInput);

	bool bWreathUnlocked = bWreathWasUnlocked;
	bool bBouquetUnlocked = bBouquetWasUnlocked;

	if (EvalResult.bUnlockWreath)
	{
		bWreathUnlocked = TryUnlockSchematic(
			MWContentClasses::GetWreathSchematic(),
			SprigInstigator,
			TEXT("First Mistletoe Sprig acquired"));
	}

	if (EvalResult.bUnlockBouquet)
	{
		bBouquetUnlocked = TryUnlockSchematic(
			MWContentClasses::GetBouquetSchematic(),
			BowInstigator ? BowInstigator : SprigInstigator,
			TEXT("Mistletoe Sprig/Wreath + FICSMAS Bow condition met"));
	}

	const bool bWreathFreshlyUnlocked = !bWreathWasUnlocked && bWreathUnlocked;
	const bool bBouquetFreshlyUnlocked = !bBouquetWasUnlocked && bBouquetUnlocked;
	if (bWreathFreshlyUnlocked || bBouquetFreshlyUnlocked)
	{
		NotifyPlayersOfFreshUnlocks(bWreathFreshlyUnlocked, bBouquetFreshlyUnlocked);
	}

	if (bWreathUnlocked && bBouquetUnlocked)
	{
		StopMonitoring();
	}
}

bool UMWUnlockSubsystem::TryUnlockSchematic(
	TSubclassOf<UFGSchematic> SchematicClass,
	AFGCharacterPlayer* Instigator,
	const TCHAR* LogReason)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || !SchematicClass)
	{
		return false;
	}

	if (!UMWConfigLibrary::IsFicsmasEventActive(World))
	{
		return false;
	}

	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
	if (!SchematicManager)
	{
		return false;
	}

	if (SchematicManager->IsSchematicPurchased(SchematicClass))
	{
		return true;
	}

	UE_LOG(
		LogMistletoeWreathUnlock,
		Log,
		TEXT("%s; unlocking %s."),
		LogReason ? LogReason : TEXT("Unlock condition met"),
		*SchematicClass->GetName());

	SchematicManager->GiveAccessToSchematic(
		SchematicClass,
		Instigator,
		ESchematicUnlockFlags::Force | ESchematicUnlockFlags::BlockTelemetry);

	if (SchematicManager->IsSchematicPurchased(SchematicClass))
	{
		UE_LOG(LogMistletoeWreathUnlock, Log, TEXT("%s purchased."), *SchematicClass->GetName());
		return true;
	}

	UE_LOG(
		LogMistletoeWreathUnlock,
		Warning,
		TEXT("GiveAccessToSchematic(%s) did not mark it purchased yet; will retry."),
		*SchematicClass->GetName());
	return false;
}

void UMWUnlockSubsystem::NotifyPlayersOfFreshUnlocks(bool bWreathFreshlyUnlocked, bool bBouquetFreshlyUnlocked)
{
	if (!bWreathFreshlyUnlocked && !bBouquetFreshlyUnlocked)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	// Push native Satisfactory HUD toast notification(s) (with icon, title, and description)
	// to every connected player's client via UMWRemoteCallObject Client RPC.
	// UI/HUD execution is strictly guarded against Dedicated Server inside Client_ShowUnlockNotification_Implementation.
	const TArray<FMWUnlockNotificationEntry> Entries = BuildUnlockToastNotifications(
		bWreathFreshlyUnlocked,
		bBouquetFreshlyUnlocked);
	if (Entries.IsEmpty())
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AFGPlayerController* PlayerController = Cast<AFGPlayerController>(It->Get());
		if (!PlayerController)
		{
			continue;
		}

		if (UMWRemoteCallObject* RCO = PlayerController->GetRemoteCallObjectOfClass<UMWRemoteCallObject>())
		{
			for (const FMWUnlockNotificationEntry& Entry : Entries)
			{
				RCO->Client_ShowUnlockNotification(Entry.Title, Entry.Description, Entry.IconAssetPath);
			}
		}
		else
		{
			UE_LOG(
				LogMistletoeWreathUnlock,
				Warning,
				TEXT("UMWRemoteCallObject unavailable on %s; skipping HUD unlock toast."),
				*PlayerController->GetName());
		}
	}
}

void UMWUnlockSubsystem::StopMonitoring()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollTimerHandle);
	}
	PollTimerHandle.Invalidate();

	for (const TWeakObjectPtr<UFGInventoryComponent>& WeakInventory : BoundInventories)
	{
		if (UFGInventoryComponent* Inventory = WeakInventory.Get())
		{
			Inventory->OnItemAddedDelegate.RemoveDynamic(this, &UMWUnlockSubsystem::OnPlayerItemAdded);
		}
	}
	BoundInventories.Empty();
}
