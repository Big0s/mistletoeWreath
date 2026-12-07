#pragma once

#include "CoreMinimal.h"
#include "FGScannableDetails.h"
#include "Templates/SubclassOf.h"

class AFGUnlockSubsystem;
class UFGItemDescriptor;
class UFGSchematic;
class UWorld;

/** Result of appending the scanner unlock to a schematic. */
enum class EMWScannerAppendResult : uint8
{
	Added,
	AlreadyPresent,
	Failed
};

/** Result of unlocking the scanner entry directly in the unlock subsystem. */
enum class EMWScannerUnlockResult : uint8
{
	Unlocked,
	AlreadyUnlocked,
	NotAuthority,
	NoSubsystem,
	Failed
};

/**
 * Object scanner entry for Mistletoe.
 *
 * The entry ({ Desc_MistletoeSprig, [AFGObjectScanner] }) is appended at runtime to the unlock list of the vanilla
 * FICSMAS MAM node Research_XMas_1, so researching the node unlocks it. The target actor class comes from
 * Desc_MistletoeSprig.mClassToScanFor; ActorsAllowedToScan lists scanner classes, not targets.
 * The relevant vanilla fields are protected/private, so they are accessed through reflection.
 */
namespace MWScannerUnlock
{
	/**
	 * Internal seam for tests and for this file. Not part of the production interface; use the functions below.
	 */
	namespace Detail
	{
		/** Builds the scanner entry for the given descriptor, allowed for the hand-held object scanner. */
		MISTLETOEWREATH_API FScannableObjectData MakeMistletoeScannerEntry(TSubclassOf<UFGItemDescriptor> Descriptor);

		/** True when any entry scans for the given descriptor (only ItemDescriptor is compared). */
		MISTLETOEWREATH_API bool ContainsDescriptor(const TArray<FScannableObjectData>& Entries, TSubclassOf<UFGItemDescriptor> Descriptor);

		/** True when any scannable object unlock of the schematic already scans for the descriptor. */
		MISTLETOEWREATH_API bool SchematicHasScannerEntry(const UFGSchematic* Schematic, TSubclassOf<UFGItemDescriptor> Descriptor);

		/**
		 * Appends a new UnlockClass instance (outered to Schematic) holding Entry to Schematic.mUnlocks.
		 * Idempotent: does nothing when any unlock of the schematic already scans for Entry.ItemDescriptor.
		 * Never replaces existing unlocks.
		 */
		MISTLETOEWREATH_API EMWScannerAppendResult AppendScannerUnlock(UFGSchematic* Schematic, UClass* UnlockClass, const FScannableObjectData& Entry);
	}

	/** Appends the Mistletoe entry to the Research_XMas_1 class default object (server and clients, idempotent). */
	MISTLETOEWREATH_API EMWScannerAppendResult PatchFicsmasResearch();

	/** True when the Mistletoe entry is already unlocked in the world's unlock subsystem. */
	MISTLETOEWREATH_API bool IsScannerEntryUnlocked(UWorld* World);

	/** Unlocks the Mistletoe entry directly (authority only), unless it is already unlocked. */
	MISTLETOEWREATH_API EMWScannerUnlockResult UnlockScannerEntry(UWorld* World);

	/** For saves where Research_XMas_1 was researched before the mod added the entry: unlocks it (authority only). */
	MISTLETOEWREATH_API void EnsureUnlockedIfResearchPurchased(UWorld* World);

	/** Human-readable name of an unlock result (logs, console). */
	MISTLETOEWREATH_API const TCHAR* LexToString(EMWScannerUnlockResult Result);
}
