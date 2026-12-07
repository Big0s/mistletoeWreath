#pragma once

#include "CoreMinimal.h"
#include "FGChainsawableInterface.h"
#include "FGUseableInterface.h"
#include "Foliage/MWSprigAward.h"
#include "GameFramework/Actor.h"
#include "MWMistletoeFoliage.generated.h"

class AFGCharacterPlayer;
class AMWMistletoeSpawnSubsystem;
class UFGItemDescriptor;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Server-side relationship of a clump to its owning spawn subsystem (not replicated; replaces four bool flags).
 * Transitions: Unbound -> Bound (BindToSlot); Bound -> Reported (slot handed to the owner exactly once, by harvest,
 * destruction, chainsaw on the clump or ConsumeForTreeRemoval); Bound -> Despawning (Despawn: disappears without
 * being collected).
 */
enum class EMWMistletoeSlotState : uint8
{
	/** Not tied to a host tree slot (console-spawned clumps): never reports anything. */
	Unbound,
	/** Tied to a slot of the owner; the slot has not been reported yet. */
	Bound,
	/** The slot was already reported to the owner (guards against a double notification). */
	Reported,
	/** Disappearing without harvest (level unload / FICSMAS end): EndPlay must not report the slot. */
	Despawning
};

/**
 * Harvestable mistletoe foliage actor.
 * Supports manual pickup (E), chainsaw harvesting, Nobelisk/explosion destruction,
 * and vehicle crushing, with full server-authoritative multiplayer replication.
 */
UCLASS(Blueprintable)
class MISTLETOEWREATH_API AMWMistletoeFoliage
	: public AActor
	, public IFGUseableInterface
	, public IFGChainsawableInterface
{
	GENERATED_BODY()

public:
	static constexpr int32 MinDropCount = 4;
	static constexpr int32 MaxDropCount = 10;

	AMWMistletoeFoliage();

	//~ Begin AActor interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(
		float DamageAmount,
		struct FDamageEvent const& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser) override;
	//~ End AActor interface

	//~ Begin IFGUseableInterface
	virtual void UpdateUseState_Implementation(
		AFGCharacterPlayer* byCharacter,
		const FVector& atLocation,
		UPrimitiveComponent* componentHit,
		FUseState& out_useState) override;
	virtual void OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual bool IsUseable_Implementation() const override;
	virtual void StartIsLookedAt_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual void StopIsLookedAt_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(
		AFGCharacterPlayer* byCharacter,
		const FUseState& state) const override;
	//~ End IFGUseableInterface

	//~ Begin IFGChainsawableInterface
	virtual bool IsChainsawable_Implementation() override;
	virtual UStaticMeshComponent* GetMeshComponent_Implementation() override;
	virtual FInventoryStack GetActorChainsawReturn_Implementation() override;
	//~ End IFGChainsawableInterface

	/** Rolls a random drop count in [MinDropCount, MaxDropCount] (4-10). */
	UFUNCTION(BlueprintPure, Category = "Mistletoe")
	static int32 RollDropCount();

	/** Returns the item descriptor class dropped when harvesting mistletoe. */
	UFUNCTION(BlueprintPure, Category = "Mistletoe")
	static TSubclassOf<UFGItemDescriptor> GetDropItemClass();

	/** Returns true when a damage event (radial/explosive or destructible-damaging) should destroy mistletoe. */
	UFUNCTION(BlueprintPure, Category = "Mistletoe")
	static bool ShouldDestroyFromDamage(bool bIsRadialDamage, bool bDamagesDestructible);

	/** Returns true once this mistletoe clump has been harvested or destroyed. */
	UFUNCTION(BlueprintPure, Category = "Mistletoe")
	bool IsHarvested() const { return bHarvested; }

	/** Returns the foliage mesh component (placeholder mesh, easy to swap later). */
	FORCEINLINE UStaticMeshComponent* GetFoliageMeshComponent() const { return MeshComponent; }

	/** Returns the vehicle overlap trigger sphere component. */
	FORCEINLINE USphereComponent* GetVehicleOverlapSphere() const { return VehicleOverlapSphere; }

	/** Marks this foliage as harvested and disables visuals/collision (authority or tests). */
	void MarkHarvested();

	/**
	 * Binds this clump to a deterministic host tree slot owned by the given subsystem (server-only). The clump
	 * reports its harvest/destruction to this owner (weak reference, no global lookup). Never called for
	 * console-spawned clumps, which stay unbound and persist nothing.
	 */
	void BindToSlot(AMWMistletoeSpawnSubsystem* InOwner, uint32 InTreeLocationHash, int32 InSlotIndex);

	/** Returns true when this clump was spawned for a deterministic host tree slot. */
	bool HasSourceTreeSlot() const { return SlotState != EMWMistletoeSlotState::Unbound; }

	/** Returns the host tree's location hash (valid only when HasSourceTreeSlot() is true). */
	uint32 GetSourceTreeLocationHash() const { return SourceTreeLocationHash; }

	/** Returns the slot index on the host tree (valid only when HasSourceTreeSlot() is true). */
	int32 GetSourceSlotIndex() const { return SourceSlotIndex; }

	/**
	 * Disappears without being collected (level unload, end of FICSMAS): destroys the clump and EndPlay does not
	 * report the slot, so it stays collectable.
	 */
	void Despawn();

	/**
	 * Executes manual harvest sprig distribution and clump consumption using injectable inventory/crate callbacks.
	 * Marks the clump harvested and destroys it when at least one sprig entered inventory or an overflow crate spawned;
	 * leaves the clump intact if neither succeeded.
	 */
	FMWSprigAwardResult HarvestManuallyWithCallbacks(
		int32 DropCount,
		AFGCharacterPlayer* HarvestingCharacter,
		TFunctionRef<int32(const FInventoryStack&)> AddToInventoryFn,
		TFunctionRef<bool(const TArray<FInventoryStack>&)> SpawnCrateFn);

	/**
	 * Server-side removal because the host tree was cut down or destroyed. Returns the sprig count to award:
	 * a rolled [MinDropCount, MaxDropCount] value (the same one GetActorChainsawReturn reports) when bChainsaw is true
	 * and the clump was not yet harvested, otherwise 0. The clump is consumed and destroyed and its slot counts as
	 * reported, so EndPlay does not notify the owner a second time.
	 */
	int32 ConsumeForTreeRemoval(bool bChainsaw);

protected:
	friend struct FMWFoliageTestAccess;

	/**
	 * Manual harvest: AwardFn is given DropCount and awards the sprigs (e.g. MWSprigAward::AwardToPlayer). Marks the clump
	 * harvested and destroys it when at least one sprig entered inventory or an overflow crate spawned; leaves the clump
	 * intact if neither succeeded. Clump consumption is shared with HarvestManuallyWithCallbacks.
	 */
	FMWSprigAwardResult HarvestManually(
		int32 DropCount,
		AFGCharacterPlayer* HarvestingCharacter,
		TFunctionRef<FMWSprigAwardResult(int32)> AwardFn);

	/** Placeholder visual mesh representing the mistletoe clump. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mistletoe")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Overlap sphere used to detect vehicles running over the mistletoe. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mistletoe")
	TObjectPtr<USphereComponent> VehicleOverlapSphere;

	/** Optional sound played at the foliage location when harvested by hand. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mistletoe|Audio")
	TObjectPtr<USoundBase> HarvestSound;

	/**
	 * Replicated flag preventing double-harvesting or respawning. It stays a separate replicated field (and keeps its
	 * OnRep) because clients need the visual/collision state, whereas SlotState is server-only and not replicated;
	 * merging them would change replication.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_Harvested)
	bool bHarvested = false;

	/** Lazily rolled deterministic drop count for chainsaw queries so repeated calls return the same stack. */
	int32 CachedChainsawDropCount = 0;

	/** Server-side association with the host tree slot for save persistence. */
	uint32 SourceTreeLocationHash = 0;
	int32 SourceSlotIndex = 0;
	EMWMistletoeSlotState SlotState = EMWMistletoeSlotState::Unbound;

	/** Subsystem that owns the slot; weak so a subsystem destroyed before the clump (teardown) is simply skipped. */
	TWeakObjectPtr<AMWMistletoeSpawnSubsystem> SlotOwner;

	/** Returns the cached or newly rolled [4, 10] sprig drop count for chainsaw harvesting. */
	int32 GetOrRollChainsawDropCount();

	/** Reports the slot to the owner once when a bound clump is harvested or destroyed. */
	void NotifySpawnSubsystemHarvested();

	UFUNCTION()
	void OnRep_Harvested();

	UFUNCTION()
	void HandleVehicleOverlapBegin(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHarvestEffects(AFGCharacterPlayer* HarvestingCharacter);

	/** Optional Blueprint hook fired on clients/listen server when mistletoe is harvested. */
	UFUNCTION(BlueprintCosmetic, BlueprintImplementableEvent, Category = "Mistletoe")
	void OnHarvestEffectsPlayed(AFGCharacterPlayer* HarvestingCharacter);

	/** Applies harvested visual/collision state locally. */
	void ApplyHarvestedState();

	/** Server-side helper to mark harvested, broadcast cosmetic effects, and schedule actor destruction. */
	void MarkHarvestedAndDestroy(bool bPlayPickupEffects, AFGCharacterPlayer* HarvestingCharacter);
};
