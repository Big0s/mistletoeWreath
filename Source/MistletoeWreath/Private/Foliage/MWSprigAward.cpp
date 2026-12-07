#include "Foliage/MWSprigAward.h"

#include "Engine/World.h"
#include "FGCharacterPlayer.h"
#include "FGCrate.h"
#include "FGInventoryComponent.h"
#include "FGItemPickup_Spawnable.h"
#include "MWContentClasses.h"

namespace
{
	// Editor builds link FactoryGame's Header-Implementation stubs where FInventoryStack/FInventoryItem
	// constructors leave NumItems uninitialized and SetItemClass is a no-op; Shipping runs CSS's real constructor.
	FInventoryStack MakeItemStack(int32 NumItems, TSubclassOf<UFGItemDescriptor> ItemClass)
	{
#if WITH_EDITOR
		FInventoryStack Stack;
		Stack.NumItems = NumItems;
		Stack.CachedMaxStackSize = INDEX_NONE;
		if (const FClassProperty* ItemClassProp = FindFProperty<FClassProperty>(FInventoryItem::StaticStruct(), TEXT("ItemClass")))
		{
			ItemClassProp->SetObjectPropertyValue_InContainer(&Stack.Item, ItemClass.Get());
		}
		return Stack;
#else
		return FInventoryStack(NumItems, ItemClass);
#endif
	}
}

FMWSprigAwardResult MWSprigAward::Distribute(
	int32 Count,
	TFunctionRef<int32(const FInventoryStack&)> AddToInventoryFn,
	TFunctionRef<bool(const TArray<FInventoryStack>&)> SpawnCrateFn)
{
	FMWSprigAwardResult Result;
	if (Count <= 0)
	{
		return Result;
	}

	Result.TotalRolled = Count;

	const TSubclassOf<UFGItemDescriptor> SprigClass = MWContentClasses::GetSprigDescriptor();
	const FInventoryStack FullStack = MakeItemStack(Count, SprigClass);
	const int32 Added = FMath::Clamp(AddToInventoryFn(FullStack), 0, Count);
	Result.AddedToInventory = Added;

	const int32 Overflow = Count - Added;
	if (Overflow > 0)
	{
		Result.OverflowedToCrate = Overflow;
		TArray<FInventoryStack> OverflowStacks;
		OverflowStacks.Add(MakeItemStack(Overflow, SprigClass));
		Result.bSpawnedCrate = SpawnCrateFn(OverflowStacks);
	}

	return Result;
}

FMWSprigAwardResult MWSprigAward::AwardToPlayer(
	UWorld* World,
	AFGCharacterPlayer* Player,
	int32 Count,
	const FVector& FallbackLocation,
	AActor* ExtraIgnoredActor,
	bool bNotifyPickUp)
{
	auto AddToInventoryFn = [Player, bNotifyPickUp](const FInventoryStack& Stack) -> int32
	{
		if (!Player)
		{
			return 0;
		}

		UFGInventoryComponent* Inventory = Player->GetInventory();
		if (!Inventory)
		{
			return 0;
		}

		const int32 Added = Inventory->AddStack(Stack, true);
		if (Added > 0 && bNotifyPickUp)
		{
			Player->OnPickUpItem();
		}
		return Added;
	};

	auto SpawnCrateFn = [World, Player, FallbackLocation, ExtraIgnoredActor](const TArray<FInventoryStack>& OverflowStacks) -> bool
	{
		if (!World || OverflowStacks.IsEmpty())
		{
			return false;
		}

		FSpawnInventoryCrateParameters CrateParams;
		CrateParams.CrateType = EFGCrateType::CT_DismantleCrate;
		CrateParams.bAllowCrateMerging = Player ? Player->GetAllowDismantleCrateMerging() : true;
		if (Player)
		{
			CrateParams.ActorsToIgnore.Add(Player);
		}
		if (ExtraIgnoredActor)
		{
			CrateParams.ActorsToIgnore.Add(ExtraIgnoredActor);
		}

		const FVector CrateLocation = Player ? Player->GetActorLocation() : FallbackLocation;
		AFGCrate* SpawnedCrate = AFGItemPickup_Spawnable::SpawnInventoryCrate(
			World,
			OverflowStacks,
			CrateLocation,
			CrateParams);
		return SpawnedCrate != nullptr;
	};

	return Distribute(Count, AddToInventoryFn, SpawnCrateFn);
}
