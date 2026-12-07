#include "MistletoeWreath.h"
#include "MWStrings.h"

DEFINE_LOG_CATEGORY(LogMistletoeWreath);

#define LOCTEXT_NAMESPACE "FMistletoeWreathModule"

void FMistletoeWreathModule::StartupModule()
{
	MW::Strings::Register();
}

void FMistletoeWreathModule::ShutdownModule()
{
	MW::Strings::Unregister();
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FMistletoeWreathModule, MistletoeWreath)
