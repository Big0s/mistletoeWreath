#if WITH_DEV_AUTOMATION_TESTS

#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"
#include "Misc/AutomationTest.h"
#include "MWStrings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWStringTableTest,
	"MistletoeWreath.Localization.StringTable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWStringTableTest::RunTest(const FString& Parameters)
{
	// The table is registered by FMistletoeWreathModule::StartupModule(); the test must not register it itself.
	const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(MW::Strings::TableId);
	if (!Table.IsValid())
	{
		AddError(TEXT("MW_Strings table is not registered. It should be registered by FMistletoeWreathModule::StartupModule()."));
		return false;
	}
	TestEqual(TEXT("MW_Strings namespace"), Table->GetNamespace(), FString(TEXT("MistletoeWreath")));

	struct FEntry
	{
		const TCHAR* Key;
		FText Expected;
	};

	// Expected texts mirror the original NSLOCTEXT("MistletoeWreath", key, ...) literals.
	const FEntry Entries[] = {
		{ TEXT("MistletoeSprig_Name"), NSLOCTEXT("MistletoeWreath", "MistletoeSprig_Name", "Mistletoe Sprig") },
		{ TEXT("MistletoeSprig_Desc"), NSLOCTEXT("MistletoeWreath", "MistletoeSprig_Desc", "Used for crafting FICSMAS decorations.\n\nTechnically a parasitic plant, which FICSIT considers an admirable display of resourcefulness.") },
		{ TEXT("MistletoeSprig_Abbr"), NSLOCTEXT("MistletoeWreath", "MistletoeSprig_Abbr", "Mistletoe") },
		{ TEXT("MistletoeWreath_Name"), NSLOCTEXT("MistletoeWreath", "MistletoeWreath_Name", "Mistletoe Wreath") },
		{ TEXT("MistletoeWreath_ItemDesc"), NSLOCTEXT("MistletoeWreath", "MistletoeWreath_ItemDesc", "A festive wreath of mistletoe. Best hung on doors, even if you are the only pioneer on the planet.") },
		{ TEXT("MistletoeWreath_Abbr"), NSLOCTEXT("MistletoeWreath", "MistletoeWreath_Abbr", "Wreath") },
		{ TEXT("MistletoeBouquet_Name"), NSLOCTEXT("MistletoeWreath", "MistletoeBouquet_Name", "Mistletoe Bouquet") },
		{ TEXT("MistletoeBouquet_ItemDesc"), NSLOCTEXT("MistletoeWreath", "MistletoeBouquet_ItemDesc", "A festive mistletoe bouquet tied with a FICSMAS Bow. FICSIT reminds pioneers that standing underneath it does not constitute an approved break.") },
		{ TEXT("MistletoeBouquet_Abbr"), NSLOCTEXT("MistletoeWreath", "MistletoeBouquet_Abbr", "Bouquet") },
		{ TEXT("MistletoeWreath_BuildDesc"), NSLOCTEXT("MistletoeWreath", "MistletoeWreath_BuildDesc", "A decorative mistletoe wreath to bring holiday spirit to your factory. Can be attached to Walls, ceilings, and floors.\n\nBest hung on doors, even if you are the only pioneer on the planet.") },
		{ TEXT("MistletoeBouquet_BuildDesc"), NSLOCTEXT("MistletoeWreath", "MistletoeBouquet_BuildDesc", "A decorative mistletoe bouquet tied with a FICSMAS Bow. Hangs from ceilings, attaches to Walls, or rests on floors.\n\nFICSIT reminds pioneers that standing underneath it does not constitute an approved break.") },
		{ TEXT("Schematic_MistletoeWreath_Desc"), NSLOCTEXT("MistletoeWreath", "Schematic_MistletoeWreath_Desc", "Unlocks the Mistletoe Wreath recipe and decoration.") },
		{ TEXT("Schematic_MistletoeBouquet_Desc"), NSLOCTEXT("MistletoeWreath", "Schematic_MistletoeBouquet_Desc", "Unlocks the Mistletoe Bouquet recipe and decoration.") },
	};

	for (const FEntry& Entry : Entries)
	{
		const FText Actual = FText::FromStringTable(TEXT("MW_Strings"), Entry.Key);
		TestEqual(
			*FString::Printf(TEXT("String table text for key '%s' should match NSLOCTEXT source"), Entry.Key),
			Actual.ToString(),
			Entry.Expected.ToString());
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
