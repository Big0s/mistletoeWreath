#if WITH_DEV_AUTOMATION_TESTS

#include "Buildables/MWBuildableMistletoeWreath.h"
#include "Components/StaticMeshComponent.h"
#include "FGClearanceData.h"
#include "Holograms/MWMistletoeWreathHologram.h"
#include "MWTestReflectionHelpers.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWBuildableMistletoeWreathCDOTest,
	"MistletoeWreath.Buildables.MistletoeWreath.CDOAndSoftClearance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWBuildableMistletoeWreathCDOTest::RunTest(const FString& Parameters)
{
	const AMWBuildableMistletoeWreath* CDO = GetDefault<AMWBuildableMistletoeWreath>();
	TestNotNull(TEXT("AMWBuildableMistletoeWreath CDO should exist"), CDO);
	if (!CDO)
	{
		return false;
	}

	TestEqual(
		TEXT("Buildable display name should be 'Mistletoe Wreath'"),
		CDO->GetConfiguredDisplayName().ToString(),
		FString(TEXT("Mistletoe Wreath")));

	TestFalse(
		TEXT("Buildable description should not be empty"),
		CDO->GetConfiguredDescription().IsEmpty());

	TestTrue(
		TEXT("Buildable hologram class should be AMWMistletoeWreathHologram"),
		CDO->GetConfiguredHologramClass().Get() == AMWMistletoeWreathHologram::StaticClass());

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
			&& Entry.SoftClearanceResponse == ESoftClearanceOverlapResponse::SCOR_IgnoreBothSoft)
		{
			bHasValidSoftClearance = true;
			const FVector Size = Entry.ClearanceBox.GetSize();
			TestTrue(TEXT("Clearance thickness (X) should be 30 cm (2.5x)"), FMath::IsNearlyEqual(Size.X, 30.0f, 1.0f));
			TestTrue(TEXT("Clearance width (Y) should be 175 cm (2.5x)"), FMath::IsNearlyEqual(Size.Y, 175.0f, 1.0f));
			TestTrue(TEXT("Clearance height (Z) should be 175 cm (2.5x)"), FMath::IsNearlyEqual(Size.Z, 175.0f, 1.0f));
			break;
		}
	}

	TestTrue(
		TEXT("Buildable must configure Soft Clearance with SCOR_IgnoreBothSoft"),
		bHasValidSoftClearance);

	const UStaticMeshComponent* MeshComp = CDO->GetWreathMeshComponent();
	TestNotNull(TEXT("WreathMeshComponent should exist on CDO"), MeshComp);
	// The mesh asset itself is assigned in the Build_* Blueprint.

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWMistletoeWreathHologramOrientationTest,
	"MistletoeWreath.Holograms.MistletoeWreath.SurfaceOrientationAndRoll",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWMistletoeWreathHologramOrientationTest::RunTest(const FString& Parameters)
{
	const AMWMistletoeWreathHologram* HologramCDO = GetDefault<AMWMistletoeWreathHologram>();
	TestNotNull(TEXT("AMWMistletoeWreathHologram CDO should exist"), HologramCDO);
	if (HologramCDO)
	{
		TestFalse(
			TEXT("Hologram must not require a valid floor so walls and ceilings are allowed"),
			HologramCDO->GetNeedsValidFloor());
	}

	constexpr float Tolerance = 1e-3f;

	auto VerifyNormalAlignment = [this, Tolerance](const TCHAR* Label, const FVector& Normal, float RollDegrees) -> FQuat
	{
		const FRotator Rot = AMWMistletoeWreathHologram::ComputeSurfaceAlignedRotation(Normal, RollDegrees);
		TestFalse(FString::Printf(TEXT("%s rotation should not contain NaN"), Label), Rot.ContainsNaN());

		const FQuat Quat = Rot.Quaternion();
		const FVector ExpectedX = Normal.GetSafeNormal();
		const FVector ActualX = Quat.GetAxisX();

		TestTrue(
			FString::Printf(TEXT("%s local +X (%s) should match surface normal (%s)"),
				Label, *ActualX.ToString(), *ExpectedX.ToString()),
			ActualX.Equals(ExpectedX, Tolerance));

		return Quat;
	};

	// Cardinal walls: local +X aligns with wall normal, local +Z stays upright at 0 roll.
	const FQuat WallPosX = VerifyNormalAlignment(TEXT("Wall +X"), FVector(1.0f, 0.0f, 0.0f), 0.0f);
	TestTrue(TEXT("Wall +X at 0 roll should keep local +Z upright"), WallPosX.GetAxisZ().Equals(FVector::UpVector, Tolerance));

	const FQuat WallNegX = VerifyNormalAlignment(TEXT("Wall -X"), FVector(-1.0f, 0.0f, 0.0f), 0.0f);
	TestTrue(TEXT("Wall -X at 0 roll should keep local +Z upright"), WallNegX.GetAxisZ().Equals(FVector::UpVector, Tolerance));

	const FQuat WallPosY = VerifyNormalAlignment(TEXT("Wall +Y"), FVector(0.0f, 1.0f, 0.0f), 0.0f);
	TestTrue(TEXT("Wall +Y at 0 roll should keep local +Z upright"), WallPosY.GetAxisZ().Equals(FVector::UpVector, Tolerance));

	const FQuat WallNegY = VerifyNormalAlignment(TEXT("Wall -Y"), FVector(0.0f, -1.0f, 0.0f), 0.0f);
	TestTrue(TEXT("Wall -Y at 0 roll should keep local +Z upright"), WallNegY.GetAxisZ().Equals(FVector::UpVector, Tolerance));

	// Floor and ceiling (pole fallback when |Normal.Z| > 0.98).
	const FQuat Floor0 = VerifyNormalAlignment(TEXT("Floor +Z"), FVector(0.0f, 0.0f, 1.0f), 0.0f);
	const FQuat Ceiling0 = VerifyNormalAlignment(TEXT("Ceiling -Z"), FVector(0.0f, 0.0f, -1.0f), 0.0f);

	// Diagonal pillar and sloped roof normals.
	VerifyNormalAlignment(TEXT("Pillar diagonal"), FVector(1.0f, 1.0f, 0.0f).GetSafeNormal(), 0.0f);
	VerifyNormalAlignment(TEXT("Sloped roof"), FVector(0.0f, 1.0f, 1.0f).GetSafeNormal(), 0.0f);

	// In-plane roll on a wall keeps local +X fixed while rotating local +Z around the normal.
	const FQuat WallRoll90 = VerifyNormalAlignment(TEXT("Wall +X roll 90"), FVector(1.0f, 0.0f, 0.0f), 90.0f);
	TestTrue(
		TEXT("90-degree roll on Wall +X should make local +Z perpendicular to world +Z"),
		FMath::IsNearlyZero(FVector::DotProduct(WallRoll90.GetAxisZ(), FVector::UpVector), Tolerance));

	const FQuat WallRoll180 = VerifyNormalAlignment(TEXT("Wall +X roll 180"), FVector(1.0f, 0.0f, 0.0f), 180.0f);
	TestTrue(
		TEXT("180-degree roll on Wall +X should invert local +Z"),
		WallRoll180.GetAxisZ().Equals(-FVector::UpVector, Tolerance));

	// In-plane roll on ceiling keeps local +X pointing down while rotating local +Z in the XY plane.
	const FQuat CeilingRoll90 = VerifyNormalAlignment(TEXT("Ceiling -Z roll 90"), FVector(0.0f, 0.0f, -1.0f), 90.0f);
	TestTrue(
		TEXT("90-degree roll on ceiling should rotate local +Z by 90 degrees"),
		FMath::IsNearlyZero(FVector::DotProduct(CeilingRoll90.GetAxisZ(), Ceiling0.GetAxisZ()), Tolerance));

	// Floor roll sanity check.
	const FQuat FloorRoll180 = VerifyNormalAlignment(TEXT("Floor +Z roll 180"), FVector(0.0f, 0.0f, 1.0f), 180.0f);
	TestTrue(
		TEXT("180-degree roll on floor should invert local +Z"),
		FloorRoll180.GetAxisZ().Equals(-Floor0.GetAxisZ(), Tolerance));

	// Degenerate zero normal must not produce NaN.
	const FRotator ZeroRot = AMWMistletoeWreathHologram::ComputeSurfaceAlignedRotation(FVector::ZeroVector, 45.0f);
	TestFalse(TEXT("Zero normal fallback should not contain NaN"), ZeroRot.ContainsNaN());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
