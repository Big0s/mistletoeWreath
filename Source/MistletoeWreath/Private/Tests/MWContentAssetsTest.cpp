#if WITH_DEV_AUTOMATION_TESTS

#include "Buildables/MWBuildableMistletoeBouquet.h"
#include "Buildables/MWBuildableMistletoeWreath.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FGItemCategory.h"
#include "Foliage/MWMistletoeFoliage.h"
#include "FGRecipe.h"
#include "FGResourceSinkSettings.h"
#include "FGSchematic.h"
#include "Internationalization/Text.h"
#include "Misc/AutomationTest.h"
#include "MWContentClasses.h"
#include "MWGameWorldModule.h"
#include "MWStrings.h"
#include "MWTestContentAssets.h"
#include "MWTestReflectionHelpers.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "Styling/SlateBrush.h"
#include "Unlocks/FGUnlock.h"

/**
 * Content tests for the Blueprint assets under /MistletoeWreath/.
 * FactoryGame static getters are stubs in the editor build, so everything is read from CDO fields.
 *  */
namespace MWContentTest
{
	struct FItemSpec
	{
		const TCHAR* Name;          // Desc_* asset name
		const TCHAR* KeyName;
		const TCHAR* KeyDesc;
		const TCHAR* KeyAbbr;
		const TCHAR* DisplayName;
		const TCHAR* Abbr;
		EStackSize Stack;
		const TCHAR* CategoryClassName;
		const TCHAR* Icon;          // e.g. MistletoeSprig -> Icon_MistletoeSprig_64/_256
		const TCHAR* ConveyorMesh;
	};

	const FItemSpec SprigSpec = { TEXT("Desc_MistletoeSprig"), TEXT("MistletoeSprig_Name"), TEXT("MistletoeSprig_Desc"), TEXT("MistletoeSprig_Abbr"),
		TEXT("Mistletoe Sprig"), TEXT("Mistletoe"), EStackSize::SS_MEDIUM, TEXT("Cat_Biomass_C"), TEXT("MistletoeSprig"), TEXT("SM_MistletoeSprig") };
	const FItemSpec WreathSpec = { TEXT("Desc_MistletoeWreath"), TEXT("MistletoeWreath_Name"), TEXT("MistletoeWreath_ItemDesc"), TEXT("MistletoeWreath_Abbr"),
		TEXT("Mistletoe Wreath"), TEXT("Wreath"), EStackSize::SS_SMALL, TEXT("Cat_FICSMAS_C"), TEXT("MistletoeWreath"), TEXT("SM_MistletoeWreath_Item") };
	const FItemSpec BouquetSpec = { TEXT("Desc_MistletoeBouquet"), TEXT("MistletoeBouquet_Name"), TEXT("MistletoeBouquet_ItemDesc"), TEXT("MistletoeBouquet_Abbr"),
		TEXT("Mistletoe Bouquet"), TEXT("Bouquet"), EStackSize::SS_SMALL, TEXT("Cat_FICSMAS_C"), TEXT("MistletoeBouquet"), TEXT("SM_MistletoeBouquet_Item") };

	/** Asserts that Text is an entry of the MW_Strings table with the expected key and that it resolves to the registered source text. */
	void ExpectStringTableText(FAutomationTestBase& Test, const FString& Label, const FText& Text, const TCHAR* ExpectedKey)
	{
		FName TableId;
		FString Key;
		if (!FTextInspector::GetTableIdAndKey(Text, TableId, Key))
		{
			Test.AddError(FString::Printf(TEXT("%s is not a string table text (value '%s')"), *Label, *Text.ToString()));
			return;
		}
		Test.TestEqual(*FString::Printf(TEXT("%s table id"), *Label), TableId.ToString(), MW::Strings::TableId.ToString());
		Test.TestEqual(*FString::Printf(TEXT("%s key"), *Label), Key, FString(ExpectedKey));
		Test.TestEqual(
			*FString::Printf(TEXT("%s resolves to the registered table text"), *Label),
			Text.ToString(),
			MW::Strings::Get(ExpectedKey).ToString());
	}

	FString NameOf(const UObject* Object)
	{
		return Object ? Object->GetName() : FString(TEXT("<null>"));
	}

	void TestNativeParent(FAutomationTestBase& Test, const UClass* Class, const UClass* ExpectedNative = UFGItemDescriptor::StaticClass())
	{
		// The Blueprint must derive directly from the vanilla native class, not from a mod C++ content class.
		const UClass* Native = Class;
		while (Native && !Native->HasAnyClassFlags(CLASS_Native))
		{
			Native = Native->GetSuperClass();
		}
		Test.TestEqual(
			*FString::Printf(TEXT("%s native parent"), *NameOf(Class)),
			NameOf(Native),
			NameOf(ExpectedNative));
	}

	void VerifyItem(FAutomationTestBase& Test, const FItemSpec& Spec)
	{
		UClass* ItemClass = MWTestContent::LoadContentClass(Test, TEXT("Descriptors"), Spec.Name, UFGItemDescriptor::StaticClass());
		if (!ItemClass)
		{
			return;
		}
		const FString Prefix = FString(Spec.Name) + TEXT(": ");

		TestNativeParent(Test, ItemClass);

		FText DisplayName, Description, Abbreviated;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mDisplayName"), DisplayName))
		{
			Test.TestEqual(*(Prefix + TEXT("display name")), DisplayName.ToString(), FString(Spec.DisplayName));
		}
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mDescription"), Description))
		{
			Test.TestFalse(*(Prefix + TEXT("description should not be empty")), Description.IsEmpty());
		}
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mAbbreviatedDisplayName"), Abbreviated))
		{
			Test.TestEqual(*(Prefix + TEXT("abbreviated name")), Abbreviated.ToString(), FString(Spec.Abbr));
		}

		EStackSize Stack = EStackSize::SS_ONE;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mStackSize"), Stack))
		{
			Test.TestTrue(*(Prefix + TEXT("stack size")), Stack == Spec.Stack);
		}

		EResourceForm Form = EResourceForm::RF_INVALID;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mForm"), Form))
		{
			Test.TestTrue(*(Prefix + TEXT("form should be RF_SOLID")), Form == EResourceForm::RF_SOLID);
		}

		float Energy = -1.0f;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mEnergyValue"), Energy))
		{
			Test.TestEqual(*(Prefix + TEXT("energy value (cannot be burned)")), Energy, 0.0f);
		}
		float Decay = -1.0f;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mRadioactiveDecay"), Decay))
		{
			Test.TestEqual(*(Prefix + TEXT("radioactive decay")), Decay, 0.0f);
		}
		bool bFlag = false;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mCanBeDiscarded"), bFlag))
		{
			Test.TestTrue(*(Prefix + TEXT("can be discarded")), bFlag);
		}
		bFlag = false;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mRememberPickUp"), bFlag))
		{
			Test.TestTrue(*(Prefix + TEXT("remember pickup")), bFlag);
		}

		TSubclassOf<UFGCategory> Category;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mCategory"), Category))
		{
			Test.TestEqual(*(Prefix + TEXT("category")), NameOf(Category), FString(Spec.CategoryClassName));
		}

		TObjectPtr<UTexture2D> SmallIcon;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mSmallIcon"), SmallIcon))
		{
			Test.TestEqual(*(Prefix + TEXT("small icon")), NameOf(SmallIcon.Get()), FString::Printf(TEXT("Icon_%s_64"), Spec.Icon));
		}
		TObjectPtr<UTexture2D> BigIcon;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mPersistentBigIcon"), BigIcon))
		{
			Test.TestEqual(*(Prefix + TEXT("big icon")), NameOf(BigIcon.Get()), FString::Printf(TEXT("Icon_%s_256"), Spec.Icon));
		}
		TObjectPtr<UStaticMesh> ConveyorMesh;
		if (MWTestReflection::ReadCDOField(Test, ItemClass, TEXT("mConveyorMesh"), ConveyorMesh))
		{
			Test.TestEqual(*(Prefix + TEXT("conveyor mesh")), NameOf(ConveyorMesh.Get()), FString(Spec.ConveyorMesh));
		}
	}

	struct FAmountSpec
	{
		FString Item;  // starts with '/' => full class path; otherwise class name
		int32 Amount;
	};

	bool ItemMatches(const UClass* Class, const FString& Expected)
	{
		if (!Class)
		{
			return false;
		}
		return Expected.StartsWith(TEXT("/")) ? Class->GetPathName() == Expected : Class->GetName() == Expected;
	}

	void VerifyAmounts(FAutomationTestBase& Test, const FString& Label, const TArray<FItemAmount>& Actual, const TArray<FAmountSpec>& Expected)
	{
		Test.TestEqual(*FString::Printf(TEXT("%s count"), *Label), Actual.Num(), Expected.Num());
		for (const FAmountSpec& Spec : Expected)
		{
			const FItemAmount* Found = Actual.FindByPredicate([&Spec](const FItemAmount& Item) { return ItemMatches(Item.ItemClass, Spec.Item); });
			if (!Found)
			{
				Test.AddError(FString::Printf(TEXT("%s: missing item %s"), *Label, *Spec.Item));
				continue;
			}
			Test.TestEqual(*FString::Printf(TEXT("%s amount of %s"), *Label, *Spec.Item), Found->Amount, Spec.Amount);
		}
	}

	FString DescPath(const TCHAR* Name) { return MWTestContent::ClassPath(TEXT("Descriptors"), Name); }

	struct FRecipeSpec
	{
		const TCHAR* Name;
		TArray<FAmountSpec> Ingredients;
		FAmountSpec Product;
		float Duration;
		const TCHAR* ProducerName;   // class name expected in mProducedIn
		const TCHAR* OverriddenCategory; // nullptr => must be unset
	};

	void VerifyRecipe(FAutomationTestBase& Test, const FRecipeSpec& Spec)
	{
		UClass* RecipeClass = MWTestContent::LoadContentClass(Test, TEXT("Recipes"), Spec.Name, UFGRecipe::StaticClass());
		if (!RecipeClass)
		{
			return;
		}
		const FString Prefix = FString(Spec.Name) + TEXT(": ");
		TestNativeParent(Test, RecipeClass, UFGRecipe::StaticClass());

		TArray<FItemAmount> Ingredients;
		if (MWTestReflection::ReadCDOField(Test, RecipeClass, TEXT("mIngredients"), Ingredients))
		{
			VerifyAmounts(Test, Prefix + TEXT("ingredients"), Ingredients, Spec.Ingredients);
		}
		TArray<FItemAmount> Products;
		if (MWTestReflection::ReadCDOField(Test, RecipeClass, TEXT("mProduct"), Products))
		{
			VerifyAmounts(Test, Prefix + TEXT("product"), Products, { Spec.Product });
		}

		float Duration = 0.0f;
		if (MWTestReflection::ReadCDOField(Test, RecipeClass, TEXT("mManufactoringDuration"), Duration))
		{
			Test.TestEqual(*(Prefix + TEXT("manufacturing duration")), Duration, Spec.Duration);
		}

		TArray<TSoftClassPtr<UObject>> Producers;
		if (MWTestReflection::ReadCDOField(Test, RecipeClass, TEXT("mProducedIn"), Producers))
		{
			Test.TestEqual(*(Prefix + TEXT("exactly one producer")), Producers.Num(), 1);
			if (Producers.Num() == 1)
			{
				const FString ProducerPath = Producers[0].ToSoftObjectPath().ToString();
				Test.TestTrue(
					*FString::Printf(TEXT("%sproduced in %s (is %s)"), *Prefix, Spec.ProducerName, *ProducerPath),
					ProducerPath.EndsWith(FString(TEXT(".")) + Spec.ProducerName));
			}
		}

		TSubclassOf<UFGItemCategory> OverriddenCategory;
		if (MWTestReflection::ReadCDOField(Test, RecipeClass, TEXT("mOverriddenCategory"), OverriddenCategory))
		{
			if (Spec.OverriddenCategory)
			{
				Test.TestEqual(*(Prefix + TEXT("overridden category")), NameOf(OverriddenCategory), FString(Spec.OverriddenCategory));
			}
			else
			{
				Test.TestNull(*(Prefix + TEXT("overridden category must be unset")), OverriddenCategory.Get());
			}
		}
	}


	FRecipeSpec WreathRecipeSpec()
	{
		return { TEXT("Recipe_MistletoeWreath"),
			{ { DescPath(TEXT("Desc_MistletoeSprig")), 100 }, { TEXT("Desc_Cable_C"), 10 } },
			{ DescPath(TEXT("Desc_MistletoeWreath")), 1 }, 60.0f, TEXT("Build_AssemblerMk1_C"), TEXT("Cat_FICSMAS_C") };
	}

	FRecipeSpec BouquetRecipeSpec()
	{
		return { TEXT("Recipe_MistletoeBouquet"),
			{ { DescPath(TEXT("Desc_MistletoeSprig")), 20 }, { TEXT("Desc_XmasBow_C"), 20 } },
			{ DescPath(TEXT("Desc_MistletoeBouquet")), 1 }, 30.0f, TEXT("Build_AssemblerMk1_C"), TEXT("Cat_FICSMAS_C") };
	}

	FRecipeSpec BuildWreathRecipeSpec()
	{
		return { TEXT("Recipe_Build_MistletoeWreath"),
			{ { DescPath(TEXT("Desc_MistletoeWreath")), 1 } },
			{ DescPath(TEXT("Desc_Build_MistletoeWreath")), 1 }, 1.0f, TEXT("BP_BuildGun_C"), nullptr };
	}

	FRecipeSpec BuildBouquetRecipeSpec()
	{
		return { TEXT("Recipe_Build_MistletoeBouquet"),
			{ { DescPath(TEXT("Desc_MistletoeBouquet")), 1 } },
			{ DescPath(TEXT("Desc_Build_MistletoeBouquet")), 1 }, 1.0f, TEXT("BP_BuildGun_C"), nullptr };
	}

	/** Verifies Desc_Build_<Name>: buildable class, FICSMAS category, event subcategory and icons. */
	void VerifyBuildDescriptor(FAutomationTestBase& Test, const TCHAR* Name)
	{
		const FString DescName = FString(TEXT("Desc_Build_")) + Name;
		UClass* DescClass = MWTestContent::LoadContentClass(Test, TEXT("Descriptors"), *DescName, UFGBuildingDescriptor::StaticClass());
		if (!DescClass)
		{
			return;
		}
		const FString Prefix = DescName + TEXT(": ");
		TestNativeParent(Test, DescClass, UFGBuildingDescriptor::StaticClass());

		TSubclassOf<AFGBuildable> BuildableClass;
		if (MWTestReflection::ReadCDOField(Test, DescClass, TEXT("mBuildableClass"), BuildableClass))
		{
			Test.TestEqual(
				*(Prefix + TEXT("buildable class")),
				BuildableClass ? BuildableClass->GetPathName() : FString(),
				MWTestContent::ClassPath(TEXT("Builds"), *(FString(TEXT("Build_")) + Name)));
		}

		TSubclassOf<UFGCategory> Category;
		if (MWTestReflection::ReadCDOField(Test, DescClass, TEXT("mCategory"), Category))
		{
			Test.TestEqual(*(Prefix + TEXT("category")), NameOf(Category), FString(TEXT("BC_FICSMAS_C")));
		}

		TArray<TSubclassOf<UFGCategory>> SubCategories;
		if (MWTestReflection::ReadCDOField(Test, DescClass, TEXT("mSubCategories"), SubCategories))
		{
			const bool bHasEvent = SubCategories.ContainsByPredicate([](const TSubclassOf<UFGCategory>& Sub) { return Sub && Sub->GetName() == TEXT("SC_Event_C"); });
			Test.TestTrue(*(Prefix + TEXT("subcategories contain SC_Event")), bHasEvent);
		}

		TObjectPtr<UTexture2D> SmallIcon;
		if (MWTestReflection::ReadCDOField(Test, DescClass, TEXT("mSmallIcon"), SmallIcon))
		{
			Test.TestEqual(*(Prefix + TEXT("small icon")), NameOf(SmallIcon.Get()), FString::Printf(TEXT("Icon_%s_64"), Name));
		}
		TObjectPtr<UTexture2D> BigIcon;
		if (MWTestReflection::ReadCDOField(Test, DescClass, TEXT("mPersistentBigIcon"), BigIcon))
		{
			Test.TestEqual(*(Prefix + TEXT("big icon")), NameOf(BigIcon.Get()), FString::Printf(TEXT("Icon_%s_256"), Name));
		}
	}

	/** Verifies Schematic_<Name>: type, scope, icons, texts (string table) and the unlocked recipes. */
	void VerifySchematic(FAutomationTestBase& Test, const TCHAR* Name)
	{
		const FString SchematicName = FString(TEXT("Schematic_")) + Name;
		UClass* SchematicClass = MWTestContent::LoadContentClass(Test, TEXT("Schematics"), *SchematicName, UFGSchematic::StaticClass());
		if (!SchematicClass)
		{
			return;
		}
		const FString Prefix = SchematicName + TEXT(": ");
		TestNativeParent(Test, SchematicClass, UFGSchematic::StaticClass());

		ESchematicType Type = ESchematicType::EST_Cheat;
		if (MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mType"), Type))
		{
			Test.TestTrue(*(Prefix + TEXT("type should be EST_Custom")), Type == ESchematicType::EST_Custom);
		}
		bool bPlayerSpecific = true;
		if (MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mIsPlayerSpecific"), bPlayerSpecific))
		{
			Test.TestFalse(*(Prefix + TEXT("should be session-wide (not player specific)")), bPlayerSpecific);
		}

		FSlateBrush Brush;
		if (MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mSchematicIcon"), Brush))
		{
			const UObject* Resource = Brush.GetResourceObject();
			Test.TestNotNull(*(Prefix + TEXT("mSchematicIcon resource should be set")), Resource);
			Test.TestEqual(*(Prefix + TEXT("big icon")), NameOf(Resource), FString::Printf(TEXT("Icon_%s_256"), Name));
		}
		TObjectPtr<UTexture2D> SmallIcon;
		if (MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mSmallSchematicIcon"), SmallIcon))
		{
			Test.TestEqual(*(Prefix + TEXT("small icon")), NameOf(SmallIcon.Get()), FString::Printf(TEXT("Icon_%s_64"), Name));
		}

		FText DisplayName, Description;
		if (MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mDisplayName"), DisplayName))
		{
			Test.TestFalse(*(Prefix + TEXT("display name should not be empty")), DisplayName.IsEmpty());
		}
		if (MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mDescription"), Description))
		{
			Test.TestFalse(*(Prefix + TEXT("description should not be empty")), Description.IsEmpty());
		}

		TArray<TObjectPtr<UFGUnlock>> Unlocks;
		if (!MWTestReflection::ReadCDOField(Test, SchematicClass, TEXT("mUnlocks"), Unlocks))
		{
			return;
		}
		Test.TestTrue(*(Prefix + TEXT("should contain at least one unlock")), Unlocks.Num() >= 1);

		const FString AssemblerRecipe = MWTestContent::ClassPath(TEXT("Recipes"), *(FString(TEXT("Recipe_")) + Name));
		const FString BuildRecipe = MWTestContent::ClassPath(TEXT("Recipes"), *(FString(TEXT("Recipe_Build_")) + Name));
		bool bUnlocksAssembler = false;
		bool bUnlocksBuild = false;
		for (const TObjectPtr<UFGUnlock>& Unlock : Unlocks)
		{
			TArray<TSubclassOf<UFGRecipe>> Recipes;
			if (!Unlock || !MWTestReflection::ReadObjectField(Test, Unlock.Get(), TEXT("mRecipes"), Recipes))
			{
				continue;
			}
			for (const TSubclassOf<UFGRecipe>& Recipe : Recipes)
			{
				const FString Path = Recipe ? Recipe->GetPathName() : FString();
				bUnlocksAssembler |= (Path == AssemblerRecipe);
				bUnlocksBuild |= (Path == BuildRecipe);
			}
		}
		Test.TestTrue(*FString::Printf(TEXT("%sunlocks %s (Assembler)"), *Prefix, *AssemblerRecipe), bUnlocksAssembler);
		Test.TestTrue(*FString::Printf(TEXT("%sunlocks %s (Build Gun)"), *Prefix, *BuildRecipe), bUnlocksBuild);
	}

	/** Verifies the mesh assignment on Build_<Name>: the mesh component references the mod mesh with an identity transform. */
	void VerifyBuildMesh(FAutomationTestBase& Test, const TCHAR* Name, const UClass* NativeParent, const TCHAR* ExpectedMesh)
	{
		const FString BuildName = FString(TEXT("Build_")) + Name;
		UClass* BuildClass = MWTestContent::LoadContentClass(Test, TEXT("Builds"), *BuildName, NativeParent);
		if (!BuildClass)
		{
			return;
		}
		TestNativeParent(Test, BuildClass, NativeParent);
		const UStaticMeshComponent* Component = nullptr;
		if (const AMWBuildableMistletoeWreath* Wreath = Cast<AMWBuildableMistletoeWreath>(BuildClass->GetDefaultObject()))
		{
			Component = Wreath->GetWreathMeshComponent();
		}
		else if (const AMWBuildableMistletoeBouquet* Bouquet = Cast<AMWBuildableMistletoeBouquet>(BuildClass->GetDefaultObject()))
		{
			Component = Bouquet->GetBouquetMeshComponent();
		}
		if (!Test.TestNotNull(*FString::Printf(TEXT("%s mesh component should exist on the CDO"), *BuildName), Component))
		{
			return;
		}

		const UStaticMesh* Mesh = Component->GetStaticMesh();
		if (Test.TestNotNull(*FString::Printf(TEXT("%s static mesh should be assigned"), *BuildName), Mesh))
		{
			Test.TestEqual(*FString::Printf(TEXT("%s mesh"), *BuildName), Mesh->GetName(), FString(ExpectedMesh));
			Test.TestTrue(
				*FString::Printf(TEXT("%s mesh must come from the mod, not from /Engine (is %s)"), *BuildName, *Mesh->GetPathName()),
				Mesh->GetPathName().StartsWith(TEXT("/MistletoeWreath/")));
		}
		Test.TestTrue(*FString::Printf(TEXT("%s relative location is zero"), *BuildName), Component->GetRelativeLocation().IsNearlyZero());
		Test.TestTrue(*FString::Printf(TEXT("%s relative rotation is zero"), *BuildName), Component->GetRelativeRotation().IsNearlyZero());
		Test.TestTrue(*FString::Printf(TEXT("%s relative scale is 1"), *BuildName), Component->GetRelativeScale3D().Equals(FVector::OneVector, 1e-4f));
	}

	/** Reads the sink points data table asset. */
	UDataTable* LoadSinkTable(FAutomationTestBase& Test)
	{
		const TCHAR* Path = TEXT("/MistletoeWreath/Data/DT_MistletoeResourceSinkPoints.DT_MistletoeResourceSinkPoints");
		UDataTable* Table = LoadObject<UDataTable>(nullptr, Path);
		if (!Table)
		{
			Test.AddError(FString::Printf(TEXT("Data table asset is missing or failed to load: %s"), Path));
		}
		return Table;
	}

	void VerifySinkRow(FAutomationTestBase& Test, const UDataTable* Table, const TCHAR* Row, const TCHAR* ItemName, int32 ExpectedPoints)
	{
		const FResourceSinkPointsData* Data = Table->FindRow<FResourceSinkPointsData>(FName(Row), TEXT("MWContentTest"), false);
		if (!Test.TestNotNull(*FString::Printf(TEXT("Sink table should contain row '%s'"), Row), Data))
		{
			return;
		}
		Test.TestEqual(
			*FString::Printf(TEXT("Row '%s' ItemClass"), Row),
			Data->ItemClass ? Data->ItemClass->GetPathName() : FString(),
			DescPath(ItemName));
		Test.TestEqual(*FString::Printf(TEXT("Row '%s' points"), Row), Data->Points, ExpectedPoints);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Items
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeSprigDescriptorTest,
	"MistletoeWreath.Items.MistletoeSprig.DescriptorProperties",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeSprigDescriptorTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyItem(*this, MWContentTest::SprigSpec);

	// Object scanner target: the sprig descriptor points at the mistletoe foliage actor class.
	UClass* SprigClass = MWTestContent::LoadContentClass(*this, TEXT("Descriptors"), MWContentTest::SprigSpec.Name, UFGItemDescriptor::StaticClass());
	TSoftClassPtr<AActor> ClassToScanFor;
	if (SprigClass && MWTestReflection::ReadCDOField(*this, SprigClass, TEXT("mClassToScanFor"), ClassToScanFor))
	{
		TestEqual(
			TEXT("Desc_MistletoeSprig.mClassToScanFor"),
			ClassToScanFor.ToSoftObjectPath().ToString(),
			FSoftObjectPath(AMWMistletoeFoliage::StaticClass()).ToString());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeWreathDescriptorTest,
	"MistletoeWreath.Items.MistletoeWreath.DescriptorProperties",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeWreathDescriptorTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyItem(*this, MWContentTest::WreathSpec);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeBouquetDescriptorTest,
	"MistletoeWreath.Items.MistletoeBouquet.DescriptorProperties",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeBouquetDescriptorTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyItem(*this, MWContentTest::BouquetSpec);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Localization: Blueprint texts are entries of the code-registered MW_Strings table
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWContentTextsFromStringTableTest,
	"MistletoeWreath.Localization.ContentTextsAreStringTableEntries",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWContentTextsFromStringTableTest::RunTest(const FString& Parameters)
{
	using namespace MWContentTest;

	for (const FItemSpec* Spec : { &SprigSpec, &WreathSpec, &BouquetSpec })
	{
		UClass* ItemClass = MWTestContent::LoadContentClass(*this, TEXT("Descriptors"), Spec->Name);
		if (!ItemClass)
		{
			continue;
		}
		FText Text;
		if (MWTestReflection::ReadCDOField(*this, ItemClass, TEXT("mDisplayName"), Text))
		{
			ExpectStringTableText(*this, FString(Spec->Name) + TEXT(".mDisplayName"), Text, Spec->KeyName);
		}
		if (MWTestReflection::ReadCDOField(*this, ItemClass, TEXT("mDescription"), Text))
		{
			ExpectStringTableText(*this, FString(Spec->Name) + TEXT(".mDescription"), Text, Spec->KeyDesc);
		}
		// Guards against UFGItemDescriptor::PostEditChangeProperty re-keying the abbreviation (see create_content_assets.py).
		if (MWTestReflection::ReadCDOField(*this, ItemClass, TEXT("mAbbreviatedDisplayName"), Text))
		{
			ExpectStringTableText(*this, FString(Spec->Name) + TEXT(".mAbbreviatedDisplayName"), Text, Spec->KeyAbbr);
		}
	}

	struct FSchematicTexts { const TCHAR* Asset; const TCHAR* KeyName; const TCHAR* KeyDesc; };
	const FSchematicTexts Schematics[] = {
		{ TEXT("Schematic_MistletoeWreath"), TEXT("MistletoeWreath_Name"), TEXT("Schematic_MistletoeWreath_Desc") },
		{ TEXT("Schematic_MistletoeBouquet"), TEXT("MistletoeBouquet_Name"), TEXT("Schematic_MistletoeBouquet_Desc") },
	};
	for (const FSchematicTexts& Entry : Schematics)
	{
		UClass* SchematicClass = MWTestContent::LoadContentClass(*this, TEXT("Schematics"), Entry.Asset);
		if (!SchematicClass)
		{
			continue;
		}
		FText Text;
		if (MWTestReflection::ReadCDOField(*this, SchematicClass, TEXT("mDisplayName"), Text))
		{
			ExpectStringTableText(*this, FString(Entry.Asset) + TEXT(".mDisplayName"), Text, Entry.KeyName);
		}
		if (MWTestReflection::ReadCDOField(*this, SchematicClass, TEXT("mDescription"), Text))
		{
			ExpectStringTableText(*this, FString(Entry.Asset) + TEXT(".mDescription"), Text, Entry.KeyDesc);
		}
	}

	// Build_* classes: the buildable texts come from the C++ constructors (AMWBuildable*), which read MW_Strings.
	struct FBuildTexts { const TCHAR* Asset; const TCHAR* KeyName; const TCHAR* KeyDesc; };
	const FBuildTexts Builds[] = {
		{ TEXT("Build_MistletoeWreath"), TEXT("MistletoeWreath_Name"), TEXT("MistletoeWreath_BuildDesc") },
		{ TEXT("Build_MistletoeBouquet"), TEXT("MistletoeBouquet_Name"), TEXT("MistletoeBouquet_BuildDesc") },
	};
	for (const FBuildTexts& Entry : Builds)
	{
		UClass* BuildClass = MWTestContent::LoadContentClass(*this, TEXT("Builds"), Entry.Asset);
		if (!BuildClass)
		{
			continue;
		}
		FText Text;
		if (MWTestReflection::ReadCDOField(*this, BuildClass, TEXT("mDisplayName"), Text))
		{
			ExpectStringTableText(*this, FString(Entry.Asset) + TEXT(".mDisplayName"), Text, Entry.KeyName);
		}
		if (MWTestReflection::ReadCDOField(*this, BuildClass, TEXT("mDescription"), Text))
		{
			ExpectStringTableText(*this, FString(Entry.Asset) + TEXT(".mDescription"), Text, Entry.KeyDesc);
		}
	}

	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Recipes
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeWreathAssemblerRecipeTest,
	"MistletoeWreath.Recipes.MistletoeWreath.AssemblerOnlyRecipe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeWreathAssemblerRecipeTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyRecipe(*this, MWContentTest::WreathRecipeSpec());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeBouquetAssemblerRecipeTest,
	"MistletoeWreath.Recipes.MistletoeBouquet.AssemblerOnlyRecipe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeBouquetAssemblerRecipeTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyRecipe(*this, MWContentTest::BouquetRecipeSpec());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBuildDescAndRecipeMistletoeWreathTest,
	"MistletoeWreath.Recipes.BuildMistletoeWreath.BuildGunRecipeAndDescriptor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBuildDescAndRecipeMistletoeWreathTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyBuildDescriptor(*this, TEXT("MistletoeWreath"));
	MWContentTest::VerifyRecipe(*this, MWContentTest::BuildWreathRecipeSpec());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBuildDescAndRecipeMistletoeBouquetTest,
	"MistletoeWreath.Recipes.BuildMistletoeBouquet.BuildGunRecipeAndDescriptor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBuildDescAndRecipeMistletoeBouquetTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyBuildDescriptor(*this, TEXT("MistletoeBouquet"));
	MWContentTest::VerifyRecipe(*this, MWContentTest::BuildBouquetRecipeSpec());
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Schematics
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeWreathSchematicTest,
	"MistletoeWreath.Schematics.MistletoeWreath.SchematicAndUnlock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeWreathSchematicTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifySchematic(*this, TEXT("MistletoeWreath"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeBouquetSchematicTest,
	"MistletoeWreath.Schematics.MistletoeBouquet.SchematicAndUnlock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeBouquetSchematicTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifySchematic(*this, TEXT("MistletoeBouquet"));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Builds (thin Blueprints over the C++ buildables carry the mesh assignment)
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBuildWreathMeshTest,
	"MistletoeWreath.Builds.MistletoeWreath.MeshAssignment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBuildWreathMeshTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyBuildMesh(*this, TEXT("MistletoeWreath"), AMWBuildableMistletoeWreath::StaticClass(), TEXT("SM_MistletoeWreath"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBuildBouquetMeshTest,
	"MistletoeWreath.Builds.MistletoeBouquet.MeshAssignment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBuildBouquetMeshTest::RunTest(const FString& Parameters)
{
	MWContentTest::VerifyBuildMesh(*this, TEXT("MistletoeBouquet"), AMWBuildableMistletoeBouquet::StaticClass(), TEXT("SM_MistletoeBouquet"));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// AWESOME Sink points: the data table asset
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSinkPointsDataTableAssetTest,
	"MistletoeWreath.Data.SinkPointsDataTable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSinkPointsDataTableAssetTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = MWContentTest::LoadSinkTable(*this);
	if (!Table)
	{
		return false;
	}
	TestTrue(TEXT("Sink table RowStruct must be FResourceSinkPointsData"), Table->RowStruct.Get() == FResourceSinkPointsData::StaticStruct());
	MWContentTest::VerifySinkRow(*this, Table, TEXT("MistletoeSprig"), TEXT("Desc_MistletoeSprig"), 15);
	MWContentTest::VerifySinkRow(*this, Table, TEXT("MistletoeWreath"), TEXT("Desc_MistletoeWreath"), 2000);
	MWContentTest::VerifySinkRow(*this, Table, TEXT("MistletoeBouquet"), TEXT("Desc_MistletoeBouquet"), 500);

	// Crafted items must be worth more than their ingredients (Cable = 24, FICSMAS Bow = 4 points).
	const FResourceSinkPointsData* Sprig = Table->FindRow<FResourceSinkPointsData>(FName(TEXT("MistletoeSprig")), TEXT("MWContentTest"), false);
	const FResourceSinkPointsData* Wreath = Table->FindRow<FResourceSinkPointsData>(FName(TEXT("MistletoeWreath")), TEXT("MWContentTest"), false);
	const FResourceSinkPointsData* Bouquet = Table->FindRow<FResourceSinkPointsData>(FName(TEXT("MistletoeBouquet")), TEXT("MWContentTest"), false);
	if (Sprig && Wreath && Bouquet)
	{
		TestTrue(TEXT("Wreath points exceed the sum of its ingredients"), Wreath->Points > (100 * Sprig->Points) + (10 * 24));
		TestTrue(TEXT("Bouquet points exceed the sum of its ingredients"), Bouquet->Points > (20 * Sprig->Points) + (20 * 4));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Production code vs. Blueprint assets (UMWGameWorldModule, MWContentClasses).
// ---------------------------------------------------------------------------------------------------------------------

namespace MWContentTest
{
	/** Checks that the module's soft sink table reference points at DT_MistletoeResourceSinkPoints and that the asset loads. */
	UDataTable* VerifyModuleSinkTable(FAutomationTestBase& Test, const UMWGameWorldModule& Module)
	{
		const FSoftObjectPath ExpectedPath(TEXT("/MistletoeWreath/Data/DT_MistletoeResourceSinkPoints.DT_MistletoeResourceSinkPoints"));
		Test.TestEqual(
			TEXT("mResourceSinkItemPointsTable should point to DT_MistletoeResourceSinkPoints"),
			Module.mResourceSinkItemPointsTable.ToSoftObjectPath().ToString(),
			ExpectedPath.ToString());
		UDataTable* Table = Module.mResourceSinkItemPointsTable.LoadSynchronous();
		if (!Test.TestNotNull(TEXT("mResourceSinkItemPointsTable should load a UDataTable"), Table))
		{
			return nullptr;
		}
		Test.TestTrue(TEXT("Sink table RowStruct must be FResourceSinkPointsData"), Table->RowStruct.Get() == FResourceSinkPointsData::StaticStruct());
		return Table;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWGameWorldModuleSinkTableTest,
	"MistletoeWreath.Module.GameWorldModule.SinkPointsTable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWGameWorldModuleSinkTableTest::RunTest(const FString& Parameters)
{
	const UMWGameWorldModule* ModuleCDO = GetDefault<UMWGameWorldModule>();
	if (!TestNotNull(TEXT("UMWGameWorldModule CDO should exist"), ModuleCDO))
	{
		return false;
	}
	TestTrue(TEXT("UMWGameWorldModule must be marked as bRootModule"), ModuleCDO->bRootModule);

	const UDataTable* SinkTable = MWContentTest::VerifyModuleSinkTable(*this, *ModuleCDO);
	if (!SinkTable)
	{
		return false;
	}
	MWContentTest::VerifySinkRow(*this, SinkTable, TEXT("MistletoeSprig"), TEXT("Desc_MistletoeSprig"), 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWGameWorldModuleSinkTableWreathTest,
	"MistletoeWreath.Module.GameWorldModule.SinkPointsTableContainsWreath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWGameWorldModuleSinkTableWreathTest::RunTest(const FString& Parameters)
{
	const UMWGameWorldModule* ModuleCDO = GetDefault<UMWGameWorldModule>();
	if (!TestNotNull(TEXT("UMWGameWorldModule CDO should exist"), ModuleCDO))
	{
		return false;
	}
	const UDataTable* SinkTable = MWContentTest::VerifyModuleSinkTable(*this, *ModuleCDO);
	if (!SinkTable)
	{
		return false;
	}
	MWContentTest::VerifySinkRow(*this, SinkTable, TEXT("MistletoeWreath"), TEXT("Desc_MistletoeWreath"), 2000);
	MWContentTest::VerifySinkRow(*this, SinkTable, TEXT("MistletoeBouquet"), TEXT("Desc_MistletoeBouquet"), 500);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWGameWorldModuleRegistersSchematicsTest,
	"MistletoeWreath.Module.GameWorldModule.RegistersSchematics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWGameWorldModuleRegistersSchematicsTest::RunTest(const FString& Parameters)
{
	// mSchematics is filled in the CONSTRUCTION phase (ResolveContentClasses), not by the class default object.
	UMWGameWorldModule* Module = NewObject<UMWGameWorldModule>(GetTransientPackage());
	if (!TestNotNull(TEXT("UMWGameWorldModule instance should be created"), Module))
	{
		return false;
	}
	Module->ResolveContentClasses();
	Module->ResolveContentClasses(); // idempotent
	TestEqual(TEXT("mSchematics should hold exactly the two mod schematics"), Module->mSchematics.Num(), 2);
	for (const TCHAR* Name : { TEXT("Schematic_MistletoeWreath"), TEXT("Schematic_MistletoeBouquet") })
	{
		UClass* SchematicClass = MWTestContent::LoadContentClass(*this, TEXT("Schematics"), Name, UFGSchematic::StaticClass());
		if (SchematicClass)
		{
			TestTrue(
				*FString::Printf(TEXT("UMWGameWorldModule::mSchematics should register %s"), Name),
				Module->mSchematics.Contains(SchematicClass));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWContentClassesRegistryTest,
	"MistletoeWreath.Content.ContentClassesRegistry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWContentClassesRegistryTest::RunTest(const FString& Parameters)
{
	const TConstArrayView<MWContentClasses::FEntry> Entries = MWContentClasses::GetEntries();
	const TArray<FString> ExpectedNames = {
		TEXT("Desc_MistletoeSprig"), TEXT("Desc_MistletoeWreath"), TEXT("Desc_MistletoeBouquet"),
		TEXT("Schematic_MistletoeWreath"), TEXT("Schematic_MistletoeBouquet"), TEXT("Desc_XmasBow"),
		TEXT("Research_XMas_1"), TEXT("BP_UnlockScannableObject") };
	TestEqual(TEXT("Registry entry count"), Entries.Num(), ExpectedNames.Num());
	for (const FString& ExpectedName : ExpectedNames)
	{
		TestTrue(
			*FString::Printf(TEXT("Registry should contain %s"), *ExpectedName),
			Entries.ContainsByPredicate([&ExpectedName](const MWContentClasses::FEntry& E) { return ExpectedName == E.Name; }));
	}
	for (const MWContentClasses::FEntry& Entry : Entries)
	{
		UClass* Class = TSoftClassPtr<UObject>(FSoftObjectPath(Entry.ClassPath)).LoadSynchronous();
		if (!TestNotNull(*FString::Printf(TEXT("Registry entry %s should resolve to a class"), Entry.Name), Class))
		{
			continue;
		}
		UClass* Parent = Entry.GetExpectedParent();
		TestTrue(*FString::Printf(TEXT("Registry entry %s should derive from %s"), Entry.Name, Parent ? *Parent->GetName() : TEXT("?")), Parent && Class->IsChildOf(Parent));
	}

	// Typed accessors resolve to the same classes as the asset loader used elsewhere in the tests.
	TestTrue(TEXT("GetSprigDescriptor matches Desc_MistletoeSprig"), MWContentClasses::GetSprigDescriptor().Get() == MWTestContent::Sprig(*this));
	TestTrue(TEXT("GetWreathDescriptor matches Desc_MistletoeWreath"), MWContentClasses::GetWreathDescriptor().Get() == MWTestContent::Wreath(*this));
	TestTrue(TEXT("GetBouquetDescriptor matches Desc_MistletoeBouquet"), MWContentClasses::GetBouquetDescriptor().Get() == MWTestContent::Bouquet(*this));
	TestNotNull(TEXT("GetWreathSchematic"), MWContentClasses::GetWreathSchematic().Get());
	TestNotNull(TEXT("GetBouquetSchematic"), MWContentClasses::GetBouquetSchematic().Get());
	TestEqual(
		TEXT("Sink table path"),
		MWContentClasses::GetSinkPointsTablePath().GetAssetName(),
		FString(TEXT("DT_MistletoeResourceSinkPoints")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
