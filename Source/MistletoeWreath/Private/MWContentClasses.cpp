#include "MWContentClasses.h"

#include "FGSchematic.h"
#include "MistletoeWreath.h"
#include "Resources/FGItemDescriptor.h"
#include "Unlocks/FGUnlockScannableObject.h"
#include "UObject/SoftObjectPtr.h"

namespace
{
	constexpr const TCHAR* SprigPath = TEXT("/MistletoeWreath/Descriptors/Desc_MistletoeSprig.Desc_MistletoeSprig_C");
	constexpr const TCHAR* WreathPath = TEXT("/MistletoeWreath/Descriptors/Desc_MistletoeWreath.Desc_MistletoeWreath_C");
	constexpr const TCHAR* BouquetPath = TEXT("/MistletoeWreath/Descriptors/Desc_MistletoeBouquet.Desc_MistletoeBouquet_C");
	constexpr const TCHAR* WreathSchematicPath = TEXT("/MistletoeWreath/Schematics/Schematic_MistletoeWreath.Schematic_MistletoeWreath_C");
	constexpr const TCHAR* BouquetSchematicPath = TEXT("/MistletoeWreath/Schematics/Schematic_MistletoeBouquet.Schematic_MistletoeBouquet_C");
	constexpr const TCHAR* FicsmasBowPath = TEXT("/Game/FactoryGame/Events/Christmas/Parts/Desc_XmasBow.Desc_XmasBow_C");
	constexpr const TCHAR* FicsmasResearchPath = TEXT("/Game/FactoryGame/Schematics/Research/XMas_RS/Research_XMas_1.Research_XMas_1_C");
	constexpr const TCHAR* UnlockScannableObjectPath = TEXT("/Game/FactoryGame/Unlocks/BP_UnlockScannableObject.BP_UnlockScannableObject_C");
	constexpr const TCHAR* SinkTablePath = TEXT("/MistletoeWreath/Data/DT_MistletoeResourceSinkPoints.DT_MistletoeResourceSinkPoints");

	UClass* ItemDescriptorParent() { return UFGItemDescriptor::StaticClass(); }
	UClass* SchematicParent() { return UFGSchematic::StaticClass(); }
	UClass* UnlockScannableObjectParent() { return UFGUnlockScannableObject::StaticClass(); }

	UClass* LoadByPath(const TCHAR* Path)
	{
		return TSoftClassPtr<UObject>(FSoftObjectPath(Path)).LoadSynchronous();
	}
}

namespace MWContentClasses
{
	TConstArrayView<FEntry> GetEntries()
	{
		static const FEntry Entries[] = {
			{ TEXT("Desc_MistletoeSprig"), SprigPath, &ItemDescriptorParent },
			{ TEXT("Desc_MistletoeWreath"), WreathPath, &ItemDescriptorParent },
			{ TEXT("Desc_MistletoeBouquet"), BouquetPath, &ItemDescriptorParent },
			{ TEXT("Schematic_MistletoeWreath"), WreathSchematicPath, &SchematicParent },
			{ TEXT("Schematic_MistletoeBouquet"), BouquetSchematicPath, &SchematicParent },
			{ TEXT("Desc_XmasBow"), FicsmasBowPath, &ItemDescriptorParent },
			{ TEXT("Research_XMas_1"), FicsmasResearchPath, &SchematicParent },
			{ TEXT("BP_UnlockScannableObject"), UnlockScannableObjectPath, &UnlockScannableObjectParent },
		};
		return MakeArrayView(Entries);
	}

	FSoftObjectPath GetSinkPointsTablePath()
	{
		return FSoftObjectPath(SinkTablePath);
	}

	TSubclassOf<UFGItemDescriptor> GetSprigDescriptor() { return LoadByPath(SprigPath); }
	TSubclassOf<UFGItemDescriptor> GetWreathDescriptor() { return LoadByPath(WreathPath); }
	TSubclassOf<UFGItemDescriptor> GetBouquetDescriptor() { return LoadByPath(BouquetPath); }
	TSubclassOf<UFGSchematic> GetWreathSchematic() { return LoadByPath(WreathSchematicPath); }
	TSubclassOf<UFGSchematic> GetBouquetSchematic() { return LoadByPath(BouquetSchematicPath); }
	TSubclassOf<UFGItemDescriptor> GetFicsmasBowDescriptor() { return LoadByPath(FicsmasBowPath); }
	TSubclassOf<UFGSchematic> GetFicsmasResearchSchematic() { return LoadByPath(FicsmasResearchPath); }
	TSubclassOf<UFGUnlockScannableObject> GetUnlockScannableObjectClass() { return LoadByPath(UnlockScannableObjectPath); }
}
