#include "Holograms/MWMistletoeWreathHologram.h"

AMWMistletoeWreathHologram::AMWMistletoeWreathHologram()
{
	// Allow placement on any surface orientation (walls, ceilings, pillars, foundations, slopes).
	mNeedsValidFloor = false;
	mMaxPlacementFloorAngle = 90.0f;
	mCanSnapWithAttachmentPoints = false;
	mMustSnapToAttachmentPoint = false;
	mUseBuildClearanceOverlapSnapp = false;
}

FRotator AMWMistletoeWreathHologram::ComputeSurfaceAlignedRotation(const FVector& SurfaceNormal, float RollDegrees)
{
	const FVector Normal = SurfaceNormal.IsNearlyZero() ? FVector::ForwardVector : SurfaceNormal.GetSafeNormal();
	const FVector ReferenceUp = (FMath::Abs(Normal.Z) > 0.98f) ? FVector::ForwardVector : FVector::UpVector;

	const FQuat BaseQuat = FRotationMatrix::MakeFromXZ(Normal, ReferenceUp).ToQuat();
	const FQuat RollQuat(Normal, FMath::DegreesToRadians(RollDegrees));
	return (RollQuat * BaseQuat).Rotator();
}

bool AMWMistletoeWreathHologram::IsValidHitResult(const FHitResult& hitResult) const
{
	return hitResult.bBlockingHit;
}

bool AMWMistletoeWreathHologram::TrySnapToActor(const FHitResult& hitResult)
{
	// Always use free surface-normal placement rather than foundation/wall grid snapping.
	return false;
}

void AMWMistletoeWreathHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
{
	const FRotator AlignedRotation = ComputeSurfaceAlignedRotation(
		hitResult.ImpactNormal,
		static_cast<float>(GetScrollRotateValue()));

	SetActorLocationAndRotation(hitResult.ImpactPoint, AlignedRotation);
}

void AMWMistletoeWreathHologram::ScrollRotate(int32 delta, int32 step)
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

int32 AMWMistletoeWreathHologram::GetRotationStep() const
{
	return DefaultRotationStepDegrees;
}

void AMWMistletoeWreathHologram::CheckValidFloor()
{
	// Intentionally no-op: the wreath mounts on any surface regardless of slope or verticality.
}
