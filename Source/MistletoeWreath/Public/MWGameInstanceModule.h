#pragma once

#include "CoreMinimal.h"
#include "Module/GameInstanceModule.h"
#include "MWGameInstanceModule.generated.h"

/**
 * Root SML GameInstanceModule for Mistletoe Wreath.
 * Automatically discovered by SML because bRootModule is true.
 */
UCLASS()
class MISTLETOEWREATH_API UMWGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()

public:
	UMWGameInstanceModule();

	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
