#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Commands/MWConsoleCommands.h"
#include "HAL/IConsoleManager.h"
#include "MWGameInstanceModule.h"
#include "Network/MWRemoteCallObject.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSpawnTransformCalculationTest,
	"MistletoeWreath.Commands.SpawnMistletoe.ComputeSpawnTransform",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSpawnTransformCalculationTest::RunTest(const FString& Parameters)
{
	// 1. Hit on flat ground -> spawns at HitLocation with +Z aligned to (0, 0, 1)
	{
		const FTransform Result = FMWConsoleCommands::ComputeSpawnTransform(
			FVector(0.0f, 0.0f, 180.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			true,
			FVector(1000.0f, 200.0f, 50.0f),
			FVector(0.0f, 0.0f, 1.0f));

		TestTrue(
			TEXT("Flat ground hit should spawn at exact HitLocation"),
			Result.GetLocation().Equals(FVector(1000.0f, 200.0f, 50.0f), 0.01f));
		TestTrue(
			TEXT("Flat ground hit should align local +Z with world up"),
			Result.GetUnitAxis(EAxis::Z).Equals(FVector(0.0f, 0.0f, 1.0f), 0.01f));
		TestFalse(TEXT("Flat ground hit transform must not contain NaN"), Result.ContainsNaN());
	}

	// 2. Hit on vertical wall looking directly opposite normal (parallel vector guard)
	{
		const FTransform Result = FMWConsoleCommands::ComputeSpawnTransform(
			FVector(800.0f, 0.0f, 150.0f),
			FRotator(0.0f, 180.0f, 0.0f),
			true,
			FVector(500.0f, 0.0f, 150.0f),
			FVector(1.0f, 0.0f, 0.0f));

		TestTrue(
			TEXT("Vertical wall hit should spawn at exact HitLocation"),
			Result.GetLocation().Equals(FVector(500.0f, 0.0f, 150.0f), 0.01f));
		TestTrue(
			TEXT("Vertical wall hit should align local +Z with wall normal (+X)"),
			Result.GetUnitAxis(EAxis::Z).Equals(FVector(1.0f, 0.0f, 0.0f), 0.01f));
		TestFalse(TEXT("Vertical wall hit transform must not contain NaN"), Result.ContainsNaN());
	}

	// 3. Hit with degenerate zero normal falls back to world up
	{
		const FTransform Result = FMWConsoleCommands::ComputeSpawnTransform(
			FVector::ZeroVector,
			FRotator(-90.0f, 0.0f, 0.0f),
			true,
			FVector(10.0f, 20.0f, 30.0f),
			FVector::ZeroVector);

		TestTrue(
			TEXT("Zero-normal hit should still spawn at HitLocation"),
			Result.GetLocation().Equals(FVector(10.0f, 20.0f, 30.0f), 0.01f));
		TestTrue(
			TEXT("Zero-normal hit should fall back to world +Z"),
			Result.GetUnitAxis(EAxis::Z).Equals(FVector(0.0f, 0.0f, 1.0f), 0.01f));
		TestFalse(TEXT("Zero-normal hit transform must not contain NaN"), Result.ContainsNaN());
	}

	// 4. No-hit fallback -> spawns FallbackDistance ahead of camera, upright with camera yaw
	{
		const FTransform Result = FMWConsoleCommands::ComputeSpawnTransform(
			FVector(100.0f, 200.0f, 300.0f),
			FRotator(0.0f, 90.0f, 0.0f),
			false,
			FVector::ZeroVector,
			FVector::ZeroVector,
			300.0f);

		TestTrue(
			TEXT("No-hit fallback should spawn 300cm in front of camera along +Y"),
			Result.GetLocation().Equals(FVector(100.0f, 500.0f, 300.0f), 0.01f));
		TestTrue(
			TEXT("No-hit fallback should keep actor upright (+Z = world up)"),
			Result.GetUnitAxis(EAxis::Z).Equals(FVector(0.0f, 0.0f, 1.0f), 0.01f));
		TestEqual(
			TEXT("No-hit fallback should preserve camera yaw"),
			static_cast<int32>(FMath::RoundToInt(Result.GetRotation().Rotator().Yaw)),
			90);
		TestFalse(TEXT("No-hit fallback transform must not contain NaN"), Result.ContainsNaN());
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWRemoteCallObjectRegistrationTest,
	"MistletoeWreath.Commands.SpawnMistletoe.RCORegistration",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWRemoteCallObjectRegistrationTest::RunTest(const FString& Parameters)
{
	const UMWRemoteCallObject* RcoCDO = GetDefault<UMWRemoteCallObject>();
	if (!TestNotNull(TEXT("UMWRemoteCallObject CDO should exist"), RcoCDO))
	{
		return false;
	}

	TestTrue(
		TEXT("UMWRemoteCallObject must inherit from UFGRemoteCallObject"),
		UMWRemoteCallObject::StaticClass()->IsChildOf(UFGRemoteCallObject::StaticClass()));
	// IsSupportedForNetworking() is not asserted here: in the editor project it is a generated FactoryGame stub
	// that always returns false. The UFGRemoteCallObject inheritance check above covers the registration contract.

	const UFunction* ServerSpawnFunc = UMWRemoteCallObject::StaticClass()->FindFunctionByName(
		GET_FUNCTION_NAME_CHECKED(UMWRemoteCallObject, Server_SpawnMistletoe));
	if (TestNotNull(TEXT("Server_SpawnMistletoe UFunction should exist"), ServerSpawnFunc))
	{
		TestTrue(
			TEXT("Server_SpawnMistletoe must be a Server RPC"),
			ServerSpawnFunc->HasAllFunctionFlags(FUNC_Net | FUNC_NetServer));
		TestTrue(
			TEXT("Server_SpawnMistletoe must be Reliable"),
			ServerSpawnFunc->HasAnyFunctionFlags(FUNC_NetReliable));
		TestTrue(
			TEXT("Server_SpawnMistletoe must have WithValidation"),
			ServerSpawnFunc->HasAnyFunctionFlags(FUNC_NetValidate));
	}

	const UMWGameInstanceModule* ModuleCDO = GetDefault<UMWGameInstanceModule>();
	if (TestNotNull(TEXT("UMWGameInstanceModule CDO should exist"), ModuleCDO))
	{
		TestTrue(
			TEXT("UMWGameInstanceModule must register UMWRemoteCallObject in RemoteCallObjects"),
			ModuleCDO->RemoteCallObjects.Contains(UMWRemoteCallObject::StaticClass()));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWConsoleCommandRegistrationTest,
	"MistletoeWreath.Commands.SpawnMistletoe.ConsoleCommandRegistration",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWConsoleCommandRegistrationTest::RunTest(const FString& Parameters)
{
	IConsoleObject* PrimaryCmdObj = IConsoleManager::Get().FindConsoleObject(TEXT("SpawnMistletoe"));
	if (TestNotNull(TEXT("SpawnMistletoe console object should be registered"), PrimaryCmdObj))
	{
		TestNotNull(TEXT("SpawnMistletoe should be an executable console command"), PrimaryCmdObj->AsCommand());
	}

	IConsoleObject* AliasCmdObj = IConsoleManager::Get().FindConsoleObject(TEXT("Mistletoe.Spawn"));
	TestNull(TEXT("Mistletoe.Spawn redundant alias should not be registered"), AliasCmdObj);

	IConsoleObject* DebugCmdObj = IConsoleManager::Get().FindConsoleObject(TEXT("Mistletoe.Debug"));
	if (TestNotNull(TEXT("Mistletoe.Debug console object should be registered"), DebugCmdObj))
	{
		TestNotNull(TEXT("Mistletoe.Debug should be an executable console command"), DebugCmdObj->AsCommand());
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWCheatCommandGatingTest,
	"MistletoeWreath.Commands.CheatGating",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWCheatCommandGatingTest::RunTest(const FString& Parameters)
{
#if !UE_BUILD_SHIPPING
	// In non-Shipping (Editor/Dev) builds cheat/debug commands are always allowed, even without a world or PlayerController.
	TestTrue(
		TEXT("Non-Shipping (Editor/Dev) build -> allowed even with null world/controller"),
		FMWConsoleCommands::AreCheatCommandsAllowed(nullptr, nullptr));
#else
	TestFalse(
		TEXT("Shipping build without world/controller -> blocked unless -MistletoeDebug is set"),
		FMWConsoleCommands::AreCheatCommandsAllowed(nullptr, nullptr));
#endif

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
