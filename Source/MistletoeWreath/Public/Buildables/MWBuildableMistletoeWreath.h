#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "MWBuildableMistletoeWreath.generated.h"

class AFGHologram;
class UStaticMeshComponent;

/**
 * Purely decorative buildable Mistletoe Wreath that can be mounted on any surface
 * (walls, ceilings, pillars, foundations) with Soft Clearance.
 *
 * Uses standard AFGBuildable replication, save persistence, and dismantle refund
 * (refunds 1 Mistletoe Wreath via its build recipe).
 */
UCLASS(Blueprintable)
class MISTLETOEWREATH_API AMWBuildableMistletoeWreath : public AFGBuildable
{
	GENERATED_BODY()

public:
	AMWBuildableMistletoeWreath();

	/** Returns the decorative wreath mesh component. */
	FORCEINLINE UStaticMeshComponent* GetWreathMeshComponent() const { return WreathMeshComponent; }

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
	/** Pure decoration placeholder static mesh (no lights, no emissive/glow). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MistletoeWreath")
	TObjectPtr<UStaticMeshComponent> WreathMeshComponent;
};
