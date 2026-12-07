#if WITH_DEV_AUTOMATION_TESTS

#include "Buildables/MWBuildableMistletoeBouquet.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FGClearanceData.h"
#include "FGPushNotificationWidget.h"
#include "FGResourceSinkSettings.h"
#include "Holograms/MWMistletoeBouquetHologram.h"
#include "MWTestReflectionHelpers.h"
#include "Misc/AutomationTest.h"
#include "MWGameWorldModule.h"
#include "Network/MWRemoteCallObject.h"
#include "Subsystems/MWUnlockSubsystem.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWUnlockSubsystemTwoSchematicLogicTest,
	"MistletoeWreath.Subsystems.Unlock.TwoSchematicUnlockLogic",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWUnlockSubsystemTwoSchematicLogicTest::RunTest(const FString& Parameters)
{
	// Outside FICSMAS: neither schematic may unlock even when players hold both ingredients.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = false;
		Input.bAnyPlayerHasSprig = true;
		Input.bAnyPlayerHasFicsmasBow = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("Inactive FICSMAS + Sprig -> Wreath must NOT unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("Inactive FICSMAS + Sprig + Bow -> Bouquet must NOT unlock"), Result.bUnlockBouquet);
		TestFalse(TEXT("Inactive FICSMAS with locked schematics -> monitoring must NOT stop"), Result.bAllUnlockedAfter);
	}

	// Outside FICSMAS when both schematics are already unlocked: nothing re-unlocks, monitoring can stop.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = false;
		Input.bWreathAlreadyUnlocked = true;
		Input.bBouquetAlreadyUnlocked = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("Inactive FICSMAS + already unlocked -> Wreath must NOT re-unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("Inactive FICSMAS + already unlocked -> Bouquet must NOT re-unlock"), Result.bUnlockBouquet);
		TestTrue(TEXT("Inactive FICSMAS + both already unlocked -> bAllUnlockedAfter must be true"), Result.bAllUnlockedAfter);
	}

	// Neither item acquired yet (during FICSMAS): nothing unlocks, monitoring continues.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("No Sprig -> Wreath must NOT unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("No Sprig/Wreath and no Bow -> Bouquet must NOT unlock"), Result.bUnlockBouquet);
		TestFalse(TEXT("Monitoring must NOT stop when neither schematic is unlocked"), Result.bAllUnlockedAfter);
	}

	// Only FICSMAS Bow acquired (no Sprig, Wreath not unlocked): neither unlocks.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		Input.bAnyPlayerHasFicsmasBow = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("Bow only -> Wreath must NOT unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("Bow only without Wreath/Sprig -> Bouquet must NOT unlock"), Result.bUnlockBouquet);
		TestFalse(TEXT("Bow only -> monitoring must NOT stop"), Result.bAllUnlockedAfter);
	}

	// Only Mistletoe Sprig acquired (no Bow): Wreath unlocks, Bouquet stays locked, monitoring continues!
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		Input.bAnyPlayerHasSprig = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestTrue(TEXT("Sprig acquired -> Wreath should unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("Sprig only without Bow -> Bouquet must NOT unlock"), Result.bUnlockBouquet);
		TestFalse(TEXT("Monitoring must NOT stop when only Wreath is unlocked"), Result.bAllUnlockedAfter);
	}

	// Existing save where Wreath is already unlocked, then player acquires FICSMAS Bow (without holding a Sprig):
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		Input.bWreathAlreadyUnlocked = true;
		Input.bAnyPlayerHasFicsmasBow = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("Wreath already unlocked -> should not re-unlock"), Result.bUnlockWreath);
		TestTrue(TEXT("Wreath already unlocked + Bow acquired -> Bouquet should unlock"), Result.bUnlockBouquet);
		TestTrue(TEXT("Both unlocked after Bouquet unlock -> monitoring can stop"), Result.bAllUnlockedAfter);
	}

	// Simultaneous Sprig + Bow pickup on fresh save: both unlock, monitoring stops.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		Input.bAnyPlayerHasSprig = true;
		Input.bAnyPlayerHasFicsmasBow = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestTrue(TEXT("Simultaneous Sprig + Bow -> Wreath should unlock"), Result.bUnlockWreath);
		TestTrue(TEXT("Simultaneous Sprig + Bow -> Bouquet should unlock"), Result.bUnlockBouquet);
		TestTrue(TEXT("Simultaneous Sprig + Bow -> all unlocked afterwards"), Result.bAllUnlockedAfter);
	}

	// Once both schematics are already unlocked, neither re-unlocks and monitoring stops.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		Input.bWreathAlreadyUnlocked = true;
		Input.bBouquetAlreadyUnlocked = true;
		Input.bAnyPlayerHasSprig = true;
		Input.bAnyPlayerHasFicsmasBow = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("Both already unlocked -> Wreath must NOT re-unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("Both already unlocked -> Bouquet must NOT re-unlock"), Result.bUnlockBouquet);
		TestTrue(TEXT("Monitoring stops once both Wreath and Bouquet are unlocked"), Result.bAllUnlockedAfter);
	}

	// Only Bouquet already unlocked (without Sprig): nothing unlocks and monitoring must continue.
	{
		FMWUnlockEvaluationInput Input;
		Input.bFicsmasActive = true;
		Input.bBouquetAlreadyUnlocked = true;
		const FMWUnlockEvaluationResult Result = UMWUnlockSubsystem::EvaluateUnlocks(Input);
		TestFalse(TEXT("Bouquet only without Sprig -> Wreath must NOT unlock"), Result.bUnlockWreath);
		TestFalse(TEXT("Bouquet already unlocked -> Bouquet must NOT re-unlock"), Result.bUnlockBouquet);
		TestFalse(TEXT("Monitoring must NOT stop if only Bouquet is unlocked"), Result.bAllUnlockedAfter);
	}

	// Native HUD toast payload formatting: neither freshly unlocked.
	{
		const TArray<FMWUnlockNotificationEntry> Entries = UMWUnlockSubsystem::BuildUnlockToastNotifications(false, false);
		TestEqual(TEXT("No fresh unlocks -> 0 HUD toast entries"), Entries.Num(), 0);
	}

	// Native HUD toast payload formatting: Wreath freshly unlocked only.
	{
		const TArray<FMWUnlockNotificationEntry> Entries = UMWUnlockSubsystem::BuildUnlockToastNotifications(true, false);
		TestEqual(TEXT("Wreath only -> 1 HUD toast entry"), Entries.Num(), 1);
		if (Entries.Num() == 1)
		{
			TestEqual(
				TEXT("Wreath HUD toast title"),
				Entries[0].Title.ToString(),
				FString(TEXT("New Recipe Unlocked: Mistletoe Wreath")));
			TestFalse(TEXT("Wreath HUD toast description should not be empty"), Entries[0].Description.IsEmpty());
			TestTrue(
				TEXT("Wreath HUD toast icon path should point to Icon_MistletoeWreath_256"),
				Entries[0].IconAssetPath.Contains(TEXT("Icon_MistletoeWreath_256")));
		}
	}

	// Native HUD toast payload formatting: Bouquet freshly unlocked only (e.g., save where Wreath was already unlocked).
	{
		const TArray<FMWUnlockNotificationEntry> Entries = UMWUnlockSubsystem::BuildUnlockToastNotifications(false, true);
		TestEqual(TEXT("Bouquet only -> 1 HUD toast entry"), Entries.Num(), 1);
		if (Entries.Num() == 1)
		{
			TestEqual(
				TEXT("Bouquet HUD toast title"),
				Entries[0].Title.ToString(),
				FString(TEXT("New Recipe Unlocked: Mistletoe Bouquet")));
			TestFalse(TEXT("Bouquet HUD toast description should not be empty"), Entries[0].Description.IsEmpty());
			TestTrue(
				TEXT("Bouquet HUD toast icon path should point to Icon_MistletoeBouquet_256"),
				Entries[0].IconAssetPath.Contains(TEXT("Icon_MistletoeBouquet_256")));
		}
	}

	// Native HUD toast payload formatting: both Wreath and Bouquet freshly unlocked simultaneously.
	{
		const TArray<FMWUnlockNotificationEntry> Entries = UMWUnlockSubsystem::BuildUnlockToastNotifications(true, true);
		TestEqual(TEXT("Simultaneous unlock -> 2 distinct HUD toast entries"), Entries.Num(), 2);
		if (Entries.Num() == 2)
		{
			TestEqual(
				TEXT("Simultaneous toast 1 title is Wreath"),
				Entries[0].Title.ToString(),
				FString(TEXT("New Recipe Unlocked: Mistletoe Wreath")));
			TestTrue(
				TEXT("Simultaneous toast 1 icon is Wreath"),
				Entries[0].IconAssetPath.Contains(TEXT("Icon_MistletoeWreath_256")));
			TestEqual(
				TEXT("Simultaneous toast 2 title is Bouquet"),
				Entries[1].Title.ToString(),
				FString(TEXT("New Recipe Unlocked: Mistletoe Bouquet")));
			TestTrue(
				TEXT("Simultaneous toast 2 icon is Bouquet"),
				Entries[1].IconAssetPath.Contains(TEXT("Icon_MistletoeBouquet_256")));
		}
	}

	// Verify BPW_HUDNotification_Default_C loads and ConfigureNotificationWidget sets ExposeOnSpawn properties.
	{
		UClass* NotifClass = LoadClass<UFGPushNotificationWidget>(
			nullptr,
			UMWRemoteCallObject::DefaultHudNotificationWidgetClassPath);
		TestNotNull(TEXT("BPW_HUDNotification_Default_C should load as UFGPushNotificationWidget"), NotifClass);
		if (NotifClass)
		{
			UFGPushNotificationWidget* TransientWidget = NewObject<UFGPushNotificationWidget>(
				GetTransientPackage(),
				NotifClass);
			TestNotNull(TEXT("Transient BPW_HUDNotification_Default widget should instantiate"), TransientWidget);
			if (TransientWidget)
			{
				UTexture2D* TestIcon = LoadObject<UTexture2D>(
					nullptr,
					TEXT("/MistletoeWreath/UI/Icons/Icon_MistletoeBouquet_256.Icon_MistletoeBouquet_256"));
				const FText ExpectedTitle = FText::FromString(TEXT("New Recipe Unlocked: Mistletoe Bouquet"));
				const FText ExpectedDesc = FText::FromString(TEXT("Available in the Assembler and Build Menu."));

				const bool bConfigured = UMWRemoteCallObject::ConfigureNotificationWidget(
					TransientWidget,
					ExpectedTitle,
					ExpectedDesc,
					TestIcon,
					UMWRemoteCallObject::DefaultNotificationDurationSeconds);
				TestTrue(TEXT("ConfigureNotificationWidget should set mTitle and mDescription"), bConfigured);

				if (FTextProperty* TitleProp = FindFProperty<FTextProperty>(NotifClass, TEXT("mTitle")))
				{
					TestEqual(
						TEXT("mTitle property should match configured title"),
						TitleProp->GetPropertyValue_InContainer(TransientWidget).ToString(),
						ExpectedTitle.ToString());
				}
				if (FTextProperty* DescProp = FindFProperty<FTextProperty>(NotifClass, TEXT("mDescription")))
				{
					TestEqual(
						TEXT("mDescription property should match configured description"),
						DescProp->GetPropertyValue_InContainer(TransientWidget).ToString(),
						ExpectedDesc.ToString());
				}
				if (FObjectProperty* IconProp = FindFProperty<FObjectProperty>(NotifClass, TEXT("mIcon")))
				{
					TestEqual(
						TEXT("mIcon property should match configured texture"),
						IconProp->GetObjectPropertyValue_InContainer(TransientWidget),
						static_cast<UObject*>(TestIcon));
				}
			}
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBuildableMistletoeBouquetCDOTest,
	"MistletoeWreath.Buildables.MistletoeBouquet.CDOAndSoftClearance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBuildableMistletoeBouquetCDOTest::RunTest(const FString& Parameters)
{
	const AMWBuildableMistletoeBouquet* CDO = GetDefault<AMWBuildableMistletoeBouquet>();
	TestNotNull(TEXT("AMWBuildableMistletoeBouquet CDO should exist"), CDO);
	if (!CDO)
	{
		return false;
	}

	TestEqual(
		TEXT("Buildable display name should be 'Mistletoe Bouquet'"),
		CDO->GetConfiguredDisplayName().ToString(),
		FString(TEXT("Mistletoe Bouquet")));

	TestFalse(
		TEXT("Buildable description should not be empty"),
		CDO->GetConfiguredDescription().IsEmpty());

	TestTrue(
		TEXT("Buildable hologram class should be AMWMistletoeBouquetHologram"),
		CDO->GetConfiguredHologramClass().Get() == AMWMistletoeBouquetHologram::StaticClass());

	TestFalse(
		TEXT("mManagedByLightweightBuildableSubsystem must be false for full actor replication and save persistence"),
		CDO->IsManagedByLightweightBuildableSubsystem());

	const TArray<FFGClearanceData>& ClearanceData = CDO->GetConfiguredClearanceData();
	TestTrue(TEXT("Buildable should define at least one clearance box"), ClearanceData.Num() >= 1);

	bool bHasValidSoftClearance = false;
	for (const FFGClearanceData& Entry : ClearanceData)
	{
		if (Entry.IsValid()
			&& Entry.Type == EClearanceType::CT_Soft
			&& Entry.SoftClearanceResponse == ESoftClearanceOverlapResponse::SCOR_IgnoreBothSoft
			&& Entry.ExcludeForSnapping)
		{
			bHasValidSoftClearance = true;
			const FVector Size = Entry.ClearanceBox.GetSize();
			TestTrue(TEXT("Clearance thickness (X) should be 60 cm (2.5x)"), FMath::IsNearlyEqual(Size.X, 60.0f, 1.0f));
			TestTrue(TEXT("Clearance width (Y) should be 120 cm (2.5x)"), FMath::IsNearlyEqual(Size.Y, 120.0f, 1.0f));
			TestTrue(TEXT("Clearance length (Z) should be 162.5 cm (2.5x)"), FMath::IsNearlyEqual(Size.Z, 162.5f, 1.0f));
			break;
		}
	}

	TestTrue(
		TEXT("Buildable must configure Soft Clearance with SCOR_IgnoreBothSoft and ExcludeForSnapping"),
		bHasValidSoftClearance);

	const UStaticMeshComponent* MeshComp = CDO->GetBouquetMeshComponent();
	TestNotNull(TEXT("BouquetMeshComponent should exist on CDO"), MeshComp);
	// The mesh asset itself is assigned in the Build_* Blueprint.

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeBouquetHologramOrientationTest,
	"MistletoeWreath.Holograms.MistletoeBouquet.ThreeModeOrientation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeBouquetHologramOrientationTest::RunTest(const FString& Parameters)
{
	const AMWMistletoeBouquetHologram* HologramCDO = GetDefault<AMWMistletoeBouquetHologram>();
	TestNotNull(TEXT("AMWMistletoeBouquetHologram CDO should exist"), HologramCDO);
	if (HologramCDO)
	{
		TestFalse(
			TEXT("Hologram must not require a valid floor so walls and ceilings are allowed"),
			HologramCDO->GetNeedsValidFloor());
	}

	constexpr float Tolerance = 1e-3f;

	// 1. Mode classification boundaries (Normal.Z < -0.5 Ceiling, |Z| <= 0.5 Wall, Z > 0.5 Floor).
	TestTrue(
		TEXT("Flat ceiling (0,0,-1) -> Ceiling mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(0.0f, 0.0f, -1.0f)) == EMWBouquetPlacementMode::Ceiling);
	TestTrue(
		TEXT("Sloped ceiling (0.5,0,-0.866) -> Ceiling mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(0.5f, 0.0f, -0.8660254f)) == EMWBouquetPlacementMode::Ceiling);
	TestTrue(
		TEXT("Boundary Z = -0.5 -> Wall mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(0.8660254f, 0.0f, -0.5f)) == EMWBouquetPlacementMode::Wall);
	TestTrue(
		TEXT("Vertical wall (1,0,0) -> Wall mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(1.0f, 0.0f, 0.0f)) == EMWBouquetPlacementMode::Wall);
	TestTrue(
		TEXT("Boundary Z = +0.5 -> Wall mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(0.8660254f, 0.0f, 0.5f)) == EMWBouquetPlacementMode::Wall);
	TestTrue(
		TEXT("Sloped floor (0,0.5,0.866) -> Floor mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(0.0f, 0.5f, 0.8660254f)) == EMWBouquetPlacementMode::Floor);
	TestTrue(
		TEXT("Flat floor (0,0,1) -> Floor mode"),
		AMWMistletoeBouquetHologram::DeterminePlacementMode(FVector(0.0f, 0.0f, 1.0f)) == EMWBouquetPlacementMode::Floor);

	// 2. Ceiling mode: hangs straight down (-Z) regardless of ceiling slope; scroll rotates Yaw.
	{
		const FQuat FlatCeiling0 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector(0.0f, 0.0f, -1.0f), 0.0f).Quaternion();
		TestTrue(TEXT("Flat ceiling keeps Local +Z == World +Z (hangs in -Z)"), FlatCeiling0.GetAxisZ().Equals(FVector::UpVector, Tolerance));
		TestTrue(TEXT("Flat ceiling at 0 deg Yaw has Local +X == World +X"), FlatCeiling0.GetAxisX().Equals(FVector::ForwardVector, Tolerance));

		const FQuat SlopedCeiling0 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector(0.5f, 0.0f, -0.8660254f), 0.0f).Quaternion();
		TestTrue(TEXT("Sloped ceiling still hangs strictly vertically (Local +Z == World +Z)"), SlopedCeiling0.GetAxisZ().Equals(FVector::UpVector, Tolerance));

		const FQuat CeilingYaw90 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector(0.0f, 0.0f, -1.0f), 90.0f).Quaternion();
		TestTrue(TEXT("Ceiling 90 deg scroll keeps Local +Z == World +Z"), CeilingYaw90.GetAxisZ().Equals(FVector::UpVector, Tolerance));
		TestTrue(TEXT("Ceiling 90 deg scroll rotates Local +X to World +Y"), CeilingYaw90.GetAxisX().Equals(FVector::RightVector, Tolerance));

		const FQuat CeilingYaw180 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector(0.0f, 0.0f, -1.0f), 180.0f).Quaternion();
		TestTrue(TEXT("Ceiling 180 deg scroll keeps Local +Z == World +Z"), CeilingYaw180.GetAxisZ().Equals(FVector::UpVector, Tolerance));
		TestTrue(TEXT("Ceiling 180 deg scroll inverts Local +X"), CeilingYaw180.GetAxisX().Equals(-FVector::ForwardVector, Tolerance));
	}

	// 3. Wall mode: back flush on wall (Local +X == Normal), bow at top (Local +Z upward), scroll tilts in-plane.
	{
		const FVector WallNormals[] = {
			FVector(1.0f, 0.0f, 0.0f),
			FVector(-1.0f, 0.0f, 0.0f),
			FVector(0.0f, 1.0f, 0.0f),
			FVector(0.0f, -1.0f, 0.0f),
			FVector(0.9f, 0.0f, 0.43589f).GetSafeNormal() // Steep sloped wall (|Z| <= 0.5)
		};

		for (const FVector& WallNormal : WallNormals)
		{
			const FQuat Wall0 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(WallNormal, 0.0f).Quaternion();
			TestTrue(
				FString::Printf(TEXT("Wall (%s) Local +X must match Normal"), *WallNormal.ToString()),
				Wall0.GetAxisX().Equals(WallNormal, Tolerance));
			TestTrue(
				FString::Printf(TEXT("Wall (%s) at 0 scroll must keep Local +Z pointing upward (Z > 0)"), *WallNormal.ToString()),
				Wall0.GetAxisZ().Z > 0.8f);
		}

		const FQuat WallRoll90 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector(1.0f, 0.0f, 0.0f), 90.0f).Quaternion();
		TestTrue(TEXT("Wall +X roll 90 keeps Local +X == +X"), WallRoll90.GetAxisX().Equals(FVector::ForwardVector, Tolerance));
		TestTrue(
			TEXT("Wall +X roll 90 tilts Local +Z perpendicular to World +Z"),
			FMath::IsNearlyZero(FVector::DotProduct(WallRoll90.GetAxisZ(), FVector::UpVector), Tolerance));

		const FQuat WallRoll180 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector(1.0f, 0.0f, 0.0f), 180.0f).Quaternion();
		TestTrue(TEXT("Wall +X roll 180 keeps Local +X == +X"), WallRoll180.GetAxisX().Equals(FVector::ForwardVector, Tolerance));
		TestTrue(TEXT("Wall +X roll 180 inverts Local +Z"), WallRoll180.GetAxisZ().Equals(-FVector::UpVector, Tolerance));
	}

	// 4. Floor mode: lies flat along surface (Local +X == Normal, bow facing up), scroll spins around Normal.
	{
		const FVector FlatFloorNormal(0.0f, 0.0f, 1.0f);
		const FQuat Floor0 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FlatFloorNormal, 0.0f).Quaternion();
		TestTrue(TEXT("Flat floor Local +X == +Z (front/bow faces up)"), Floor0.GetAxisX().Equals(FlatFloorNormal, Tolerance));
		TestTrue(
			TEXT("Flat floor Local +Z lies horizontally in XY plane"),
			FMath::IsNearlyZero(FVector::DotProduct(Floor0.GetAxisZ(), FlatFloorNormal), Tolerance));

		const FQuat FloorSpin90 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FlatFloorNormal, 90.0f).Quaternion();
		TestTrue(TEXT("Flat floor 90 deg spin keeps Local +X == +Z"), FloorSpin90.GetAxisX().Equals(FlatFloorNormal, Tolerance));
		TestTrue(
			TEXT("Flat floor 90 deg spin rotates Local +Z by 90 deg"),
			FMath::IsNearlyZero(FVector::DotProduct(FloorSpin90.GetAxisZ(), Floor0.GetAxisZ()), Tolerance));

		const FVector SlopedFloorNormal = FVector(0.0f, 0.3f, 0.953939f).GetSafeNormal();
		const FQuat SlopedFloor0 = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(SlopedFloorNormal, 0.0f).Quaternion();
		TestTrue(TEXT("Sloped floor Local +X == SlopedFloorNormal"), SlopedFloor0.GetAxisX().Equals(SlopedFloorNormal, Tolerance));
		TestTrue(
			TEXT("Sloped floor Local +Z lies tangent to slope"),
			FMath::IsNearlyZero(FVector::DotProduct(SlopedFloor0.GetAxisZ(), SlopedFloorNormal), Tolerance));
	}

	// 5. ComputeBouquetPlacementTransform & degenerate zero normal safety.
	{
		const FVector TestPoint(123.0f, -456.0f, 789.0f);
		const FTransform Transform = AMWMistletoeBouquetHologram::ComputeBouquetPlacementTransform(
			TestPoint,
			FVector(0.0f, 0.0f, -1.0f),
			45.0f);
		TestTrue(TEXT("Placement transform preserves ImpactPoint"), Transform.GetLocation().Equals(TestPoint, Tolerance));
		TestTrue(TEXT("Placement transform uses unit scale"), Transform.GetScale3D().Equals(FVector::OneVector, Tolerance));
		TestFalse(TEXT("Placement transform rotation must not contain NaN"), Transform.Rotator().ContainsNaN());

		const FRotator ZeroRot = AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(FVector::ZeroVector, 30.0f);
		TestFalse(TEXT("Zero normal fallback must not contain NaN"), ZeroRot.ContainsNaN());
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
