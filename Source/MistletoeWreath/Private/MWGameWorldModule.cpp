#include "MWGameWorldModule.h"

#include "Engine/DataTable.h"
#include "FGSchematic.h"
#include "MWContentClasses.h"
#include "MistletoeWreath.h"
#include "Subsystems/MWMistletoeSpawnSubsystem.h"
#include "TimerManager.h"
#include "Unlocks/MWScannerUnlock.h"

UMWGameWorldModule::UMWGameWorldModule()
{
	bRootModule = true;
	// Soft reference only: nothing is loaded from the class default object constructor.
	mResourceSinkItemPointsTable = TSoftObjectPtr<UDataTable>(MWContentClasses::GetSinkPointsTablePath());
	ModSubsystems.Add(AMWMistletoeSpawnSubsystem::StaticClass());
}

void UMWGameWorldModule::ResolveContentClasses()
{
	for (const TSubclassOf<UFGSchematic>& Schematic : { MWContentClasses::GetWreathSchematic(), MWContentClasses::GetBouquetSchematic() })
	{
		if (Schematic)
		{
			mSchematics.AddUnique(Schematic);
		}
		else
		{
			UE_LOG(LogMistletoeWreath, Error, TEXT("Failed to load a Blueprint schematic (see MWContentClasses and the preceding warning for its asset path)"));
		}
	}
}

void UMWGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// The schematic Blueprints live in the mod pak, so they are loaded here, before SML registers mSchematics.
	if (Phase == ELifecyclePhase::CONSTRUCTION)
	{
		ResolveContentClasses();

		// The Mistletoe object scanner entry is appended at runtime to the vanilla Research_XMas_1 unlocks.
		// Runs on server and clients; idempotent across world reloads (the class default object lives in the process).
		mPatchedFicsmasResearch = MWContentClasses::GetFicsmasResearchSchematic();
		MWScannerUnlock::PatchFicsmasResearch();
	}

	// Saves where Research_XMas_1 was researched before the entry existed: unlock it once on the server.
	// Deferred by a tick so the loaded save state (purchased schematics, unlocked scannables) is in place.
	if (Phase == ELifecyclePhase::POST_INITIALIZATION)
	{
		UWorld* World = GetWorld();
		if (World && World->GetNetMode() != NM_Client)
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(World, [WeakWorld = TWeakObjectPtr<UWorld>(World)]()
			{
				MWScannerUnlock::EnsureUnlockedIfResearchPurchased(WeakWorld.Get());
			}));
		}
	}

	Super::DispatchLifecycleEvent(Phase);
}
