#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "MWBuildableMistletoeBouquet.generated.h"

class AFGHologram;
class UStaticMeshComponent;

/**
 * Purely decorative buildable Mistletoe Bouquet that can be mounted on any surface
 * (ceilings, walls, floors, slopes) using a 3-mode orientation hologram with Soft Clearance.
 *
 * Local coordinate & pivot convention (shared with AMWMistletoeBouquetHologram and SM_MistletoeBouquet):
 * - Pivot (0, 0, 0): top stem tie / bow mounting point, flush with the back mounting plane (X = 0).
 * - Local +X: front of the bouquet (bow & decorative face), extending X in [0, +24 cm].
 * - Local +/-Y: left-right fan width, centered at Y = 0, extending Y in [-24, +24 cm] (~48 cm wide).
 * - Local -Z: bouquet length from stem tie (Z = 0) down to leafy tips (Z = -65 cm).
 *
 * Uses standard AFGBuildable replication, save persistence, and dismantle refund
 * (refunds 1 Mistletoe Bouquet via its build recipe).
 */
UCLASS(Blueprintable)
class MISTLETOEWREATH_API AMWBuildableMistletoeBouquet : public AFGBuildable
{
	GENERATED_BODY()

public:
	AMWBuildableMistletoeBouquet();

	/** Returns the decorative bouquet mesh component. */
	FORCEINLINE UStaticMeshComponent* GetBouquetMeshComponent() const { return BouquetMeshComponent; }

	/** Returns whether this buildable is managed by the lightweight buildable subsystem. */
	FORCEINLINE bool IsManagedByLightweightBuildableSubsystem() const { return mManagedByLightweightBuildableSubsystem != 0; }

	/** Returns the configured hologram class for this buildable. */
	FORCEINLINE TSubclassOf<AFGHologram> GetConfiguredHologramClass() const { return mHologramClass; }

	/** Returns the configured display name of this buildable. */
	FORCEINLINE const FText& GetConfiguredDisplayName() const { return mDisplayName; }

	/** Returns the configured description of this buildable. */
	FORCEINLINE const FText& GetConfiguredDescription() const { return mDescription; }

	/** Returns the configured clearance boxes for this buildable. */
	FORCEINLINE const TArray<FFGClearanceData>& GetConfiguredClearanceData() const { return mClearanceData; }

protected:
	/** Pure decoration static mesh (no lights, no emissive/glow). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MistletoeWreath")
	TObjectPtr<UStaticMeshComponent> BouquetMeshComponent;
};
