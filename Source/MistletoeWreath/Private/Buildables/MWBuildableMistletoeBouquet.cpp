#include "Buildables/MWBuildableMistletoeBouquet.h"

#include "Components/StaticMeshComponent.h"
#include "FGClearanceData.h"
#include "Holograms/MWMistletoeBouquetHologram.h"
#include "MWStrings.h"

AMWBuildableMistletoeBouquet::AMWBuildableMistletoeBouquet()
{
	// MW_Strings texts (lazy FText): the CDO may be built before StartupModule; the engine defers table find/load during CDO registration.
	mDisplayName = MW::Strings::Get(TEXT("MistletoeBouquet_Name"));
	mDescription = MW::Strings::Get(TEXT("MistletoeBouquet_BuildDesc"));
	mHologramClass = AMWMistletoeBouquetHologram::StaticClass();

	// Standard actor buildable for full replication, save persistence, and dismantle refund.
	mManagedByLightweightBuildableSubsystem = false;

	// Soft Clearance: allows hanging near/overlapping other structures without blocking placement.
	// Matches SM_MistletoeBouquet convention (2.5x BuildScale3D):
	//   X in [0, 60 cm]     (thickness, back flush at X = 0, front/bow in +X)
	//   Y in [-60, 60 cm]   (width ~120 cm, centered at Y = 0)
	//   Z in [-162.5, 0 cm] (length ~148-162.5 cm, stem tie pivot at Z = 0, foliage hanging in -Z)
	FFGClearanceData SoftClearance;
	SoftClearance.Type = EClearanceType::CT_Soft;
	SoftClearance.SoftClearanceResponse = ESoftClearanceOverlapResponse::SCOR_IgnoreBothSoft;
	SoftClearance.ClearanceBox = FBox(FVector(0.0f, -60.0f, -162.5f), FVector(60.0f, 60.0f, 0.0f));
	SoftClearance.RelativeTransform = FTransform::Identity;
	SoftClearance.ExcludeForSnapping = true;
	mClearanceData.Add(SoftClearance);

	// Mesh is assigned in the Build_* Blueprint.
	BouquetMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BouquetMesh"));
	if (USceneComponent* Root = GetRootComponent())
	{
		BouquetMeshComponent->SetupAttachment(Root);
	}
	else
	{
		SetRootComponent(BouquetMeshComponent);
	}
}
