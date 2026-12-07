#include "MWGameInstanceModule.h"

#include "Network/MWRemoteCallObject.h"
#include "Subsystems/MWMistletoeSpawnSubsystem.h"

UMWGameInstanceModule::UMWGameInstanceModule()
{
	bRootModule = true;
	RemoteCallObjects.Add(UMWRemoteCallObject::StaticClass());
}

void UMWGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	Super::DispatchLifecycleEvent(Phase);

#if !WITH_EDITOR
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		AMWMistletoeSpawnSubsystem::RegisterTreeRemovalHooks();
	}
#endif
}
