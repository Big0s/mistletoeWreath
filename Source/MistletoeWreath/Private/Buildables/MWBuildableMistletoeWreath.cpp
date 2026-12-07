#include "Buildables/MWBuildableMistletoeWreath.h"

#include "Components/StaticMeshComponent.h"
#include "FGClearanceData.h"
#include "Holograms/MWMistletoeWreathHologram.h"
#include "MWStrings.h"

AMWBuildableMistletoeWreath::AMWBuildableMistletoeWreath()
{
	// MW_Strings texts (lazy FText): the CDO may be built before StartupModule; the engine defers table find/load during CDO registration.
	mDisplayName = MW::Strings::Get(TEXT("MistletoeWreath_Name"));
	mDescription = MW::Strings::Get(TEXT("MistletoeWreath_BuildDesc"));
	mHologramClass = AMWMistletoeWreathHologram::StaticClass();

	// Standard actor buildable for full replication, save persistence, and dismantle refund.
	mManagedByLightweightBuildableSubsystem = false;

	// Soft Clearance: allows hanging near/overlapping other structures without blocking placement.
	// Matches SM_MistletoeWreath bounds (~188x188x30 cm at 2.5x BuildScale3D, back flush at X = 0, front in +X).
	FFGClearanceData SoftClearance;
	SoftClearance.Type = EClearanceType::CT_Soft;
	SoftClearance.SoftClearanceResponse = ESoftClearanceOverlapResponse::SCOR_IgnoreBothSoft;
	SoftClearance.ClearanceBox = FBox(FVector(0.0f, -87.5f, -87.5f), FVector(30.0f, 87.5f, 87.5f));
	SoftClearance.RelativeTransform = FTransform::Identity;
	SoftClearance.ExcludeForSnapping = true;
	mClearanceData.Add(SoftClearance);

	// Mesh is assigned in the Build_* Blueprint (front facing local +X, back flush at X = 0, centered in Y/Z).
	WreathMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WreathMesh"));
	if (USceneComponent* Root = GetRootComponent())
	{
		WreathMeshComponent->SetupAttachment(Root);
	}
	else
	{
		SetRootComponent(WreathMeshComponent);
	}
}
