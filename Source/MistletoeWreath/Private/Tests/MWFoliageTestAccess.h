#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Foliage/MWMistletoeFoliage.h"

/** Narrow test-only window into the foliage's protected state (declared as friend in the foliage header). */
struct FMWFoliageTestAccess
{
	static int32 CachedChainsawDropCount(const AMWMistletoeFoliage* Foliage) { return Foliage->CachedChainsawDropCount; }

	static void SimulateVehicleOverlap(AMWMistletoeFoliage* Foliage, AActor* Vehicle)
	{
		Foliage->HandleVehicleOverlapBegin(nullptr, Vehicle, nullptr, 0, false, FHitResult());
	}
};

#endif // WITH_DEV_AUTOMATION_TESTS
