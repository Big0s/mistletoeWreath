#pragma once

#include "CoreMinimal.h"

/**
 * Player-facing text of Blueprint content assets lives in one code-registered string table.
 * Keys and source texts are identical to the former NSLOCTEXT("MistletoeWreath", key, ...) entries,
 * so existing translations keep working. Never rename a key after release; add a new one instead.
 * Used by Content assets (Blueprint FText fields) and by the C++ constructors of AMWBuildable*. Those CDOs may be
 * built before StartupModule: the engine defers string-table find/load during CDO registration
 * (IStringTableEngineBridge::FScopedDeferFindOrLoad in ModuleManager), and FText::FromStringTable resolves lazily.
 *
 */
namespace MW::Strings
{
	/** Must match the literal id used in MWStrings.cpp (the text gatherer only reads literals). */
	inline const FName TableId = TEXT("MW_Strings");

	/** Registers the table (module startup). Safe to call more than once. */
	void Register();

	void Unregister();

	/** Text from the table. */
	FText Get(const TCHAR* Key);
}
