#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGBuildableHologram.h"
#include "MWMistletoeWreathHologram.generated.h"

/**
 * Any-surface hologram for AMWBuildableMistletoeWreath.
 * Aligns local +X to the hit surface normal (walls, ceilings, pillars, foundations, slopes)
 * and allows rotating in-plane around the surface normal via scroll wheel.
 */
UCLASS()
class MISTLETOEWREATH_API AMWMistletoeWreathHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	static constexpr int32 DefaultRotationStepDegrees = 15;

	AMWMistletoeWreathHologram();

	/**
	 * Pure helper computing a world rotation whose local +X axis aligns with SurfaceNormal
	 * and rotated in-plane by RollDegrees around SurfaceNormal.
	 * Uses a safe pole fallback when |SurfaceNormal.Z| > 0.98 (floor/ceiling).
	 */
	UFUNCTION(BlueprintPure, Category = "MistletoeWreath|Hologram")
	static FRotator ComputeSurfaceAlignedRotation(const FVector& SurfaceNormal, float RollDegrees);

	//~ Begin AFGHologram Interface
	virtual bool IsValidHitResult(const FHitResult& hitResult) const override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual void SetHologramLocationAndRotation(const FHitResult& hitResult) override;
	virtual void ScrollRotate(int32 delta, int32 step) override;
	//~ End AFGHologram Interface

protected:
	//~ Begin AFGBuildableHologram Interface
	virtual int32 GetRotationStep() const override;
	virtual void CheckValidFloor() override;
	//~ End AFGBuildableHologram Interface
};
