#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AMWMistletoeFoliage;
class ULevel;

/**
 * Single registry record describing one actively spawned mistletoe clump.
 */
struct MISTLETOEWREATH_API FMWActiveMistletoeRecord
{
	TWeakObjectPtr<AMWMistletoeFoliage> Actor;
	FObjectKey Level;
	uint32 TreeLocationHash = 0;
	int32 SlotIndex = 0;
	uint64 SlotKey = 0;
};

/**
 * Pure in-process registry of active mistletoe clumps (no UWorld dependency).
 * Keeps a primary index by packed slot key and secondary indices by host tree and by level
 * consistent in one place, so callers never synchronize several maps by hand.
 * Remove* functions return the removed records (including ones whose actor is already stale)
 * so the owner can apply side effects (persisting slots, destroying actors).
 */
class MISTLETOEWREATH_API FMWActiveMistletoeRegistry
{
public:
	/** Packs (TreeLocationHash, SlotIndex) into a compact 64-bit key. */
	static uint64 PackSlotKey(uint32 TreeLocationHash, int32 SlotIndex);

	/** Unpacks a 64-bit key back into (TreeLocationHash, SlotIndex). */
	static void UnpackSlotKey(uint64 PackedKey, uint32& OutTreeLocationHash, int32& OutSlotIndex);

	/**
	 * Adds a record, replacing any existing record for the same slot. Null actors are rejected.
	 * Replacing a record whose actor is still valid and different is unexpected (the old actor is silently
	 * untracked, not destroyed) and trips an ensure; replacing a stale record is normal.
	 */
	bool Add(AMWMistletoeFoliage* Actor, const ULevel* Level, uint32 TreeLocationHash, int32 SlotIndex);

	/** Removes and returns all records of the given host tree. */
	TArray<FMWActiveMistletoeRecord> RemoveTree(uint32 TreeLocationHash);

	/** Removes and returns all records belonging to the given level. */
	TArray<FMWActiveMistletoeRecord> RemoveLevel(const ULevel* Level);

	/**
	 * Removes a single slot. If ExpectedActor is set and the tracked actor is valid and different, nothing is removed.
	 * Returns true when a record was removed.
	 */
	bool RemoveSlot(
		uint32 TreeLocationHash,
		int32 SlotIndex,
		const AMWMistletoeFoliage* ExpectedActor = nullptr,
		FMWActiveMistletoeRecord* OutRemoved = nullptr);

	/** Removes and returns every record. */
	TArray<FMWActiveMistletoeRecord> RemoveAll();

	/** Drops every record without returning them (teardown). */
	void Reset();

	/** True when a record exists for the slot and its actor is still valid. */
	bool IsActive(uint32 TreeLocationHash, int32 SlotIndex) const;

	/** True when any record (valid or stale) exists for the tree. Cheap filter. */
	bool HasTree(uint32 TreeLocationHash) const;

	/** Number of records with a valid actor. */
	int32 GetActiveCount() const;

	/** Number of trees with at least one valid actor. */
	int32 GetActiveTreeCount() const;

	/** Collects all valid actors. */
	void GetActiveActors(TArray<AMWMistletoeFoliage*>& OutActors) const;

	/** Collects valid actors of the given tree. */
	void GetActiveForTree(uint32 TreeLocationHash, TArray<AMWMistletoeFoliage*>& OutActors) const;

private:
	void RemoveFromSecondaryIndices(const FMWActiveMistletoeRecord& Record);

	TMap<uint64, FMWActiveMistletoeRecord> RecordsBySlotKey;
	TMap<uint32, TArray<uint64, TInlineAllocator<2>>> SlotKeysByTree;
	TMap<FObjectKey, TArray<uint64>> SlotKeysByLevel;
};
