#if WITH_DEV_AUTOMATION_TESTS

#include "Equipment/FGObjectScanner.h"
#include "FGSchematic.h"
#include "FGUnlockSubsystem.h"
#include "Misc/AutomationTest.h"
#include "MWContentClasses.h"
#include "MWTestReflectionHelpers.h"
#include "Resources/FGItemDescriptor.h"
#include "Unlocks/FGUnlock.h"
#include "Unlocks/FGUnlockScannableObject.h"
#include "Unlocks/MWScannerUnlock.h"
#include "UObject/Package.h"

/**
 * Tests for the Mistletoe object scanner unlock helpers.
 * They only use transient schematics; the real Research_XMas_1 class default object is never modified.
 */

namespace MWScannerTest
{
	/** Reads UFGSchematic.mUnlocks (protected in the vanilla header) through reflection. */
	TArray<TObjectPtr<UFGUnlock>> ReadUnlocks(FAutomationTestBase& Test, const UFGSchematic* Schematic)
	{
		TArray<TObjectPtr<UFGUnlock>> Unlocks;
		MWTestReflection::ReadObjectField(Test, Schematic, TEXT("mUnlocks"), Unlocks);
		return Unlocks;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWScannerEntryTest,
	"MistletoeWreath.Scanner.Entry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWScannerEntryTest::RunTest(const FString& Parameters)
{
	const TSubclassOf<UFGItemDescriptor> Sprig = MWContentClasses::GetSprigDescriptor();
	if (!TestNotNull(TEXT("Desc_MistletoeSprig should load"), Sprig.Get()))
	{
		return false;
	}

	const FScannableObjectData Entry = MWScannerUnlock::Detail::MakeMistletoeScannerEntry(Sprig);
	TestTrue(TEXT("Entry descriptor is the sprig"), Entry.ItemDescriptor == Sprig);
	TestEqual(TEXT("Entry has exactly one allowed scanner"), Entry.ActorsAllowedToScan.Num(), 1);
	if (Entry.ActorsAllowedToScan.Num() == 1)
	{
		TestTrue(TEXT("Entry is allowed for the object scanner"), Entry.ActorsAllowedToScan[0] == AFGObjectScanner::StaticClass());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWScannerContainsDescriptorTest,
	"MistletoeWreath.Scanner.ContainsDescriptor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWScannerContainsDescriptorTest::RunTest(const FString& Parameters)
{
	const TSubclassOf<UFGItemDescriptor> Sprig = MWContentClasses::GetSprigDescriptor();
	const TSubclassOf<UFGItemDescriptor> Wreath = MWContentClasses::GetWreathDescriptor();
	if (!TestNotNull(TEXT("Desc_MistletoeSprig should load"), Sprig.Get())
		|| !TestNotNull(TEXT("Desc_MistletoeWreath should load"), Wreath.Get()))
	{
		return false;
	}

	TArray<FScannableObjectData> Entries;
	TestFalse(TEXT("Empty list does not contain the sprig"), MWScannerUnlock::Detail::ContainsDescriptor(Entries, Sprig));

	Entries.Add(MWScannerUnlock::Detail::MakeMistletoeScannerEntry(Wreath));
	TestFalse(TEXT("List with another descriptor does not contain the sprig"), MWScannerUnlock::Detail::ContainsDescriptor(Entries, Sprig));

	Entries.Add(MWScannerUnlock::Detail::MakeMistletoeScannerEntry(Sprig));
	TestTrue(TEXT("List with the sprig entry contains the sprig"), MWScannerUnlock::Detail::ContainsDescriptor(Entries, Sprig));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWScannerAppendIdempotentTest,
	"MistletoeWreath.Scanner.AppendIdempotent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWScannerAppendIdempotentTest::RunTest(const FString& Parameters)
{
	const TSubclassOf<UFGItemDescriptor> Sprig = MWContentClasses::GetSprigDescriptor();
	const TSubclassOf<UFGUnlockScannableObject> UnlockClass = MWContentClasses::GetUnlockScannableObjectClass();
	if (!TestNotNull(TEXT("Desc_MistletoeSprig should load"), Sprig.Get())
		|| !TestNotNull(TEXT("BP_UnlockScannableObject should load"), UnlockClass.Get()))
	{
		return false;
	}

	UFGSchematic* Schematic = NewObject<UFGSchematic>(GetTransientPackage());
	if (!TestNotNull(TEXT("Transient schematic should be created"), Schematic))
	{
		return false;
	}
	const FScannableObjectData Entry = MWScannerUnlock::Detail::MakeMistletoeScannerEntry(Sprig);

	TestFalse(TEXT("Fresh schematic has no scanner entry"), MWScannerUnlock::Detail::SchematicHasScannerEntry(Schematic, Sprig));
	const int32 UnlocksBefore = MWScannerTest::ReadUnlocks(*this, Schematic).Num();

	TestTrue(TEXT("First append adds the entry"), MWScannerUnlock::Detail::AppendScannerUnlock(Schematic, UnlockClass.Get(), Entry) == EMWScannerAppendResult::Added);
	const TArray<TObjectPtr<UFGUnlock>> UnlocksAfterFirst = MWScannerTest::ReadUnlocks(*this, Schematic);
	TestEqual(TEXT("First append adds exactly one unlock"), UnlocksAfterFirst.Num(), UnlocksBefore + 1);
	if (UnlocksAfterFirst.Num() == UnlocksBefore + 1)
	{
		const UFGUnlockScannableObject* Added = Cast<UFGUnlockScannableObject>(UnlocksAfterFirst.Last().Get());
		if (TestNotNull(TEXT("Added unlock is a scannable object unlock"), Added))
		{
			TestTrue(TEXT("Added unlock is outered to the schematic"), Added->GetOuter() == Schematic);
			TestTrue(TEXT("Added unlock lists the sprig entry"), MWScannerUnlock::Detail::ContainsDescriptor(Added->GetScannableObjectsToUnlock(), Sprig));
		}
	}
	TestTrue(TEXT("Schematic reports the scanner entry"), MWScannerUnlock::Detail::SchematicHasScannerEntry(Schematic, Sprig));

	TestTrue(TEXT("Second append is a no-op"), MWScannerUnlock::Detail::AppendScannerUnlock(Schematic, UnlockClass.Get(), Entry) == EMWScannerAppendResult::AlreadyPresent);
	TestEqual(TEXT("Second append does not add another unlock"), MWScannerTest::ReadUnlocks(*this, Schematic).Num(), UnlocksBefore + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWScannerAppendFailureTest,
	"MistletoeWreath.Scanner.AppendFailure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWScannerAppendFailureTest::RunTest(const FString& Parameters)
{
	const TSubclassOf<UFGItemDescriptor> Sprig = MWContentClasses::GetSprigDescriptor();
	const TSubclassOf<UFGUnlockScannableObject> UnlockClass = MWContentClasses::GetUnlockScannableObjectClass();
	if (!TestNotNull(TEXT("Desc_MistletoeSprig should load"), Sprig.Get())
		|| !TestNotNull(TEXT("BP_UnlockScannableObject should load"), UnlockClass.Get()))
	{
		return false;
	}
	const FScannableObjectData Entry = MWScannerUnlock::Detail::MakeMistletoeScannerEntry(Sprig);

	TestTrue(TEXT("Null schematic fails"), MWScannerUnlock::Detail::AppendScannerUnlock(nullptr, UnlockClass.Get(), Entry) == EMWScannerAppendResult::Failed);

	UFGSchematic* Schematic = NewObject<UFGSchematic>(GetTransientPackage());
	if (!TestNotNull(TEXT("Transient schematic should be created"), Schematic))
	{
		return false;
	}
	const int32 UnlocksBefore = MWScannerTest::ReadUnlocks(*this, Schematic).Num();
	TestTrue(
		TEXT("Abstract unlock class fails"),
		MWScannerUnlock::Detail::AppendScannerUnlock(Schematic, UFGUnlockScannableObject::StaticClass(), Entry) == EMWScannerAppendResult::Failed);
	TestEqual(TEXT("Failed append leaves the schematic untouched"), MWScannerTest::ReadUnlocks(*this, Schematic).Num(), UnlocksBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWScannerReflectedFieldsTest,
	"MistletoeWreath.Scanner.ReflectedFields",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWScannerReflectedFieldsTest::RunTest(const FString& Parameters)
{
	// Vanilla fields accessed through reflection must exist with the expected element type.
	auto CheckScannableArray = [this](const UClass* Class, const TCHAR* Name)
	{
		const FArrayProperty* Property = FindFProperty<FArrayProperty>(Class, Name);
		const FStructProperty* Inner = Property ? CastField<FStructProperty>(Property->Inner) : nullptr;
		TestTrue(FString::Printf(TEXT("%s.%s is TArray<FScannableObjectData>"), *Class->GetName(), Name),
			Inner && Inner->Struct == FScannableObjectData::StaticStruct());
	};
	CheckScannableArray(AFGUnlockSubsystem::StaticClass(), TEXT("mScannableObjectData"));
	CheckScannableArray(UFGUnlockScannableObject::StaticClass(), TEXT("mScannableObjects"));

	// NewObject copies the template defaults, so the vanilla unlock Blueprint must not carry entries of its own.
	const TSubclassOf<UFGUnlockScannableObject> UnlockClass = MWContentClasses::GetUnlockScannableObjectClass();
	if (TestNotNull(TEXT("BP_UnlockScannableObject should load"), UnlockClass.Get()))
	{
		TestEqual(TEXT("BP_UnlockScannableObject CDO has no default scannable objects"),
			UnlockClass->GetDefaultObject<UFGUnlockScannableObject>()->GetScannableObjectsToUnlock().Num(), 0);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
