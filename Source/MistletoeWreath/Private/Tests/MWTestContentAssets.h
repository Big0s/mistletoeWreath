#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"

/**
 * Test-only loaders for the Blueprint content assets under /MistletoeWreath/.
 * Tests must not depend on C++ content classes; they load the generated BP classes and read CDO fields.
 */
namespace MWTestContent
{
	inline FString ClassPath(const TCHAR* Folder, const TCHAR* Name)
	{
		return FString::Printf(TEXT("/MistletoeWreath/%s/%s.%s_C"), Folder, Name, Name);
	}

	/** Loads <Folder>/<Name>_C. Reports a test error (and returns null) when it is missing or not a child of RequiredParent. */
	inline UClass* LoadContentClass(FAutomationTestBase& Test, const TCHAR* Folder, const TCHAR* Name, const UClass* RequiredParent = nullptr)
	{
		const FString Path = ClassPath(Folder, Name);
		UClass* Class = LoadClass<UObject>(nullptr, *Path);
		if (!Class)
		{
			Test.AddError(FString::Printf(TEXT("Blueprint asset is missing or failed to load: %s"), *Path));
			return nullptr;
		}
		if (RequiredParent && !Class->IsChildOf(RequiredParent))
		{
			Test.AddError(FString::Printf(TEXT("%s is not a child of %s"), *Path, *RequiredParent->GetName()));
			return nullptr;
		}
		return Class;
	}

	inline UClass* Sprig(FAutomationTestBase& Test)   { return LoadContentClass(Test, TEXT("Descriptors"), TEXT("Desc_MistletoeSprig")); }
	inline UClass* Wreath(FAutomationTestBase& Test)  { return LoadContentClass(Test, TEXT("Descriptors"), TEXT("Desc_MistletoeWreath")); }
	inline UClass* Bouquet(FAutomationTestBase& Test) { return LoadContentClass(Test, TEXT("Descriptors"), TEXT("Desc_MistletoeBouquet")); }
}

#endif // WITH_DEV_AUTOMATION_TESTS
