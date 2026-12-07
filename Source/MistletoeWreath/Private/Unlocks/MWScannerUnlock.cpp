#include "Unlocks/MWScannerUnlock.h"

#include "Engine/World.h"
#include "Equipment/FGObjectScanner.h"
#include "FGSchematic.h"
#include "FGSchematicManager.h"
#include "FGUnlockSubsystem.h"
#include "MWContentClasses.h"
#include "MistletoeWreath.h"
#include "Resources/FGItemDescriptor.h"
#include "Unlocks/FGUnlock.h"
#include "Unlocks/FGUnlockScannableObject.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName UnlocksPropertyName(TEXT("mUnlocks"));
	const FName ScannableObjectsPropertyName(TEXT("mScannableObjects"));
	const FName ScannableObjectDataPropertyName(TEXT("mScannableObjectData"));

	/** Returns the TArray<FScannableObjectData> stored in the named property of Owner, or null on a type mismatch. */
	TArray<FScannableObjectData>* FindScannableArray(const UObject* Owner, const UClass* DeclaringClass, FName PropertyName)
	{
		const FArrayProperty* ArrayProperty = FindFProperty<FArrayProperty>(DeclaringClass, PropertyName);
		const FStructProperty* Inner = ArrayProperty ? CastField<FStructProperty>(ArrayProperty->Inner) : nullptr;
		if (!Inner || Inner->Struct != FScannableObjectData::StaticStruct() || !Owner || !Owner->IsA(DeclaringClass))
		{
			UE_LOG(LogMistletoeWreath, Error, TEXT("Scanner unlock: %s.%s not found or has an unexpected type"), *DeclaringClass->GetName(), *PropertyName.ToString());
			return nullptr;
		}
		return const_cast<TArray<FScannableObjectData>*>(ArrayProperty->ContainerPtrToValuePtr<TArray<FScannableObjectData>>(Owner));
	}

	/** Returns UFGSchematic.mUnlocks of Schematic, or null on a type mismatch. */
	TArray<TObjectPtr<UFGUnlock>>* FindUnlocksArray(const UFGSchematic* Schematic)
	{
		const FArrayProperty* ArrayProperty = FindFProperty<FArrayProperty>(UFGSchematic::StaticClass(), UnlocksPropertyName);
		const FObjectPropertyBase* Inner = ArrayProperty ? CastField<FObjectPropertyBase>(ArrayProperty->Inner) : nullptr;
		if (!Inner || !Inner->PropertyClass || !Inner->PropertyClass->IsChildOf(UFGUnlock::StaticClass()) || !Schematic)
		{
			UE_LOG(LogMistletoeWreath, Error, TEXT("Scanner unlock: UFGSchematic.mUnlocks not found or has an unexpected type"));
			return nullptr;
		}
		return const_cast<TArray<TObjectPtr<UFGUnlock>>*>(ArrayProperty->ContainerPtrToValuePtr<TArray<TObjectPtr<UFGUnlock>>>(Schematic));
	}

	/** Copies AFGUnlockSubsystem.mScannableObjectData. Returns false when the field cannot be read. */
	bool ReadUnlockedScannableObjects(const AFGUnlockSubsystem* UnlockSubsystem, TArray<FScannableObjectData>& OutEntries)
	{
		const TArray<FScannableObjectData>* Entries = FindScannableArray(UnlockSubsystem, AFGUnlockSubsystem::StaticClass(), ScannableObjectDataPropertyName);
		if (!Entries)
		{
			return false;
		}
		OutEntries = *Entries;
		return true;
	}
}

namespace MWScannerUnlock
{
	namespace Detail
	{
		FScannableObjectData MakeMistletoeScannerEntry(TSubclassOf<UFGItemDescriptor> Descriptor)
		{
			FScannableObjectData Entry;
			Entry.ItemDescriptor = Descriptor;
			Entry.ActorsAllowedToScan.Add(AFGObjectScanner::StaticClass());
			return Entry;
		}

		bool ContainsDescriptor(const TArray<FScannableObjectData>& Entries, TSubclassOf<UFGItemDescriptor> Descriptor)
		{
			// FScannableObjectData::operator== is not exported from FactoryGame, so only the descriptor is compared.
			return Descriptor && Entries.ContainsByPredicate([Descriptor](const FScannableObjectData& Entry)
			{
				return Entry.ItemDescriptor == Descriptor;
			});
		}

		bool SchematicHasScannerEntry(const UFGSchematic* Schematic, TSubclassOf<UFGItemDescriptor> Descriptor)
		{
			const TArray<TObjectPtr<UFGUnlock>>* Unlocks = FindUnlocksArray(Schematic);
			if (!Unlocks)
			{
				return false;
			}

			for (const TObjectPtr<UFGUnlock>& Unlock : *Unlocks)
			{
				const UFGUnlockScannableObject* ScannableUnlock = Cast<UFGUnlockScannableObject>(Unlock.Get());
				if (ScannableUnlock && ContainsDescriptor(ScannableUnlock->GetScannableObjectsToUnlock(), Descriptor))
				{
					return true;
				}
			}
			return false;
		}

		EMWScannerAppendResult AppendScannerUnlock(UFGSchematic* Schematic, UClass* UnlockClass, const FScannableObjectData& Entry)
		{
			if (!Schematic || !UnlockClass || !UnlockClass->IsChildOf(UFGUnlockScannableObject::StaticClass())
				|| UnlockClass->HasAnyClassFlags(CLASS_Abstract) || !Entry.ItemDescriptor)
			{
				return EMWScannerAppendResult::Failed;
			}

			TArray<TObjectPtr<UFGUnlock>>* Unlocks = FindUnlocksArray(Schematic);
			if (!Unlocks)
			{
				return EMWScannerAppendResult::Failed;
			}

			if (SchematicHasScannerEntry(Schematic, Entry.ItemDescriptor))
			{
				return EMWScannerAppendResult::AlreadyPresent;
			}

			// Outer is the schematic, as for instanced subobjects; RF_Transient keeps it out of any saved asset.
			UFGUnlockScannableObject* Unlock = NewObject<UFGUnlockScannableObject>(Schematic, UnlockClass, NAME_None, RF_Transient);
			TArray<FScannableObjectData>* ScannableObjects = FindScannableArray(Unlock, UFGUnlockScannableObject::StaticClass(), ScannableObjectsPropertyName);
			if (!ScannableObjects)
			{
				return EMWScannerAppendResult::Failed;
			}
			ScannableObjects->Add(Entry);

			// Append, never replace: other mods may extend the same vanilla schematic.
			Unlocks->Add(Unlock);
			return EMWScannerAppendResult::Added;
		}

	}

	EMWScannerAppendResult PatchFicsmasResearch()
	{
		const TSubclassOf<UFGSchematic> Research = MWContentClasses::GetFicsmasResearchSchematic();
		const TSubclassOf<UFGUnlockScannableObject> UnlockClass = MWContentClasses::GetUnlockScannableObjectClass();
		const TSubclassOf<UFGItemDescriptor> Sprig = MWContentClasses::GetSprigDescriptor();
		if (!Research || !UnlockClass || !Sprig)
		{
			UE_LOG(LogMistletoeWreath, Error, TEXT("Scanner unlock: cannot load Research_XMas_1, BP_UnlockScannableObject or Desc_MistletoeSprig; the Mistletoe scanner entry is disabled"));
			return EMWScannerAppendResult::Failed;
		}

		const EMWScannerAppendResult Result = Detail::AppendScannerUnlock(Research->GetDefaultObject<UFGSchematic>(), UnlockClass, Detail::MakeMistletoeScannerEntry(Sprig));
		switch (Result)
		{
		case EMWScannerAppendResult::Added:
			UE_LOG(LogMistletoeWreath, Log, TEXT("Scanner unlock: Mistletoe entry appended to Research_XMas_1"));
			break;
		case EMWScannerAppendResult::AlreadyPresent:
			UE_LOG(LogMistletoeWreath, Verbose, TEXT("Scanner unlock: Research_XMas_1 already has the Mistletoe entry"));
			break;
		case EMWScannerAppendResult::Failed:
			UE_LOG(LogMistletoeWreath, Error, TEXT("Scanner unlock: failed to append the Mistletoe entry to Research_XMas_1"));
			break;
		}
		return Result;
	}

	bool IsScannerEntryUnlocked(UWorld* World)
	{
		TArray<FScannableObjectData> Unlocked;
		const AFGUnlockSubsystem* UnlockSubsystem = World ? AFGUnlockSubsystem::Get(World) : nullptr;
		return UnlockSubsystem && ReadUnlockedScannableObjects(UnlockSubsystem, Unlocked)
			&& Detail::ContainsDescriptor(Unlocked, MWContentClasses::GetSprigDescriptor());
	}

	EMWScannerUnlockResult UnlockScannerEntry(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return EMWScannerUnlockResult::NotAuthority;
		}

		AFGUnlockSubsystem* UnlockSubsystem = AFGUnlockSubsystem::Get(World);
		if (!UnlockSubsystem)
		{
			return EMWScannerUnlockResult::NoSubsystem;
		}

		const TSubclassOf<UFGItemDescriptor> Sprig = MWContentClasses::GetSprigDescriptor();
		TArray<FScannableObjectData> Unlocked;
		if (!Sprig || !ReadUnlockedScannableObjects(UnlockSubsystem, Unlocked))
		{
			return EMWScannerUnlockResult::Failed;
		}

		// Checked here because it is unknown whether vanilla deduplicates scannable objects.
		if (Detail::ContainsDescriptor(Unlocked, Sprig))
		{
			return EMWScannerUnlockResult::AlreadyUnlocked;
		}

		UnlockSubsystem->UnlockScannableObject(Detail::MakeMistletoeScannerEntry(Sprig));
		return EMWScannerUnlockResult::Unlocked;
	}

	void EnsureUnlockedIfResearchPurchased(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return;
		}

		const AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
		const TSubclassOf<UFGSchematic> Research = MWContentClasses::GetFicsmasResearchSchematic();
		if (!SchematicManager || !Research || !SchematicManager->IsSchematicPurchased(Research))
		{
			return;
		}

		const EMWScannerUnlockResult Result = UnlockScannerEntry(World);
		UE_LOG(LogMistletoeWreath, Log, TEXT("Scanner unlock: Research_XMas_1 already researched, entry state: %s"), LexToString(Result));
	}

	const TCHAR* LexToString(EMWScannerUnlockResult Result)
	{
		switch (Result)
		{
		case EMWScannerUnlockResult::Unlocked: return TEXT("Unlocked");
		case EMWScannerUnlockResult::AlreadyUnlocked: return TEXT("AlreadyUnlocked");
		case EMWScannerUnlockResult::NotAuthority: return TEXT("NotAuthority");
		case EMWScannerUnlockResult::NoSubsystem: return TEXT("NoSubsystem");
		case EMWScannerUnlockResult::Failed: return TEXT("Failed");
		}
		return TEXT("Unknown");
	}
}
