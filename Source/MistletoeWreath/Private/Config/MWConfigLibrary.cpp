#include "Config/MWConfigLibrary.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FGEventSubsystem.h"

namespace
{
	UWorld* GetWorldFromContext(const UObject* WorldContext)
	{
		if (!WorldContext || !GEngine)
		{
			return nullptr;
		}

		return GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	}
}

bool UMWConfigLibrary::IsFicsmasEventActive(const UObject* WorldContext)
{
	UWorld* World = GetWorldFromContext(WorldContext);
	if (!World)
	{
		return false;
	}

	AFGEventSubsystem* EventSubsystem = AFGEventSubsystem::Get(World);
	return EventSubsystem != nullptr && EventSubsystem->IsEventActive(EEvents::EV_Christmas);
}

bool UMWConfigLibrary::TryGetFicsmasEventActive(const UObject* WorldContext, bool& bOutActive)
{
	bOutActive = false;

	UWorld* World = GetWorldFromContext(WorldContext);
	if (!World)
	{
		return false;
	}

	AFGEventSubsystem* EventSubsystem = AFGEventSubsystem::Get(World);
	if (!EventSubsystem || !EventSubsystem->HasActorBegunPlay())
	{
		return false;
	}

	bOutActive = IsFicsmasEventActive(WorldContext);
	return true;
}
