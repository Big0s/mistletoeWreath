#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGItemPickup.h"
#include "Foliage/MWMistletoeFoliage.h"
#include "MWFoliageTestAccess.h"
#include "Misc/AutomationTest.h"
#include "MWScopedTestWorld.h"
#include "MWTestContentAssets.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeFoliageReplicationAndComponentsTest,
	"MistletoeWreath.Foliage.Mistletoe.ReplicationAndComponents",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeFoliageReplicationAndComponentsTest::RunTest(const FString& Parameters)
{
	const AMWMistletoeFoliage* CDO = GetDefault<AMWMistletoeFoliage>();
	if (!TestNotNull(TEXT("AMWMistletoeFoliage CDO should exist"), CDO))
	{
		return false;
	}

	TestTrue(TEXT("Mistletoe foliage must replicate"), CDO->GetIsReplicated());
	TestFalse(TEXT("Mistletoe foliage should not replicate movement"), CDO->IsReplicatingMovement());
	TestFalse(TEXT("Mistletoe foliage CDO should start unharvested"), CDO->IsHarvested());

	TestTrue(
		TEXT("AMWMistletoeFoliage must implement UFGUseableInterface"),
		AMWMistletoeFoliage::StaticClass()->ImplementsInterface(UFGUseableInterface::StaticClass()));
	TestTrue(
		TEXT("AMWMistletoeFoliage must implement UFGChainsawableInterface"),
		AMWMistletoeFoliage::StaticClass()->ImplementsInterface(UFGChainsawableInterface::StaticClass()));

	UStaticMeshComponent* MeshComp = CDO->GetFoliageMeshComponent();
	if (TestNotNull(TEXT("Placeholder MeshComponent should exist"), MeshComp))
	{
		TestNotNull(TEXT("Placeholder static mesh should be assigned"), MeshComp->GetStaticMesh().Get());
		TestTrue(
			TEXT("MeshComponent should block ECC_Visibility for E pickup and Chainsaw traces"),
			MeshComp->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);
		TestTrue(
			TEXT("MeshComponent should block ECC_GameTraceChannel13 (Interact) for Satisfactory E interaction trace"),
			MeshComp->GetCollisionResponseToChannel(ECC_GameTraceChannel13) == ECR_Block);
		TestTrue(
			TEXT("MeshComponent should block ECC_GameTraceChannel6 (WeaponInstantHit) for Chainsaw/weapon traces"),
			MeshComp->GetCollisionResponseToChannel(ECC_GameTraceChannel6) == ECR_Block);
	}

	USphereComponent* OverlapSphere = CDO->GetVehicleOverlapSphere();
	if (TestNotNull(TEXT("VehicleOverlapSphere should exist"), OverlapSphere))
	{
		TestTrue(
			TEXT("VehicleOverlapSphere should overlap ECC_Vehicle"),
			OverlapSphere->GetCollisionResponseToChannel(ECC_Vehicle) == ECR_Overlap);
		TestTrue(
			TEXT("VehicleOverlapSphere should generate overlap events"),
			OverlapSphere->GetGenerateOverlapEvents());
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeFoliageDropRangeTest,
	"MistletoeWreath.Foliage.Mistletoe.DropRange",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeFoliageDropRangeTest::RunTest(const FString& Parameters)
{
	// The drop is the Blueprint Desc_MistletoeSprig.
	const UClass* SprigBpClass = MWTestContent::Sprig(*this);
	TestTrue(
		TEXT("Drop item class should be /MistletoeWreath/Descriptors/Desc_MistletoeSprig"),
		SprigBpClass && AMWMistletoeFoliage::GetDropItemClass() && AMWMistletoeFoliage::GetDropItemClass()->IsChildOf(SprigBpClass));

	constexpr int32 SampleCount = 200;
	for (int32 Index = 0; Index < SampleCount; ++Index)
	{
		const int32 Rolled = AMWMistletoeFoliage::RollDropCount();
		if (Rolled < 4 || Rolled > 10)
		{
			AddError(FString::Printf(
				TEXT("RollDropCount returned %d outside expected [4, 10] range on iteration %d"),
				Rolled,
				Index));
			return false;
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeFoliageHarvestStateTransitionsTest,
	"MistletoeWreath.Foliage.Mistletoe.HarvestStateTransitions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeFoliageHarvestStateTransitionsTest::RunTest(const FString& Parameters)
{
	// Actors need a UWorld, otherwise AActor::ProcessEvent drops Execute_* interface calls.
	FMWScopedTestWorld ScopedWorld;
	ScopedWorld.InitializeActors();
	if (!TestNotNull(TEXT("Test world should be created"), ScopedWorld.World))
	{
		return false;
	}

	AMWMistletoeFoliage* Foliage = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
	if (!TestNotNull(TEXT("Transient AMWMistletoeFoliage instance should be created"), Foliage))
	{
		return false;
	}

	// Pre-harvest state: useable and chainsawable
	TestFalse(TEXT("New foliage should not be harvested"), Foliage->IsHarvested());
	TestTrue(
		TEXT("Unharvested foliage should be useable"),
		IFGUseableInterface::Execute_IsUseable(Foliage));
	TestTrue(
		TEXT("Unharvested foliage should be chainsawable"),
		IFGChainsawableInterface::Execute_IsChainsawable(Foliage));
	TestTrue(
		TEXT("Chainsaw mesh component should match FoliageMeshComponent"),
		IFGChainsawableInterface::Execute_GetMeshComponent(Foliage) == Foliage->GetFoliageMeshComponent());

	// FUseState::SetUseState and the FInventoryStack constructors are empty FactoryGame stubs in the editor project,
	// so the use-state written by UpdateUseState and the contents of the chainsaw return stack cannot be observed here.
	// Instead the test drives the look-at text through the State field directly (via reflection) and checks the
	// chainsaw drop through the foliage's own cached count and drop class.
	const FProperty* UseStateProperty = FindFProperty<FProperty>(FUseState::StaticStruct(), TEXT("State"));
	if (!TestNotNull(TEXT("FUseState::State property should exist"), UseStateProperty))
	{
		return false;
	}
	auto MakeUseState = [UseStateProperty](TSubclassOf<UFGUseState> StateClass)
	{
		FUseState UseState;
		*UseStateProperty->ContainerPtrToValuePtr<TSubclassOf<UFGUseState>>(&UseState) = StateClass;
		return UseState;
	};

	FUseState UseState;
	IFGUseableInterface::Execute_UpdateUseState(
		Foliage,
		nullptr,
		FVector::ZeroVector,
		Foliage->GetFoliageMeshComponent(),
		UseState);

	TestEqual(
		TEXT("Look-at description should be 'Pick up Mistletoe' when valid"),
		IFGUseableInterface::Execute_GetLookAtDecription(Foliage, nullptr, MakeUseState(UFGUseState_Valid::StaticClass())).ToString(),
		FString(TEXT("Pick up Mistletoe")));

	TestEqual(
		TEXT("Look-at description should be 'Inventory Full' when inventory is full"),
		IFGUseableInterface::Execute_GetLookAtDecription(Foliage, nullptr, MakeUseState(UFGUseState_FullInventory::StaticClass())).ToString(),
		FString(TEXT("Inventory Full")));

	// Chainsaw return is side-effect free and caches a deterministic MinDropCount-MaxDropCount Mistletoe Sprig drop.
	// (FInventoryStack::NumItems is a stub here, so the rolled count is read from the cache via the test access.)
	IFGChainsawableInterface::Execute_GetActorChainsawReturn(Foliage);
	const int32 CachedDropCount = FMWFoliageTestAccess::CachedChainsawDropCount(Foliage);
	TestTrue(
		TEXT("Chainsaw drop count should be in [MinDropCount, MaxDropCount]"),
		CachedDropCount >= AMWMistletoeFoliage::MinDropCount && CachedDropCount <= AMWMistletoeFoliage::MaxDropCount);
	const TSubclassOf<UFGItemDescriptor> DropItemClass = AMWMistletoeFoliage::GetDropItemClass();
	const UClass* SprigBpClass = MWTestContent::Sprig(*this);
	TestTrue(
		TEXT("Chainsaw drop item class should be Desc_MistletoeSprig (Blueprint)"),
		SprigBpClass && DropItemClass && DropItemClass->IsChildOf(SprigBpClass));
	TestFalse(
		TEXT("Querying chainsaw return must not prematurely mark foliage harvested"),
		Foliage->IsHarvested());
	TestTrue(
		TEXT("Foliage should remain chainsawable after querying return stack"),
		IFGChainsawableInterface::Execute_IsChainsawable(Foliage));

	IFGChainsawableInterface::Execute_GetActorChainsawReturn(Foliage);
	TestEqual(
		TEXT("Repeated chainsaw return query must keep the same deterministic count"),
		FMWFoliageTestAccess::CachedChainsawDropCount(Foliage),
		CachedDropCount);

	// Tree-removal consumption: a chainsaw cut yields the rolled [Min, Max] count once, a destruction yields 0.
	{
		AMWMistletoeFoliage* ChainsawCut = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
		AMWMistletoeFoliage* Destroyed = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
		if (TestNotNull(TEXT("Second foliage should spawn"), ChainsawCut) && TestNotNull(TEXT("Third foliage should spawn"), Destroyed))
		{
			IFGChainsawableInterface::Execute_GetActorChainsawReturn(ChainsawCut);
			const int32 Cached = FMWFoliageTestAccess::CachedChainsawDropCount(ChainsawCut);
			const int32 Drops = ChainsawCut->ConsumeForTreeRemoval(true);
			TestEqual(TEXT("Tree removal returns exactly the count the chainsaw return rolled"), Drops, Cached);
			TestTrue(
				TEXT("Chainsaw tree removal drop count should be in [MinDropCount, MaxDropCount]"),
				Drops >= AMWMistletoeFoliage::MinDropCount && Drops <= AMWMistletoeFoliage::MaxDropCount);
			TestTrue(TEXT("Chainsaw tree removal consumes the clump"), ChainsawCut->IsHarvested());
			TestEqual(TEXT("A consumed clump yields no second drop"), ChainsawCut->ConsumeForTreeRemoval(true), 0);
			TestEqual(TEXT("Destruction of the host tree yields 0 sprigs"), Destroyed->ConsumeForTreeRemoval(false), 0);
			TestTrue(TEXT("Destruction of the host tree still consumes the clump"), Destroyed->IsHarvested());
		}
	}

	// Transition to harvested state: non-respawn / no double-drop guard
	Foliage->MarkHarvested();
	TestTrue(TEXT("Foliage should be marked harvested after MarkHarvested"), Foliage->IsHarvested());
	TestFalse(
		TEXT("Harvested foliage should no longer be useable"),
		IFGUseableInterface::Execute_IsUseable(Foliage));
	TestFalse(
		TEXT("Harvested foliage should no longer be chainsawable"),
		IFGChainsawableInterface::Execute_IsChainsawable(Foliage));

	const FInventoryStack PostHarvestChainsawReturn = IFGChainsawableInterface::Execute_GetActorChainsawReturn(Foliage);
	TestFalse(
		TEXT("Chainsaw return on harvested foliage must return empty stack"),
		PostHarvestChainsawReturn.HasItems());

	FUseState PostHarvestUseState;
	IFGUseableInterface::Execute_UpdateUseState(
		Foliage,
		nullptr,
		FVector::ZeroVector,
		Foliage->GetFoliageMeshComponent(),
		PostHarvestUseState);
	TestNull(
		TEXT("UpdateUseState should clear use state after harvest"),
		PostHarvestUseState.GetState().Get());

	if (UStaticMeshComponent* MeshComp = Foliage->GetFoliageMeshComponent())
	{
		TestFalse(TEXT("MeshComponent should be hidden after harvest"), MeshComp->IsVisible());
		TestTrue(
			TEXT("MeshComponent collision should be disabled after harvest"),
			MeshComp->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeFoliageDamageFilteringTest,
	"MistletoeWreath.Foliage.Mistletoe.DamageFiltering",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeFoliageDamageFilteringTest::RunTest(const FString& Parameters)
{
	TestFalse(
		TEXT("Non-radial, non-destructible damage (e.g. Xeno-Zapper/Rifle) must not destroy mistletoe"),
		AMWMistletoeFoliage::ShouldDestroyFromDamage(false, false));
	TestTrue(
		TEXT("Radial explosive damage (e.g. Nobelisk) must destroy mistletoe"),
		AMWMistletoeFoliage::ShouldDestroyFromDamage(true, false));
	TestTrue(
		TEXT("Destructible-damaging damage type must destroy mistletoe"),
		AMWMistletoeFoliage::ShouldDestroyFromDamage(false, true));
	TestTrue(
		TEXT("Radial + destructible-damaging damage must destroy mistletoe"),
		AMWMistletoeFoliage::ShouldDestroyFromDamage(true, true));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeFoliageManualHarvestOverflowTest,
	"MistletoeWreath.Foliage.Mistletoe.ManualHarvestOverflow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeFoliageManualHarvestOverflowTest::RunTest(const FString& Parameters)
{
	// Actors need a UWorld, otherwise AActor::ProcessEvent drops Execute_* interface calls.
	FMWScopedTestWorld ScopedWorld;
	ScopedWorld.InitializeActors();
	if (!TestNotNull(TEXT("Test world should be created"), ScopedWorld.World))
	{
		return false;
	}

	// 1. Full inventory space: all sprigs go to inventory, no crate spawned, clump harvested.
	{
		AMWMistletoeFoliage* Foliage = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
		if (!TestNotNull(TEXT("Foliage instance for full-space test should be created"), Foliage))
		{
			return false;
		}

		int32 CrateCallCount = 0;
		const FMWSprigAwardResult Result = Foliage->HarvestManuallyWithCallbacks(
			8,
			nullptr,
			[](const FInventoryStack& Stack) { return Stack.NumItems; },
			[&](const TArray<FInventoryStack>&)
			{
				++CrateCallCount;
				return true;
			});

		TestEqual(TEXT("Full space: TotalRolled should be 8"), Result.TotalRolled, 8);
		TestEqual(TEXT("Full space: AddedToInventory should be 8"), Result.AddedToInventory, 8);
		TestEqual(TEXT("Full space: OverflowedToCrate should be 0"), Result.OverflowedToCrate, 0);
		TestFalse(TEXT("Full space: bSpawnedCrate should be false"), Result.bSpawnedCrate);
		TestEqual(TEXT("Full space: crate callback must not be invoked"), CrateCallCount, 0);
		TestTrue(TEXT("Full space: clump must be marked harvested"), Foliage->IsHarvested());
		TestFalse(TEXT("Full space: harvested clump must no longer be useable"), IFGUseableInterface::Execute_IsUseable(Foliage));
	}

	// 2. Partial inventory space (e.g., room for MinDropCount=4 while rolled 9): excess goes to crate with zero loss.
	{
		AMWMistletoeFoliage* Foliage = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
		if (!TestNotNull(TEXT("Foliage instance for partial-space test should be created"), Foliage))
		{
			return false;
		}

		int32 CrateCallCount = 0;
		int32 CrateSprigCount = 0;
		TSubclassOf<UFGItemDescriptor> CrateItemClass;
		const FMWSprigAwardResult Result = Foliage->HarvestManuallyWithCallbacks(
			9,
			nullptr,
			[](const FInventoryStack&) { return AMWMistletoeFoliage::MinDropCount; },
			[&](const TArray<FInventoryStack>& Stacks)
			{
				++CrateCallCount;
				for (const FInventoryStack& Stack : Stacks)
				{
					CrateSprigCount += Stack.NumItems;
					CrateItemClass = Stack.Item.GetItemClass();
				}
				return true;
			});

		TestEqual(TEXT("Partial space: TotalRolled should be 9"), Result.TotalRolled, 9);
		TestEqual(TEXT("Partial space: AddedToInventory should be 4"), Result.AddedToInventory, 4);
		TestEqual(TEXT("Partial space: OverflowedToCrate should be 5"), Result.OverflowedToCrate, 5);
		TestTrue(TEXT("Partial space: bSpawnedCrate should be true"), Result.bSpawnedCrate);
		TestEqual(TEXT("Partial space: crate callback should run once"), CrateCallCount, 1);
		TestEqual(TEXT("Partial space: no sprigs may be lost (inventory + crate == rolled)"), Result.AddedToInventory + CrateSprigCount, 9);
		TestTrue(
			TEXT("Partial space: overflow crate item class should be Desc_MistletoeSprig (Blueprint)"),
			MWTestContent::Sprig(*this) && CrateItemClass && CrateItemClass->IsChildOf(MWTestContent::Sprig(*this)));
		TestTrue(TEXT("Partial space: clump must be marked harvested"), Foliage->IsHarvested());

		// Repeated harvest on already-harvested clump must be a no-op.
		int32 RepeatInventoryCalls = 0;
		const FMWSprigAwardResult RepeatResult = Foliage->HarvestManuallyWithCallbacks(
			6,
			nullptr,
			[&](const FInventoryStack& Stack)
			{
				++RepeatInventoryCalls;
				return Stack.NumItems;
			},
			[](const TArray<FInventoryStack>&) { return true; });
		TestEqual(TEXT("Repeated harvest must not roll items"), RepeatResult.TotalRolled, 0);
		TestEqual(TEXT("Repeated harvest must not touch inventory"), RepeatInventoryCalls, 0);
	}

	// 3. Zero inventory space + crate spawn succeeds: all sprigs go to crate, clump is harvested.
	{
		AMWMistletoeFoliage* Foliage = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
		if (!TestNotNull(TEXT("Foliage instance for crate-only test should be created"), Foliage))
		{
			return false;
		}

		int32 CrateSprigCount = 0;
		const FMWSprigAwardResult Result = Foliage->HarvestManuallyWithCallbacks(
			6,
			nullptr,
			[](const FInventoryStack&) { return 0; },
			[&](const TArray<FInventoryStack>& Stacks)
			{
				for (const FInventoryStack& Stack : Stacks)
				{
					CrateSprigCount += Stack.NumItems;
				}
				return true;
			});

		TestEqual(TEXT("Crate-only: AddedToInventory should be 0"), Result.AddedToInventory, 0);
		TestEqual(TEXT("Crate-only: OverflowedToCrate should be 6"), Result.OverflowedToCrate, 6);
		TestTrue(TEXT("Crate-only: bSpawnedCrate should be true"), Result.bSpawnedCrate);
		TestEqual(TEXT("Crate-only: crate must receive all 6 sprigs"), CrateSprigCount, 6);
		TestTrue(TEXT("Crate-only: clump must be marked harvested"), Foliage->IsHarvested());
	}

	// 4. Zero inventory space + crate spawn fails: clump must NOT be harvested or destroyed.
	{
		AMWMistletoeFoliage* Foliage = ScopedWorld.World->SpawnActor<AMWMistletoeFoliage>();
		if (!TestNotNull(TEXT("Foliage instance for failed-harvest test should be created"), Foliage))
		{
			return false;
		}

		const FMWSprigAwardResult Result = Foliage->HarvestManuallyWithCallbacks(
			6,
			nullptr,
			[](const FInventoryStack&) { return 0; },
			[](const TArray<FInventoryStack>&) { return false; });

		TestEqual(TEXT("Failed harvest: AddedToInventory should be 0"), Result.AddedToInventory, 0);
		TestEqual(TEXT("Failed harvest: OverflowedToCrate should be 6"), Result.OverflowedToCrate, 6);
		TestFalse(TEXT("Failed harvest: bSpawnedCrate should be false"), Result.bSpawnedCrate);
		TestFalse(TEXT("Failed harvest: clump must remain unharvested when neither inventory nor crate accepted sprigs"), Foliage->IsHarvested());
		TestTrue(TEXT("Failed harvest: clump must remain useable"), IFGUseableInterface::Execute_IsUseable(Foliage));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
