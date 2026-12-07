#include "Holograms/MWMistletoeBouquetHologram.h"

AMWMistletoeBouquetHologram::AMWMistletoeBouquetHologram()
{
	// Allow placement on any surface orientation (ceilings, walls, pillars, foundations, slopes).
	mNeedsValidFloor = false;
	mMaxPlacementFloorAngle = 90.0f;
	mCanSnapWithAttachmentPoints = false;
	mMustSnapToAttachmentPoint = false;
	mUseBuildClearanceOverlapSnapp = false;
}

EMWBouquetPlacementMode AMWMistletoeBouquetHologram::DeterminePlacementMode(const FVector& SurfaceNormal)
{
	const FVector Normal = SurfaceNormal.IsNearlyZero() ? FVector::UpVector : SurfaceNormal.GetSafeNormal();
	if (Normal.Z < -(VerticalModeThreshold + KINDA_SMALL_NUMBER))
	{
		return EMWBouquetPlacementMode::Ceiling;
	}
	if (Normal.Z > (VerticalModeThreshold + KINDA_SMALL_NUMBER))
	{
		return EMWBouquetPlacementMode::Floor;
	}
	return EMWBouquetPlacementMode::Wall;
}

FRotator AMWMistletoeBouquetHologram::ComputeBouquetPlacementRotation(const FVector& SurfaceNormal, float ScrollDegrees)
{
	const FVector Normal = SurfaceNormal.IsNearlyZero() ? FVector::UpVector : SurfaceNormal.GetSafeNormal();
	const EMWBouquetPlacementMode Mode = DeterminePlacementMode(Normal);
	const float ScrollRadians = FMath::DegreesToRadians(ScrollDegrees);

	switch (Mode)
	{
	case EMWBouquetPlacementMode::Ceiling:
	{
		// Always hang vertically downward (-Z): Local +Z == World +Z, scroll rotates Yaw around World +Z.
		const FQuat YawQuat(FVector::UpVector, ScrollRadians);
		return YawQuat.Rotator();
	}
	case EMWBouquetPlacementMode::Wall:
	{
		// Back flush on wall (Local +X == Normal), bow at top (Local +Z projected Up), scroll tilts in-plane around Normal.
		const FQuat BaseQuat = FRotationMatrix::MakeFromXZ(Normal, FVector::UpVector).ToQuat();
		const FQuat RollQuat(Normal, ScrollRadians);
		return (RollQuat * BaseQuat).Rotator();
	}
	case EMWBouquetPlacementMode::Floor:
	default:
	{
		// Lies flat along surface (Local +X == Normal, bow facing outward), scroll spins around Normal.
		const FVector ReferenceAxis = (FMath::Abs(Normal.Z) > 0.98f) ? FVector::ForwardVector : FVector::UpVector;
		const FQuat BaseQuat = FRotationMatrix::MakeFromXZ(Normal, ReferenceAxis).ToQuat();
		const FQuat SpinQuat(Normal, ScrollRadians);
		return (SpinQuat * BaseQuat).Rotator();
	}
	}
}

FTransform AMWMistletoeBouquetHologram::ComputeBouquetPlacementTransform(
	const FVector& ImpactPoint,
	const FVector& ImpactNormal,
	float ScrollDegrees)
{
	const FRotator Rotation = ComputeBouquetPlacementRotation(ImpactNormal, ScrollDegrees);
	return FTransform(Rotation, ImpactPoint, FVector::OneVector);
}

bool AMWMistletoeBouquetHologram::IsValidHitResult(const FHitResult& hitResult) const
{
	return hitResult.bBlockingHit;
}

bool AMWMistletoeBouquetHologram::TrySnapToActor(const FHitResult& hitResult)
{
	// Always use free surface-normal 3-mode placement rather than foundation/wall grid snapping.
	return false;
}

void AMWMistletoeBouquetHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
{
	const FTransform PlacementTransform = ComputeBouquetPlacementTransform(
		hitResult.ImpactPoint,
		hitResult.ImpactNormal,
		static_cast<float>(GetScrollRotateValue()));

	SetActorLocationAndRotation(PlacementTransform.GetLocation(), PlacementTransform.Rotator());
}

void AMWMistletoeBouquetHologram::ScrollRotate(int32 delta, int32 step)
{
	const int32 EffectiveStep = (step > 0) ? step : DefaultRotationStepDegrees;
	int32 NewRotation = (GetScrollRotateValue() + (delta * EffectiveStep)) % 360;
	if (NewRotation < 0)
	{
		NewRotation += 360;
	}

	SetScrollRotateValue(NewRotation);
	SetIsChanged(true);
}

int32 AMWMistletoeBouquetHologram::GetRotationStep() const
{
	return DefaultRotationStepDegrees;
}

void AMWMistletoeBouquetHologram::CheckValidFloor()
{
	// Intentionally no-op: the bouquet mounts on any surface regardless of slope or verticality.
}
