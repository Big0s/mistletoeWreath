#include "Foliage/MWActiveMistletoeRegistry.h"

#include "Engine/Level.h"
#include "Foliage/MWMistletoeFoliage.h"

uint64 FMWActiveMistletoeRegistry::PackSlotKey(uint32 TreeLocationHash, int32 SlotIndex)
{
	return (static_cast<uint64>(TreeLocationHash) << 32) | static_cast<uint64>(static_cast<uint32>(SlotIndex));
}

void FMWActiveMistletoeRegistry::UnpackSlotKey(uint64 PackedKey, uint32& OutTreeLocationHash, int32& OutSlotIndex)
{
	OutTreeLocationHash = static_cast<uint32>(PackedKey >> 32);
	OutSlotIndex = static_cast<int32>(static_cast<uint32>(PackedKey & 0xFFFFFFFFull));
}

bool FMWActiveMistletoeRegistry::Add(
	AMWMistletoeFoliage* Actor,
	const ULevel* Level,
	uint32 TreeLocationHash,
	int32 SlotIndex)
{
	if (!Actor)
	{
		return false;
	}

	const uint64 SlotKey = PackSlotKey(TreeLocationHash, SlotIndex);

	if (const FMWActiveMistletoeRecord* Existing = RecordsBySlotKey.Find(SlotKey))
	{
		const FMWActiveMistletoeRecord Copy = *Existing;
		ensureMsgf(
			!Copy.Actor.IsValid() || Copy.Actor.Get() == Actor,
			TEXT("FMWActiveMistletoeRegistry::Add replaces a still-valid, different actor for slot (%u, %d)"),
			TreeLocationHash,
			SlotIndex);
		RemoveFromSecondaryIndices(Copy);
		RecordsBySlotKey.Remove(SlotKey);
	}

	FMWActiveMistletoeRecord Record;
	Record.Actor = Actor;
	Record.Level = FObjectKey(Level);
	Record.TreeLocationHash = TreeLocationHash;
	Record.SlotIndex = SlotIndex;
	Record.SlotKey = SlotKey;

	RecordsBySlotKey.Add(SlotKey, Record);
	SlotKeysByTree.FindOrAdd(TreeLocationHash).AddUnique(SlotKey);
	if (Level)
	{
		SlotKeysByLevel.FindOrAdd(Record.Level).AddUnique(SlotKey);
	}
	return true;
}

TArray<FMWActiveMistletoeRecord> FMWActiveMistletoeRegistry::RemoveTree(uint32 TreeLocationHash)
{
	TArray<FMWActiveMistletoeRecord> Removed;

	const TArray<uint64, TInlineAllocator<2>>* Keys = SlotKeysByTree.Find(TreeLocationHash);
	if (!Keys)
	{
		return Removed;
	}

	const TArray<uint64, TInlineAllocator<2>> KeysCopy = *Keys;
	for (const uint64 Key : KeysCopy)
	{
		FMWActiveMistletoeRecord Record;
		if (RecordsBySlotKey.RemoveAndCopyValue(Key, Record))
		{
			RemoveFromSecondaryIndices(Record);
			Removed.Add(Record);
		}
	}

	SlotKeysByTree.Remove(TreeLocationHash);
	return Removed;
}

TArray<FMWActiveMistletoeRecord> FMWActiveMistletoeRegistry::RemoveLevel(const ULevel* Level)
{
	TArray<FMWActiveMistletoeRecord> Removed;
	if (!Level)
	{
		return Removed;
	}

	const FObjectKey LevelKey(Level);
	const TArray<uint64>* Keys = SlotKeysByLevel.Find(LevelKey);
	if (!Keys)
	{
		return Removed;
	}

	const TArray<uint64> KeysCopy = *Keys;
	for (const uint64 Key : KeysCopy)
	{
		FMWActiveMistletoeRecord Record;
		if (RecordsBySlotKey.RemoveAndCopyValue(Key, Record))
		{
			RemoveFromSecondaryIndices(Record);
			Removed.Add(Record);
		}
	}

	SlotKeysByLevel.Remove(LevelKey);
	return Removed;
}

bool FMWActiveMistletoeRegistry::RemoveSlot(
	uint32 TreeLocationHash,
	int32 SlotIndex,
	const AMWMistletoeFoliage* ExpectedActor,
	FMWActiveMistletoeRecord* OutRemoved)
{
	const uint64 SlotKey = PackSlotKey(TreeLocationHash, SlotIndex);
	const FMWActiveMistletoeRecord* Existing = RecordsBySlotKey.Find(SlotKey);
	if (!Existing)
	{
		return false;
	}

	if (ExpectedActor && Existing->Actor.IsValid() && Existing->Actor.Get() != ExpectedActor)
	{
		return false;
	}

	const FMWActiveMistletoeRecord Record = *Existing;
	RemoveFromSecondaryIndices(Record);
	RecordsBySlotKey.Remove(SlotKey);

	if (OutRemoved)
	{
		*OutRemoved = Record;
	}
	return true;
}

TArray<FMWActiveMistletoeRecord> FMWActiveMistletoeRegistry::RemoveAll()
{
	TArray<FMWActiveMistletoeRecord> Removed;
	Removed.Reserve(RecordsBySlotKey.Num());
	for (const TPair<uint64, FMWActiveMistletoeRecord>& Pair : RecordsBySlotKey)
	{
		Removed.Add(Pair.Value);
	}

	RecordsBySlotKey.Empty();
	SlotKeysByTree.Empty();
	SlotKeysByLevel.Empty();
	return Removed;
}

void FMWActiveMistletoeRegistry::Reset()
{
	RecordsBySlotKey.Empty();
	SlotKeysByTree.Empty();
	SlotKeysByLevel.Empty();
}

bool FMWActiveMistletoeRegistry::IsActive(uint32 TreeLocationHash, int32 SlotIndex) const
{
	const FMWActiveMistletoeRecord* Record = RecordsBySlotKey.Find(PackSlotKey(TreeLocationHash, SlotIndex));
	return Record && Record->Actor.IsValid();
}

bool FMWActiveMistletoeRegistry::HasTree(uint32 TreeLocationHash) const
{
	return SlotKeysByTree.Contains(TreeLocationHash);
}

int32 FMWActiveMistletoeRegistry::GetActiveCount() const
{
	int32 Count = 0;
	for (const TPair<uint64, FMWActiveMistletoeRecord>& Pair : RecordsBySlotKey)
	{
		if (Pair.Value.Actor.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

int32 FMWActiveMistletoeRegistry::GetActiveTreeCount() const
{
	int32 Count = 0;
	for (const TPair<uint32, TArray<uint64, TInlineAllocator<2>>>& Pair : SlotKeysByTree)
	{
		for (const uint64 Key : Pair.Value)
		{
			const FMWActiveMistletoeRecord* Record = RecordsBySlotKey.Find(Key);
			if (Record && Record->Actor.IsValid())
			{
				++Count;
				break;
			}
		}
	}
	return Count;
}

void FMWActiveMistletoeRegistry::GetActiveActors(TArray<AMWMistletoeFoliage*>& OutActors) const
{
	OutActors.Reset();
	OutActors.Reserve(RecordsBySlotKey.Num());
	for (const TPair<uint64, FMWActiveMistletoeRecord>& Pair : RecordsBySlotKey)
	{
		if (AMWMistletoeFoliage* Actor = Pair.Value.Actor.Get())
		{
			OutActors.Add(Actor);
		}
	}
}

void FMWActiveMistletoeRegistry::GetActiveForTree(uint32 TreeLocationHash, TArray<AMWMistletoeFoliage*>& OutActors) const
{
	OutActors.Reset();

	const TArray<uint64, TInlineAllocator<2>>* Keys = SlotKeysByTree.Find(TreeLocationHash);
	if (!Keys)
	{
		return;
	}

	for (const uint64 Key : *Keys)
	{
		const FMWActiveMistletoeRecord* Record = RecordsBySlotKey.Find(Key);
		if (Record)
		{
			if (AMWMistletoeFoliage* Actor = Record->Actor.Get())
			{
				OutActors.Add(Actor);
			}
		}
	}
}

void FMWActiveMistletoeRegistry::RemoveFromSecondaryIndices(const FMWActiveMistletoeRecord& Record)
{
	if (TArray<uint64, TInlineAllocator<2>>* TreeKeys = SlotKeysByTree.Find(Record.TreeLocationHash))
	{
		TreeKeys->RemoveSingleSwap(Record.SlotKey);
		if (TreeKeys->IsEmpty())
		{
			SlotKeysByTree.Remove(Record.TreeLocationHash);
		}
	}

	if (TArray<uint64>* LevelKeys = SlotKeysByLevel.Find(Record.Level))
	{
		LevelKeys->RemoveSingleSwap(Record.SlotKey);
		if (LevelKeys->IsEmpty())
		{
			SlotKeysByLevel.Remove(Record.Level);
		}
	}
}
