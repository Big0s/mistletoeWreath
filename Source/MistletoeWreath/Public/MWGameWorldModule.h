#pragma once

#include "CoreMinimal.h"
#include "Module/GameWorldModule.h"
#include "Templates/SubclassOf.h"
#include "MWGameWorldModule.generated.h"

/**
 * Root SML Game World Module for MistletoeWreath.
 * Automatically discovered by SML via bRootModule = true on both server and client.
 * The Blueprint schematics are resolved in the CONSTRUCTION phase (the mod pak is mounted by then) and SML registers
 * them together with the AWESOME Sink points DataTable (mResourceSinkItemPointsTable) during INITIALIZATION.
 */
class UFGSchematic;

UCLASS()
class MISTLETOEWREATH_API UMWGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()

public:
	UMWGameWorldModule();

	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

	/** Loads the Blueprint schematics from MWContentClasses into mSchematics (idempotent). */
	void ResolveContentClasses();

private:
	/** Keeps Research_XMas_1 loaded so its runtime-patched class default object is not unloaded by GC. */
	UPROPERTY(Transient)
	TSubclassOf<UFGSchematic> mPatchedFicsmasResearch;
};
