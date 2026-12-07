#include "Commands/MWConsoleCommands.h"

#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Config/MWConfigLibrary.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FGGameState.h"
#include "FGPlayerController.h"
#include "Foliage/MWMistletoeFoliage.h"
#include "GameFramework/CheatManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "MistletoeWreath.h"
#include "Network/MWRemoteCallObject.h"
#include "Subsystems/MWMistletoeSpawnSubsystem.h"
#include "Unlocks/MWScannerUnlock.h"

bool FMWConsoleCommands::AreCheatCommandsAllowed(const UWorld* World, const APlayerController* PlayerController)
{
#if !UE_BUILD_SHIPPING
	return true;
#else
	if (FParse::Param(FCommandLine::Get(), DebugCommandLineFlag))
	{
		return true;
	}

	if (PlayerController != nullptr && PlayerController->CheatManager != nullptr)
	{
		return true;
	}

	const AFGGameState* GameState = World ? World->GetGameState<AFGGameState>() : nullptr;
	return GameState != nullptr && GameState->IsCreativeModeEnabled();
#endif
}

FTransform FMWConsoleCommands::ComputeSpawnTransform(
	const FVector& CameraLocation,
	const FRotator& CameraRotation,
	bool bHit,
	const FVector& HitLocation,
	const FVector& HitNormal,
	float FallbackDistance)
{
	if (bHit)
	{
		const FVector SafeNormal = HitNormal.IsNearlyZero() ? FVector::UpVector : HitNormal.GetSafeNormal();
		FVector ReferenceForward = CameraRotation.Vector();
		if (FMath::Abs(FVector::DotProduct(SafeNormal, ReferenceForward)) > 0.99f)
		{
			ReferenceForward = (FMath::Abs(SafeNormal.Z) > 0.99f) ? FVector::ForwardVector : FVector::UpVector;
		}

		const FQuat SpawnRotation = FRotationMatrix::MakeFromZX(SafeNormal, ReferenceForward).ToQuat();
		return FTransform(SpawnRotation, HitLocation);
	}

	const FVector SpawnLocation = CameraLocation + CameraRotation.Vector() * FallbackDistance;
	const FRotator UprightRotation(0.0f, CameraRotation.Yaw, 0.0f);
	return FTransform(UprightRotation, SpawnLocation);
}

void FMWConsoleCommands::HandleSpawnMistletoeCommand(const TArray<FString>& Args, UWorld* World)
{
	if (!World)
	{
		UE_LOG(LogMistletoeWreath, Warning, TEXT("SpawnMistletoe: No active UWorld."));
		return;
	}

	APlayerController* BasePC = World->GetFirstPlayerController();
	if (!BasePC)
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("SpawnMistletoe: No local PlayerController found in world %s."),
			*World->GetName());
		return;
	}

	if (!AreCheatCommandsAllowed(World, BasePC))
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("SpawnMistletoe: Disabled in normal gameplay. Enable Cheat Mode (EnableCheats / Advanced Game Settings) or launch with -MistletoeDebug."));
		return;
	}

	FVector CameraLocation = FVector::ZeroVector;
	FRotator CameraRotation = FRotator::ZeroRotator;
	BasePC->GetPlayerViewPoint(CameraLocation, CameraRotation);

	const FVector TraceEnd = CameraLocation + CameraRotation.Vector() * DefaultTraceDistance;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SpawnMistletoeTrace), false);
	if (const APawn* Pawn = BasePC->GetPawn())
	{
		QueryParams.AddIgnoredActor(Pawn);
	}

	FHitResult HitResult;
	const bool bHit = World->LineTraceSingleByChannel(
		HitResult,
		CameraLocation,
		TraceEnd,
		ECC_Visibility,
		QueryParams);

	const FTransform SpawnTransform = ComputeSpawnTransform(
		CameraLocation,
		CameraRotation,
		bHit,
		HitResult.ImpactPoint,
		HitResult.ImpactNormal,
		DefaultFallbackDistance);

	const FVector SpawnLocation = SpawnTransform.GetLocation();
	const FRotator SpawnRotation = SpawnTransform.GetRotation().Rotator();

	if (World->GetNetMode() != NM_Client)
	{
		UMWRemoteCallObject::SpawnMistletoeOnServer(World, SpawnLocation, SpawnRotation);
		return;
	}

	AFGPlayerController* FGPlayerController = Cast<AFGPlayerController>(BasePC);
	if (!FGPlayerController)
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("SpawnMistletoe: Local PlayerController is not an AFGPlayerController; cannot request server spawn."));
		return;
	}

	UMWRemoteCallObject* RemoteCallObject = FGPlayerController->GetRemoteCallObjectOfClass<UMWRemoteCallObject>();
	if (!RemoteCallObject)
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("SpawnMistletoe: UMWRemoteCallObject is unavailable on client. Ensure the server has MistletoeWreath loaded."));
		return;
	}

	RemoteCallObject->Server_SpawnMistletoe(SpawnLocation, SpawnRotation);
	UE_LOG(
		LogMistletoeWreath,
		Log,
		TEXT("SpawnMistletoe: Requested server spawn at %s."),
		*SpawnLocation.ToCompactString());
}

void FMWConsoleCommands::HandleDebugMistletoeCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
{
	auto LogLine = [&Ar](const FString& Line)
	{
		Ar.Logf(TEXT("%s"), *Line);
		UE_LOG(LogMistletoeWreath, Display, TEXT("%s"), *Line);
	};

	if (!World)
	{
		LogLine(TEXT("Mistletoe.Debug: No active UWorld."));
		return;
	}

	if (!AreCheatCommandsAllowed(World, World->GetFirstPlayerController()))
	{
		LogLine(TEXT("Mistletoe.Debug: Disabled in normal gameplay. Enable Cheat Mode (EnableCheats / Advanced Game Settings) or launch with -MistletoeDebug."));
		return;
	}

	const bool bCanSpawnNow = UMWConfigLibrary::IsFicsmasEventActive(World);
	const AMWMistletoeSpawnSubsystem* SpawnSubsystem = AMWMistletoeSpawnSubsystem::Get(World);

	FMWSpawnStats Stats;
	Stats.ActiveMistletoes = -1;
	Stats.ActiveTrees = -1;
	Stats.EligibleTrees = -1;
	Stats.TotalSpawned = -1;
	Stats.CollectedSlots = -1;
	if (SpawnSubsystem)
	{
		Stats = SpawnSubsystem->GetStats();
	}
	const int32 ActiveClumps = Stats.ActiveMistletoes;
	const int32 ActiveTrees = Stats.ActiveTrees;
	const int32 EligibleTrees = Stats.EligibleTrees;
	const int32 SpawnedTotal = Stats.TotalSpawned;
	const int32 HarvestedSlots = Stats.CollectedSlots;

	TArray<AMWMistletoeFoliage*> WorldMistletoes;
	for (TActorIterator<AMWMistletoeFoliage> It(World); It; ++It)
	{
		if (AMWMistletoeFoliage* Mistletoe = *It; IsValid(Mistletoe))
		{
			WorldMistletoes.Add(Mistletoe);
		}
	}

	int32 HarvestedActors = 0;
	for (const AMWMistletoeFoliage* Mistletoe : WorldMistletoes)
	{
		if (Mistletoe->IsHarvested())
		{
			++HarvestedActors;
		}
	}

	LogLine(FString::Printf(
		TEXT("Mistletoe.Debug: CanSpawnMistletoeNow=%s, Subsystem=%s, EligibleTrees=%d, SpawnedTotal=%d, ActiveClumps=%d, ActiveTrees=%d, HarvestedSlots=%d, WorldMistletoeActors=%d, HarvestedActors=%d, ScannerEntryUnlocked=%s"),
		bCanSpawnNow ? TEXT("true") : TEXT("false"),
		SpawnSubsystem ? TEXT("valid") : TEXT("null"),
		EligibleTrees,
		SpawnedTotal,
		ActiveClumps,
		ActiveTrees,
		HarvestedSlots,
		WorldMistletoes.Num(),
		HarvestedActors,
		MWScannerUnlock::IsScannerEntryUnlocked(World) ? TEXT("true") : TEXT("false")));

	if (WorldMistletoes.IsEmpty())
	{
		LogLine(TEXT("Mistletoe.Debug: No AMWMistletoeFoliage actors found in world."));
		return;
	}

	FVector PlayerLocation = FVector::ZeroVector;
	if (APlayerController* BasePC = World->GetFirstPlayerController())
	{
		if (const APawn* Pawn = BasePC->GetPawn())
		{
			PlayerLocation = Pawn->GetActorLocation();
		}
		else
		{
			FRotator DummyRot;
			BasePC->GetPlayerViewPoint(PlayerLocation, DummyRot);
		}
	}

	WorldMistletoes.Sort([&PlayerLocation](const AMWMistletoeFoliage& A, const AMWMistletoeFoliage& B)
	{
		return FVector::DistSquared(PlayerLocation, A.GetActorLocation())
			< FVector::DistSquared(PlayerLocation, B.GetActorLocation());
	});

	int32 RequestedCount = 5;
	if (Args.Num() > 0)
	{
		if (Args[0].Equals(TEXT("all"), ESearchCase::IgnoreCase))
		{
			RequestedCount = WorldMistletoes.Num();
		}
		else
		{
			const int32 ParsedCount = FCString::Atoi(*Args[0]);
			if (ParsedCount > 0)
			{
				RequestedCount = ParsedCount;
			}
		}
	}

	const int32 NumToShow = FMath::Clamp(RequestedCount, 1, WorldMistletoes.Num());
	LogLine(FString::Printf(
		TEXT("Mistletoe.Debug: Nearest %d mistletoe clumps from player (%.0f, %.0f, %.0f):"),
		NumToShow,
		PlayerLocation.X,
		PlayerLocation.Y,
		PlayerLocation.Z));

	// Use ULineBatchComponent directly so debug lines/spheres render in Shipping builds too
	// (DrawDebugLine/DrawDebugSphere are compiled out when ENABLE_DRAW_DEBUG == 0).
	ULineBatchComponent* LineBatcher = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
	const FVector LineOrigin = PlayerLocation + FVector(0.0, 0.0, -30.0);
	constexpr float DebugLifeTime = 20.0f;

	for (int32 Index = 0; Index < NumToShow; ++Index)
	{
		AMWMistletoeFoliage* Clump = WorldMistletoes[Index];
		const FVector ClumpLoc = Clump->GetActorLocation();
		const double DistMeters = FVector::Dist(PlayerLocation, ClumpLoc) / 100.0;
		const double DeltaZMeters = (ClumpLoc.Z - PlayerLocation.Z) / 100.0;

		LogLine(FString::Printf(
			TEXT("  #%d: dist=%.1fm, pos=(%.0f, %.0f, %.0f), dZ=%+.1fm, harvested=%s"),
			Index + 1,
			DistMeters,
			ClumpLoc.X,
			ClumpLoc.Y,
			ClumpLoc.Z,
			DeltaZMeters,
			Clump->IsHarvested() ? TEXT("true") : TEXT("false")));

		if (LineBatcher)
		{
			const FLinearColor Color = (Index == 0) ? FLinearColor::Green : FLinearColor(1.0f, 0.2f, 0.1f, 1.0f);
			const float Thickness = (Index == 0) ? 5.0f : 2.5f;
			LineBatcher->DrawSphere(ClumpLoc, 150.0f, 12, Color, DebugLifeTime, SDPG_World, Thickness);
			LineBatcher->DrawLine(LineOrigin, ClumpLoc, Color, SDPG_World, Thickness, DebugLifeTime);
		}
	}
}

void FMWConsoleCommands::HandleUnlockScannerCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
{
	auto LogLine = [&Ar](const FString& Line)
	{
		Ar.Logf(TEXT("%s"), *Line);
		UE_LOG(LogMistletoeWreath, Display, TEXT("%s"), *Line);
	};

	if (!World)
	{
		LogLine(TEXT("Mistletoe.UnlockScanner: No active UWorld."));
		return;
	}

	if (!AreCheatCommandsAllowed(World, World->GetFirstPlayerController()))
	{
		LogLine(TEXT("Mistletoe.UnlockScanner: Disabled in normal gameplay. Enable Cheat Mode (EnableCheats / Advanced Game Settings) or launch with -MistletoeDebug."));
		return;
	}

	if (World->GetNetMode() == NM_Client)
	{
		LogLine(TEXT("Mistletoe.UnlockScanner: Must be run on the host (server)."));
		return;
	}

	const EMWScannerUnlockResult Result = MWScannerUnlock::UnlockScannerEntry(World);
	LogLine(FString::Printf(TEXT("Mistletoe.UnlockScanner: %s"), MWScannerUnlock::LexToString(Result)));
}

static FAutoConsoleCommandWithWorldAndArgs GSpawnMistletoeCommand(
	TEXT("SpawnMistletoe"),
	TEXT("Temporarily spawns a harvestable Mistletoe clump where the player is looking (or in front of the player)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FMWConsoleCommands::HandleSpawnMistletoeCommand));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GMistletoeDebugCommand(
	TEXT("Mistletoe.Debug"),
	TEXT("Prints Mistletoe spawn subsystem diagnostics and highlights the N nearest mistletoe clumps (usage: Mistletoe.Debug [count|all], default 5)."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&FMWConsoleCommands::HandleDebugMistletoeCommand));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GMistletoeUnlockScannerCommand(
	TEXT("Mistletoe.UnlockScanner"),
	TEXT("Unlocks the Mistletoe object scanner entry directly (host only, cheat/debug)."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&FMWConsoleCommands::HandleUnlockScannerCommand));
