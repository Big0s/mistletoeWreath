#pragma once

#include "CoreMinimal.h"

class APlayerController;
class UWorld;

/**
 * UE console commands for Mistletoe Wreath (SpawnMistletoe / Mistletoe.Debug).
 * All commands are treated as cheat/debug tools and require Cheat Mode, Advanced Game Settings,
 * a non-Shipping build, or the -MistletoeDebug command-line flag.
 */
struct MISTLETOEWREATH_API FMWConsoleCommands
{
	static constexpr float DefaultTraceDistance = 2500.0f;
	static constexpr float DefaultFallbackDistance = 300.0f;
	static constexpr const TCHAR* DebugCommandLineFlag = TEXT("MistletoeDebug");

	/**
	 * Runtime check of whether cheat/debug commands are allowed in the given world/controller context.
	 * Returns true in non-Shipping builds, when -MistletoeDebug is passed on the command line,
	 * when the player has an active CheatManager (EnableCheats), or when Advanced Game Settings
	 * (Creative Mode) is enabled in the session.
	 */
	static bool AreCheatCommandsAllowed(const UWorld* World, const APlayerController* PlayerController = nullptr);

	/**
	 * Computes the world spawn transform for a mistletoe clump based on camera pose
	 * and optional line-trace hit result.
	 *
	 * - When bHit is true: spawns at HitLocation with local +Z aligned to HitNormal
	 *   (falling back to world +Z if HitNormal is nearly zero).
	 * - When bHit is false: spawns at CameraLocation + CameraRotation.Vector() * FallbackDistance
	 *   with an upright rotation matching CameraRotation.Yaw.
	 */
	static FTransform ComputeSpawnTransform(
		const FVector& CameraLocation,
		const FRotator& CameraRotation,
		bool bHit,
		const FVector& HitLocation,
		const FVector& HitNormal,
		float FallbackDistance = DefaultFallbackDistance);

	/** Executes the SpawnMistletoe console command in the given world. */
	static void HandleSpawnMistletoeCommand(const TArray<FString>& Args, UWorld* World);

	/** Executes the Mistletoe.Debug console command in the given world. */
	static void HandleDebugMistletoeCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar);

	/** Executes the Mistletoe.UnlockScanner console command (host only) in the given world. */
	static void HandleUnlockScannerCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar);
};
