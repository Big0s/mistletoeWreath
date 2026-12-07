#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MWUnlockSubsystem.generated.h"

class AFGCharacterPlayer;
class UFGInventoryComponent;
class UFGItemDescriptor;
class UFGSchematic;

DECLARE_LOG_CATEGORY_EXTERN(LogMistletoeWreathUnlock, Log, All);

/** Input snapshot for pure unlock rule evaluation. */
struct FMWUnlockEvaluationInput
{
	bool bFicsmasActive = false;
	bool bWreathAlreadyUnlocked = false;
	bool bBouquetAlreadyUnlocked = false;
	bool bAnyPlayerHasSprig = false;
	bool bAnyPlayerHasFicsmasBow = false;
};

/** Output of pure unlock rule evaluation. */
struct FMWUnlockEvaluationResult
{
	bool bUnlockWreath = false;
	bool bUnlockBouquet = false;
	bool bAllUnlockedAfter = false;
};

/** Pure data payload for a single native HUD toast notification (BPW_HUDNotification_Default). */
struct FMWUnlockNotificationEntry
{
	FText Title;
	FText Description;
	FString IconAssetPath;
};

/**
 * Server-authoritative world subsystem that monitors player inventories for
 * Mistletoe Sprig and FICSMAS Bow acquisitions and automatically unlocks:
 * - Schematic_MistletoeWreath (first Mistletoe Sprig)
 * - Schematic_MistletoeBouquet (Wreath unlocked or Mistletoe Sprig present AND FICSMAS Bow present)
 *
 * Runs only on authority (Standalone, Listen Server, Dedicated Server).
 * AFGSchematicManager replicates unlocked schematics to all clients and persists them in the save file.
 * Monitoring stops once both schematics have been purchased (even outside FICSMAS).
 */
UCLASS()
class MISTLETOEWREATH_API UMWUnlockSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Pure helper: evaluates which schematics should be unlocked and whether all schematics are unlocked afterwards. */
	static FMWUnlockEvaluationResult EvaluateUnlocks(const FMWUnlockEvaluationInput& Input);

	/** Pure helper: builds native HUD toast entries (title, description, icon path) for freshly unlocked schematics (0, 1, or 2 entries). */
	static TArray<FMWUnlockNotificationEntry> BuildUnlockToastNotifications(
		bool bWreathFreshlyUnlocked,
		bool bBouquetFreshlyUnlocked);

	// Begin UWorldSubsystem interface
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	// End UWorldSubsystem interface

private:
	UFUNCTION()
	void OnPlayerItemAdded(TSubclassOf<UFGItemDescriptor> ItemClass, int32 NumAdded, UFGInventoryComponent* SourceInventory);

	/** Periodically binds late-joining players' inventories and evaluates unlock conditions until both schematics are unlocked. */
	void PollAndBindPlayers();

	/** Schedules EvaluateAndUnlockSchematics on the next tick to avoid re-entrant mutations inside inventory callbacks. */
	void ScheduleUnlockCheck(AFGCharacterPlayer* Instigator);

	/** Evaluates all player inventories and unlocks Wreath and/or Bouquet schematics as conditions are met. */
	void EvaluateAndUnlockSchematics(AFGCharacterPlayer* PreferredInstigator = nullptr);

	/** Grants SchematicClass via AFGSchematicManager if not already purchased. Returns true once purchased. */
	bool TryUnlockSchematic(TSubclassOf<UFGSchematic> SchematicClass, AFGCharacterPlayer* Instigator, const TCHAR* LogReason);

	/** Pushes native client HUD toast notifications (with icon, title, and description) for freshly unlocked schematics. */
	void NotifyPlayersOfFreshUnlocks(bool bWreathFreshlyUnlocked, bool bBouquetFreshlyUnlocked);

	/** Resolves and returns the vanilla FICSMAS Bow item descriptor class (Desc_XmasBow_C). */
	static TSubclassOf<UFGItemDescriptor> GetFicsmasBowDescriptorClass();

	/** Stops the poll timer and unbinds all inventory delegates once both schematics are unlocked or on teardown. */
	void StopMonitoring();

	FTimerHandle PollTimerHandle;
	TSet<TWeakObjectPtr<UFGInventoryComponent>> BoundInventories;
};
