#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"

/** RAII helper creating a minimal game world for tests that need actors with a valid UWorld (e.g. ProcessEvent). */
struct FMWScopedTestWorld
{
	UWorld* World = nullptr;
	bool bHasWorldContext = false;

	FMWScopedTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
	}

	/**
	 * Marks actors as initialized. AActor::ProcessEvent (and therefore every Execute_* interface call)
	 * is dropped until UWorld::AreActorsInitialized() is true.
	 */
	void InitializeActors()
	{
		if (World && !World->AreActorsInitialized())
		{
			World->InitializeActorsForPlay(FURL());
		}
	}

	/**
	 * Registers a world context so AActor::Destroy works (UWorld::DestroyActor rejects worlds without one) and
	 * EndPlay(Destroyed) runs for actors that began play.
	 */
	void AddWorldContext()
	{
		if (World && GEngine && !bHasWorldContext)
		{
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			bHasWorldContext = true;
		}
	}

	~FMWScopedTestWorld()
	{
		if (World)
		{
			if (bHasWorldContext && GEngine)
			{
				GEngine->DestroyWorldContext(World);
			}
			World->DestroyWorld(false);
			if (World->IsRooted())
			{
				World->RemoveFromRoot();
			}
			World = nullptr;
		}
	}
};

#endif // WITH_DEV_AUTOMATION_TESTS
