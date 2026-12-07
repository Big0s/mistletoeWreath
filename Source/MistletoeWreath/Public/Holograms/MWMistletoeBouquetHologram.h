#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGBuildableHologram.h"
#include "MWMistletoeBouquetHologram.generated.h"

/**
 * Placement orientation mode selected by AMWMistletoeBouquetHologram from ImpactNormal.Z.
 */
UENUM(BlueprintType)
enum class EMWBouquetPlacementMode : uint8
{
	/** Ceiling / underside surfaces (Normal.Z < -0.5): hangs vertically down (-Z), scroll rotates Yaw. */
	Ceiling,

	/** Walls / vertical or steep surfaces (|Normal.Z| <= 0.5): back flush on wall, front in +Normal, scroll tilts in-plane. */
	Wall,

	/** Floors / top or gently sloped surfaces (Normal.Z > 0.5): lies flat along surface, front in +Normal, scroll spins around Normal. */
	Floor
};

/**
 * 3-mode any-surface hologram for AMWBuildableMistletoeBouquet.
 *
 * Expects the bouquet mesh to follow the AMWBuildableMistletoeBouquet axis/pivot convention:
 * - Pivot (0, 0, 0) at stem tie / bow mounting point, back flush at X = 0.
 * - Local +X = front (bow side), Local -Z = hanging length down to foliage tips.
 */
UCLASS()
class MISTLETOEWREATH_API AMWMistletoeBouquetHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	static constexpr int32 DefaultRotationStepDegrees = 15;
	static constexpr float VerticalModeThreshold = 0.5f;

	AMWMistletoeBouquetHologram();

	/** Classifies a surface normal into Ceiling (Z < -0.5), Wall (|Z| <= 0.5), or Floor (Z > 0.5). */
	UFUNCTION(BlueprintPure, Category = "MistletoeWreath|Hologram")
	static EMWBouquetPlacementMode DeterminePlacementMode(const FVector& SurfaceNormal);

	/**
	 * Pure helper computing the world rotation for AMWBuildableMistletoeBouquet in all 3 modes:
	 * - Ceiling (Normal.Z < -0.5): Local +Z == World +Z (hangs vertically down in -Z regardless of ceiling slope),
	 *   ScrollDegrees rotates Yaw around World +Z.
	 * - Wall (|Normal.Z| <= 0.5): Local +X == Normal (bow faces outward), Local +Z starts upward along wall,
	 *   ScrollDegrees rotates in-plane around Normal.
	 * - Floor (Normal.Z > 0.5): Local +X == Normal (bow faces upward away from surface), bouquet lies along surface,
	 *   ScrollDegrees rotates around Normal.
	 */
	UFUNCTION(BlueprintPure, Category = "MistletoeWreath|Hologram")
	static FRotator ComputeBouquetPlacementRotation(const FVector& SurfaceNormal, float ScrollDegrees);

	/** Pure helper computing the full world placement transform (ImpactPoint + 3-mode rotation). */
	UFUNCTION(BlueprintPure, Category = "MistletoeWreath|Hologram")
	static FTransform ComputeBouquetPlacementTransform(
		const FVector& ImpactPoint,
		const FVector& ImpactNormal,
		float ScrollDegrees);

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
