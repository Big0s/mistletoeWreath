#include "MWStrings.h"

#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"

void MW::Strings::Register()
{
	// Already registered (e.g. Live Coding reload): changed English strings need an editor restart.
	if (FStringTableRegistry::Get().FindStringTable(TableId).IsValid())
	{
		return;
	}

	// English source strings. The gatherer reads these macros from source, so ids, keys and texts must stay literals.
	LOCTABLE_NEW("MW_Strings", "MistletoeWreath");

	LOCTABLE_SETSTRING("MW_Strings", "MistletoeSprig_Name", "Mistletoe Sprig");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeSprig_Desc", "Used for crafting FICSMAS decorations.\n\nTechnically a parasitic plant, which FICSIT considers an admirable display of resourcefulness.");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeSprig_Abbr", "Mistletoe");

	LOCTABLE_SETSTRING("MW_Strings", "MistletoeWreath_Name", "Mistletoe Wreath");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeWreath_ItemDesc", "A festive wreath of mistletoe. Best hung on doors, even if you are the only pioneer on the planet.");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeWreath_Abbr", "Wreath");

	LOCTABLE_SETSTRING("MW_Strings", "MistletoeBouquet_Name", "Mistletoe Bouquet");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeBouquet_ItemDesc", "A festive mistletoe bouquet tied with a FICSMAS Bow. FICSIT reminds pioneers that standing underneath it does not constitute an approved break.");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeBouquet_Abbr", "Bouquet");

	LOCTABLE_SETSTRING("MW_Strings", "MistletoeWreath_BuildDesc", "A decorative mistletoe wreath to bring holiday spirit to your factory. Can be attached to Walls, ceilings, and floors.\n\nBest hung on doors, even if you are the only pioneer on the planet.");
	LOCTABLE_SETSTRING("MW_Strings", "MistletoeBouquet_BuildDesc", "A decorative mistletoe bouquet tied with a FICSMAS Bow. Hangs from ceilings, attaches to Walls, or rests on floors.\n\nFICSIT reminds pioneers that standing underneath it does not constitute an approved break.");

	LOCTABLE_SETSTRING("MW_Strings", "Schematic_MistletoeWreath_Desc", "Unlocks the Mistletoe Wreath recipe and decoration.");
	LOCTABLE_SETSTRING("MW_Strings", "Schematic_MistletoeBouquet_Desc", "Unlocks the Mistletoe Bouquet recipe and decoration.");
}

void MW::Strings::Unregister()
{
	FStringTableRegistry::Get().UnregisterStringTable(TableId);
}

FText MW::Strings::Get(const TCHAR* Key)
{
	return FText::FromStringTable(TableId, Key);
}
