#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MWConfigLibrary.generated.h"

/**
 * C++ and Blueprint helper functions for querying the Satisfactory FICSMAS
 * seasonal event state for Mistletoe Wreath.
 */
UCLASS()
class MISTLETOEWREATH_API UMWConfigLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Returns true if the FICSMAS (EEvents::EV_Christmas) seasonal event is currently active
	 * according to AFGEventSubsystem in the given world. Also the answer for "can mistletoe spawn now"
	 * (strictly while the FICSMAS seasonal event is active, matching vanilla FICSMAS).
	 * Does not check whether the event subsystem has begun play; startup-sensitive callers use TryGetFicsmasEventActive.
	 */
	UFUNCTION(BlueprintPure, Category = "MistletoeWreath|Config", meta = (WorldContext = "WorldContext"))
	static bool IsFicsmasEventActive(const UObject* WorldContext);

	/**
	 * Like IsFicsmasEventActive, but reports whether the answer is trustworthy yet.
	 * Returns false (state unknown) when the event subsystem is missing or has not begun play,
	 * so callers do not treat a startup glitch as "FICSMAS inactive".
	 * C++ only: intentionally not exposed to Blueprints.
	 */
	static bool TryGetFicsmasEventActive(const UObject* WorldContext, bool& bOutActive);
};
