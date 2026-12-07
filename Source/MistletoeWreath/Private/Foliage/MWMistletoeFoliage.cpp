#include "Foliage/MWMistletoeFoliage.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DamageTypes/FGDamageType.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGItemPickup.h"
#include "FGOutlineComponent.h"
#include "FGVehicle.h"
#include "MWContentClasses.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Subsystems/MWMistletoeSpawnSubsystem.h"
#include "UObject/ConstructorHelpers.h"

AMWMistletoeFoliage::AMWMistletoeFoliage()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	SetReplicateMovement(false);

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MistletoeMesh"));
	RootComponent = MeshComponent;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> MistletoeMesh(
		TEXT("/MistletoeWreath/Meshes/SM_MistletoeBush.SM_MistletoeBush"));
	if (MistletoeMesh.Succeeded())
	{
		MeshComponent->SetStaticMesh(MistletoeMesh.Get());
		MeshComponent->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
	}
	else
	{
		static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PlaceholderMesh(
			TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (PlaceholderMesh.Succeeded())
		{
			MeshComponent->SetStaticMesh(PlaceholderMesh.Get());
		}

		static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> PlaceholderMaterial(
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (PlaceholderMaterial.Succeeded())
		{
			MeshComponent->SetMaterial(0, PlaceholderMaterial.Get());
		}

		MeshComponent->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.45f));
	}
	// Satisfactory custom trace channels (DefaultEngine.ini):
	// ECC_GameTraceChannel13 = Interact (TC_Interact), ECC_GameTraceChannel6 = WeaponInstantHit (TC_WeaponInstantHit).
	constexpr ECollisionChannel InteractTraceChannel = ECC_GameTraceChannel13;
	constexpr ECollisionChannel WeaponInstantHitTraceChannel = ECC_GameTraceChannel6;

	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	MeshComponent->SetCollisionObjectType(ECC_WorldDynamic);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(InteractTraceChannel, ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(WeaponInstantHitTraceChannel, ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	MeshComponent->SetGenerateOverlapEvents(false);

	VehicleOverlapSphere = CreateDefaultSubobject<USphereComponent>(TEXT("VehicleOverlapSphere"));
	VehicleOverlapSphere->SetupAttachment(MeshComponent);
	VehicleOverlapSphere->SetRelativeLocation(FVector(0.0f, 0.0f, 30.0f));
	VehicleOverlapSphere->InitSphereRadius(60.0f);
	VehicleOverlapSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	VehicleOverlapSphere->SetCollisionObjectType(ECC_WorldDynamic);
	VehicleOverlapSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	VehicleOverlapSphere->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	VehicleOverlapSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	VehicleOverlapSphere->SetGenerateOverlapEvents(true);
}

void AMWMistletoeFoliage::BeginPlay()
{
	Super::BeginPlay();

	if (VehicleOverlapSphere)
	{
		VehicleOverlapSphere->OnComponentBeginOverlap.AddDynamic(
			this,
			&AMWMistletoeFoliage::HandleVehicleOverlapBegin);
	}

	if (bHarvested)
	{
		ApplyHarvestedState();
	}
}

void AMWMistletoeFoliage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const UWorld* World = GetWorld();
	if (World && GetNetMode() != NM_DedicatedServer)
	{
		if (UFGOutlineComponent* Outline = UFGOutlineComponent::Get(World))
		{
			Outline->HideOutline(this);
		}
	}

	if (HasAuthority()
		&& EndPlayReason == EEndPlayReason::Destroyed
		&& SlotState == EMWMistletoeSlotState::Bound
		&& World
		&& !World->bIsTearingDown)
	{
		// Handles direct chainsawing via AFGChainsaw::RemoveChainsawableObject, which destroys
		// the actor without calling MarkHarvestedAndDestroy.
		NotifySpawnSubsystemHarvested();
	}

	Super::EndPlay(EndPlayReason);
}

void AMWMistletoeFoliage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMWMistletoeFoliage, bHarvested);
}

float AMWMistletoeFoliage::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	if (HasAuthority() && !bHarvested && DamageAmount > 0.0f)
	{
		const bool bIsRadialDamage = DamageEvent.IsOfType(FRadialDamageEvent::ClassID);
		bool bDamagesDestructible = false;
		if (DamageEvent.DamageTypeClass)
		{
			if (const UFGDamageType* FGDamageType = Cast<UFGDamageType>(DamageEvent.DamageTypeClass->GetDefaultObject()))
			{
				bDamagesDestructible = FGDamageType->mShouldDamageDestructible;
			}
		}

		if (ShouldDestroyFromDamage(bIsRadialDamage, bDamagesDestructible))
		{
			MarkHarvestedAndDestroy(false, nullptr);
		}
	}

	return ActualDamage;
}

void AMWMistletoeFoliage::UpdateUseState_Implementation(
	AFGCharacterPlayer* byCharacter,
	const FVector& atLocation,
	UPrimitiveComponent* componentHit,
	FUseState& out_useState)
{
	if (bHarvested)
	{
		out_useState.SetUseState(nullptr);
		return;
	}

	if (byCharacter)
	{
		if (UFGInventoryComponent* Inventory = byCharacter->GetInventory())
		{
			const FInventoryStack MinimumDrop(MinDropCount, GetDropItemClass());
			if (!Inventory->HasEnoughSpaceForStack(MinimumDrop))
			{
				out_useState.SetUseState(UFGUseState_FullInventory::StaticClass());
				return;
			}
		}
	}

	out_useState.SetUseState(UFGUseState_Valid::StaticClass());
}

void AMWMistletoeFoliage::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	if (!HasAuthority() || bHarvested || !byCharacter)
	{
		return;
	}

	UFGInventoryComponent* Inventory = byCharacter->GetInventory();
	if (!Inventory)
	{
		return;
	}

	UWorld* World = GetWorld();
	const int32 DropCount = RollDropCount();

	HarvestManually(
		DropCount,
		byCharacter,
		[this, World, byCharacter](int32 Count)
		{
			return MWSprigAward::AwardToPlayer(World, byCharacter, Count, byCharacter->GetActorLocation(), this, false);
		});
}

FMWSprigAwardResult AMWMistletoeFoliage::HarvestManuallyWithCallbacks(
	int32 DropCount,
	AFGCharacterPlayer* HarvestingCharacter,
	TFunctionRef<int32(const FInventoryStack&)> AddToInventoryFn,
	TFunctionRef<bool(const TArray<FInventoryStack>&)> SpawnCrateFn)
{
	return HarvestManually(
		DropCount,
		HarvestingCharacter,
		[&](int32 Count) { return MWSprigAward::Distribute(Count, AddToInventoryFn, SpawnCrateFn); });
}

FMWSprigAwardResult AMWMistletoeFoliage::HarvestManually(
	int32 DropCount,
	AFGCharacterPlayer* HarvestingCharacter,
	TFunctionRef<FMWSprigAwardResult(int32)> AwardFn)
{
	FMWSprigAwardResult Result;
	if (!HasAuthority() || bHarvested || DropCount <= 0)
	{
		return Result;
	}

	Result = AwardFn(DropCount);
	if (Result.AddedToInventory <= 0 && !Result.bSpawnedCrate)
	{
		return Result;
	}

	MarkHarvestedAndDestroy(true, HarvestingCharacter);
	return Result;
}

bool AMWMistletoeFoliage::IsUseable_Implementation() const
{
	return !bHarvested;
}

void AMWMistletoeFoliage::StartIsLookedAt_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	if (bHarvested || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UFGOutlineComponent* Outline = byCharacter ? byCharacter->GetOutline() : nullptr;
	if (!Outline)
	{
		Outline = UFGOutlineComponent::Get(GetWorld());
	}

	if (Outline)
	{
		Outline->ShowOutline(this, EOutlineColor::OC_USABLE);
	}
}

void AMWMistletoeFoliage::StopIsLookedAt_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UFGOutlineComponent* Outline = byCharacter ? byCharacter->GetOutline() : nullptr;
	if (!Outline)
	{
		Outline = UFGOutlineComponent::Get(GetWorld());
	}

	if (Outline)
	{
		Outline->HideOutline(this);
	}
}

FText AMWMistletoeFoliage::GetLookAtDecription_Implementation(
	AFGCharacterPlayer* byCharacter,
	const FUseState& state) const
{
	if (state.GetState() == UFGUseState_FullInventory::StaticClass())
	{
		return NSLOCTEXT("MistletoeWreath", "Foliage_InventoryFull", "Inventory Full");
	}

	return NSLOCTEXT("MistletoeWreath", "Foliage_PickUpMistletoe", "Pick up Mistletoe");
}

bool AMWMistletoeFoliage::IsChainsawable_Implementation()
{
	return !bHarvested;
}

UStaticMeshComponent* AMWMistletoeFoliage::GetMeshComponent_Implementation()
{
	return MeshComponent;
}

FInventoryStack AMWMistletoeFoliage::GetActorChainsawReturn_Implementation()
{
	if (bHarvested)
	{
		return FInventoryStack();
	}

	return FInventoryStack(GetOrRollChainsawDropCount(), GetDropItemClass());
}

int32 AMWMistletoeFoliage::RollDropCount()
{
	return FMath::RandRange(MinDropCount, MaxDropCount);
}

TSubclassOf<UFGItemDescriptor> AMWMistletoeFoliage::GetDropItemClass()
{
	return MWContentClasses::GetSprigDescriptor();
}

bool AMWMistletoeFoliage::ShouldDestroyFromDamage(bool bIsRadialDamage, bool bDamagesDestructible)
{
	return bIsRadialDamage || bDamagesDestructible;
}

void AMWMistletoeFoliage::MarkHarvested()
{
	if (bHarvested)
	{
		return;
	}

	bHarvested = true;
	ApplyHarvestedState();
}

void AMWMistletoeFoliage::BindToSlot(AMWMistletoeSpawnSubsystem* InOwner, uint32 InTreeLocationHash, int32 InSlotIndex)
{
	// A clump is bound once, right after it is spawned; rebinding would silently drop a pending report.
	ensure(SlotState == EMWMistletoeSlotState::Unbound);
	SlotOwner = InOwner;
	SourceTreeLocationHash = InTreeLocationHash;
	SourceSlotIndex = InSlotIndex;
	SlotState = EMWMistletoeSlotState::Bound;
}

void AMWMistletoeFoliage::Despawn()
{
	if (SlotState == EMWMistletoeSlotState::Bound)
	{
		SlotState = EMWMistletoeSlotState::Despawning;
	}

	Destroy();
}

int32 AMWMistletoeFoliage::GetOrRollChainsawDropCount()
{
	if (CachedChainsawDropCount <= 0)
	{
		CachedChainsawDropCount = RollDropCount();
	}

	return CachedChainsawDropCount;
}

int32 AMWMistletoeFoliage::ConsumeForTreeRemoval(bool bChainsaw)
{
	if (!HasAuthority())
	{
		return 0;
	}

	const int32 Drops = (bChainsaw && !bHarvested) ? GetOrRollChainsawDropCount() : 0;

	// The owner persists the slot itself while removing the tree; prevent a second report from MarkHarvestedAndDestroy/EndPlay.
	if (SlotState == EMWMistletoeSlotState::Bound)
	{
		SlotState = EMWMistletoeSlotState::Reported;
	}
	MarkHarvestedAndDestroy(false, nullptr);
	return Drops;
}

void AMWMistletoeFoliage::NotifySpawnSubsystemHarvested()
{
	if (!HasAuthority() || SlotState != EMWMistletoeSlotState::Bound)
	{
		return;
	}

	SlotState = EMWMistletoeSlotState::Reported;

	if (AMWMistletoeSpawnSubsystem* OwnerSubsystem = SlotOwner.Get())
	{
		OwnerSubsystem->NotifyMistletoeSlotHarvested(SourceTreeLocationHash, SourceSlotIndex, this);
	}
}

void AMWMistletoeFoliage::OnRep_Harvested()
{
	if (bHarvested)
	{
		ApplyHarvestedState();
	}
}

void AMWMistletoeFoliage::HandleVehicleOverlapBegin(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority() || bHarvested || !OtherActor)
	{
		return;
	}

	if (Cast<AFGVehicle>(OtherActor) != nullptr)
	{
		MarkHarvestedAndDestroy(false, nullptr);
	}
}

void AMWMistletoeFoliage::Multicast_PlayHarvestEffects_Implementation(AFGCharacterPlayer* HarvestingCharacter)
{
	ApplyHarvestedState();

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (HarvestSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HarvestSound, GetActorLocation());
	}

	OnHarvestEffectsPlayed(HarvestingCharacter);
}

void AMWMistletoeFoliage::ApplyHarvestedState()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (UFGOutlineComponent* Outline = UFGOutlineComponent::Get(GetWorld()))
		{
			Outline->HideOutline(this);
		}
	}

	if (MeshComponent)
	{
		MeshComponent->SetVisibility(false, true);
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (VehicleOverlapSphere)
	{
		VehicleOverlapSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		VehicleOverlapSphere->SetGenerateOverlapEvents(false);
	}
}

void AMWMistletoeFoliage::MarkHarvestedAndDestroy(
	bool bPlayPickupEffects,
	AFGCharacterPlayer* HarvestingCharacter)
{
	if (!HasAuthority() || bHarvested)
	{
		return;
	}

	MarkHarvested();
	NotifySpawnSubsystemHarvested();

	if (bPlayPickupEffects)
	{
		if (HarvestingCharacter)
		{
			HarvestingCharacter->OnPickUpItem();
		}

		Multicast_PlayHarvestEffects(HarvestingCharacter);
	}

	// Defer destruction briefly so the NetMulticast RPC and replicated state flush to all clients.
	if (GetWorld())
	{
		SetLifeSpan(0.25f);
	}
}
