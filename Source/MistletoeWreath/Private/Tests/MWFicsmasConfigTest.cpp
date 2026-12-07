#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Config/MWConfigLibrary.h"
#include "FGEventSubsystem.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "MWGameInstanceModule.h"
#include "MWTestContentAssets.h"
#include "MWTestReflectionHelpers.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWFicsmasRelevantEventsTest,
	"MistletoeWreath.Config.FicsmasRelevantEvents",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWFicsmasRelevantEventsTest::RunTest(const FString& Parameters)
{
	const UMWGameInstanceModule* ModuleCDO = GetDefault<UMWGameInstanceModule>();
	if (TestNotNull(TEXT("UMWGameInstanceModule CDO should exist"), ModuleCDO))
	{
		TestTrue(TEXT("UMWGameInstanceModule should be marked as root module"), ModuleCDO->bRootModule);
		TestEqual(TEXT("Holiday-only mod should not register year-round override ModConfigurations"), ModuleCDO->ModConfigurations.Num(), 0);
	}

	TArray<TSubclassOf<UFGRecipe>> Recipes;
	for (const TCHAR* Name : { TEXT("Recipe_MistletoeWreath"), TEXT("Recipe_Build_MistletoeWreath"), TEXT("Recipe_MistletoeBouquet"), TEXT("Recipe_Build_MistletoeBouquet") })
	{
		if (UClass* RecipeClass = MWTestContent::LoadContentClass(*this, TEXT("Recipes"), Name, UFGRecipe::StaticClass()))
		{
			Recipes.Add(RecipeClass);
		}
	}

	for (const TSubclassOf<UFGRecipe>& RecipeClass : Recipes)
	{
		TArray<EEvents> Events;
		if (!MWTestReflection::ReadCDOField(*this, RecipeClass, TEXT("mRelevantEvents"), Events))
		{
			continue;
		}
		TestEqual(
			FString::Printf(TEXT("Recipe %s should have exactly 1 relevant event"), *GetNameSafe(RecipeClass)),
			Events.Num(),
			1);
		TestTrue(
			FString::Printf(TEXT("Recipe %s must be gated on EEvents::EV_Christmas"), *GetNameSafe(RecipeClass)),
			Events.Contains(EEvents::EV_Christmas));
	}

	TArray<TSubclassOf<UFGSchematic>> Schematics;
	for (const TCHAR* Name : { TEXT("Schematic_MistletoeWreath"), TEXT("Schematic_MistletoeBouquet") })
	{
		if (UClass* SchematicClass = MWTestContent::LoadContentClass(*this, TEXT("Schematics"), Name, UFGSchematic::StaticClass()))
		{
			Schematics.Add(SchematicClass);
		}
	}

	for (const TSubclassOf<UFGSchematic>& SchematicClass : Schematics)
	{
		TArray<EEvents> Events;
		if (!MWTestReflection::ReadCDOField(*this, SchematicClass, TEXT("mRelevantEvents"), Events))
		{
			continue;
		}
		TestEqual(
			FString::Printf(TEXT("Schematic %s should have exactly 1 relevant event"), *GetNameSafe(SchematicClass)),
			Events.Num(),
			1);
		TestTrue(
			FString::Printf(TEXT("Schematic %s must be gated on EEvents::EV_Christmas"), *GetNameSafe(SchematicClass)),
			Events.Contains(EEvents::EV_Christmas));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWConfigLibraryNullWorldTest,
	"MistletoeWreath.Config.NullWorldContext",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWConfigLibraryNullWorldTest::RunTest(const FString& Parameters)
{
	TestFalse(
		TEXT("IsFicsmasEventActive(nullptr) should return false"),
		UMWConfigLibrary::IsFicsmasEventActive(nullptr));

	const UObject* NonWorldContext = GetDefault<UMWConfigLibrary>();
	TestFalse(
		TEXT("IsFicsmasEventActive on CDO without world should return false"),
		UMWConfigLibrary::IsFicsmasEventActive(NonWorldContext));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
