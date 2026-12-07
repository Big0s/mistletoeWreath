#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "UObject/SoftObjectPath.h"

class UClass;
class UDataTable;
class UFGItemDescriptor;
class UFGSchematic;
class UFGUnlockScannableObject;

/**
 * Registry of the mod's Blueprint content assets.
 *
 * Content definitions (item descriptors, recipes, schematics, sink points) live in Blueprint assets in the mod pak.
 * Native code must not touch them from class default object constructors (the pak is not mounted yet), so they are
 * referenced by soft path and loaded on demand through the accessors below.
 */
namespace MWContentClasses
{
	/** One registry entry: asset name, soft class path and the native class the Blueprint must derive from. */
	struct FEntry
	{
		const TCHAR* Name;
		const TCHAR* ClassPath;
		UClass* (*GetExpectedParent)();
	};

	/** All entries of the registry (used for validation). */
	MISTLETOEWREATH_API TConstArrayView<FEntry> GetEntries();

	/** Soft path of the AWESOME Sink points DataTable. */
	MISTLETOEWREATH_API FSoftObjectPath GetSinkPointsTablePath();

	MISTLETOEWREATH_API TSubclassOf<UFGItemDescriptor> GetSprigDescriptor();
	MISTLETOEWREATH_API TSubclassOf<UFGItemDescriptor> GetWreathDescriptor();
	MISTLETOEWREATH_API TSubclassOf<UFGItemDescriptor> GetBouquetDescriptor();
	MISTLETOEWREATH_API TSubclassOf<UFGSchematic> GetWreathSchematic();
	MISTLETOEWREATH_API TSubclassOf<UFGSchematic> GetBouquetSchematic();

	/** Vanilla FICSMAS Bow descriptor (Desc_XmasBow). */
	MISTLETOEWREATH_API TSubclassOf<UFGItemDescriptor> GetFicsmasBowDescriptor();

	/** Vanilla first FICSMAS MAM node (Research_XMas_1); the Mistletoe scanner entry is appended to it. */
	MISTLETOEWREATH_API TSubclassOf<UFGSchematic> GetFicsmasResearchSchematic();

	/** Vanilla scannable object unlock Blueprint (BP_UnlockScannableObject). */
	MISTLETOEWREATH_API TSubclassOf<UFGUnlockScannableObject> GetUnlockScannableObjectClass();
}
