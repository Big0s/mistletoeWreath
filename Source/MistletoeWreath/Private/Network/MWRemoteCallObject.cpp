#include "Network/MWRemoteCallObject.h"

#include "Blueprint/UserWidget.h"
#include "Commands/MWConsoleCommands.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGHUD.h"
#include "FGPlayerController.h"
#include "FGPushNotificationWidget.h"
#include "Foliage/MWMistletoeFoliage.h"
#include "MistletoeWreath.h"
#include "Net/UnrealNetwork.h"
#include "Styling/SlateBrush.h"
#include "UI/FGGameUI.h"
#include "UObject/UnrealType.h"

void UMWRemoteCallObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UMWRemoteCallObject, bDummyReplicated);
}

bool UMWRemoteCallObject::Server_SpawnMistletoe_Validate(const FVector& Location, const FRotator& Rotation)
{
	if (Location.ContainsNaN() || Rotation.ContainsNaN())
	{
		return false;
	}

	constexpr double MaxSpawnCoordinate = 10000000.0;
	if (Location.SizeSquared() > FMath::Square(MaxSpawnCoordinate))
	{
		return false;
	}

	return true;
}

void UMWRemoteCallObject::Server_SpawnMistletoe_Implementation(const FVector& Location, const FRotator& Rotation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogMistletoeWreath, Warning, TEXT("Server_SpawnMistletoe: World is null; cannot spawn mistletoe."));
		return;
	}

	if (!FMWConsoleCommands::AreCheatCommandsAllowed(World, GetOwnerPlayerController()))
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("Server_SpawnMistletoe: Rejected request because cheat/debug commands are disabled on the server."));
		return;
	}

	SpawnMistletoeOnServer(World, Location, Rotation);
}

bool UMWRemoteCallObject::ConfigureNotificationWidget(
	UFGPushNotificationWidget* Widget,
	const FText& Title,
	const FText& Description,
	UTexture2D* IconTexture,
	double DurationSeconds,
	UObject* Instigator)
{
	if (!Widget)
	{
		return false;
	}

	UClass* WidgetClass = Widget->GetClass();
	bool bSetTitle = false;
	bool bSetDescription = false;

	if (FTextProperty* TitleProp = FindFProperty<FTextProperty>(WidgetClass, TEXT("mTitle")))
	{
		TitleProp->SetPropertyValue_InContainer(Widget, Title);
		bSetTitle = true;
	}
	if (FTextProperty* DescProp = FindFProperty<FTextProperty>(WidgetClass, TEXT("mDescription")))
	{
		DescProp->SetPropertyValue_InContainer(Widget, Description);
		bSetDescription = true;
	}
	if (FObjectProperty* IconProp = FindFProperty<FObjectProperty>(WidgetClass, TEXT("mIcon")))
	{
		IconProp->SetObjectPropertyValue_InContainer(Widget, IconTexture);
	}
	if (FNumericProperty* DurationProp = FindFProperty<FNumericProperty>(WidgetClass, TEXT("mDuration")))
	{
		if (DurationProp->IsFloatingPoint())
		{
			DurationProp->SetFloatingPointPropertyValue(DurationProp->ContainerPtrToValuePtr<void>(Widget), DurationSeconds);
		}
	}
	if (FObjectProperty* InstigatorProp = FindFProperty<FObjectProperty>(WidgetClass, TEXT("mInstigator")))
	{
		InstigatorProp->SetObjectPropertyValue_InContainer(Widget, Instigator);
	}

	return bSetTitle && bSetDescription;
}

void UMWRemoteCallObject::Client_ShowUnlockNotification_Implementation(
	const FText& Title,
	const FText& Description,
	const FString& IconAssetPath)
{
	if (Title.IsEmpty() || IsRunningDedicatedServer())
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	AFGPlayerController* OwnerPC = GetOwnerPlayerController();
	if (!OwnerPC || !OwnerPC->IsLocalController())
	{
		return;
	}

	UFGGameUI* GameUI = OwnerPC->GetGameUI();
	if (!GameUI)
	{
		if (AFGHUD* Hud = Cast<AFGHUD>(OwnerPC->GetHUD()))
		{
			GameUI = Hud->GetGameUI();
		}
	}
	if (!GameUI)
	{
		UE_LOG(LogMistletoeWreath, Warning, TEXT("Client_ShowUnlockNotification: GameUI is null; cannot push HUD toast."));
		return;
	}

	UClass* NotificationWidgetClass = LoadClass<UFGPushNotificationWidget>(
		nullptr,
		DefaultHudNotificationWidgetClassPath);
	if (!NotificationWidgetClass)
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("Client_ShowUnlockNotification: Failed to load %s."),
			DefaultHudNotificationWidgetClassPath);
		return;
	}

	UFGPushNotificationWidget* NotificationWidget = CreateWidget<UFGPushNotificationWidget>(
		OwnerPC,
		NotificationWidgetClass);
	if (!NotificationWidget)
	{
		UE_LOG(LogMistletoeWreath, Warning, TEXT("Client_ShowUnlockNotification: Failed to create BPW_HUDNotification_Default widget."));
		return;
	}

	UTexture2D* IconTexture = !IconAssetPath.IsEmpty()
		? LoadObject<UTexture2D>(nullptr, *IconAssetPath)
		: nullptr;

	ConfigureNotificationWidget(
		NotificationWidget,
		Title,
		Description,
		IconTexture,
		DefaultNotificationDurationSeconds,
		OwnerPC);

	// PushNotificationWidget adds the widget to BP_GameUI::mHUDNotificationContainer (UVerticalBox),
	// triggering Event Construct -> SetTitle/SetDescription/SetIcon, AnimShow slide-in, and auto-dismiss timer.
	GameUI->PushNotificationWidget(NotificationWidget);

	// BPW_HUDNotification_Default tints mIconObject FICSIT orange by default (for monochrome icons).
	// Reset tint to white so full-color item icons render in their true colors.
	if (IconTexture)
	{
		if (FObjectProperty* IconImageProp = FindFProperty<FObjectProperty>(NotificationWidget->GetClass(), TEXT("mIconObject")))
		{
			if (UImage* IconImage = Cast<UImage>(IconImageProp->GetObjectPropertyValue_InContainer(NotificationWidget)))
			{
				FSlateBrush Brush = IconImage->GetBrush();
				Brush.TintColor = FSlateColor(FLinearColor::White);
				IconImage->SetBrush(Brush);
			}
		}
	}

	UE_LOG(
		LogMistletoeWreath,
		Log,
		TEXT("Client_ShowUnlockNotification: Pushed native HUD toast '%s' (Icon=%s)."),
		*Title.ToString(),
		IconTexture ? *IconTexture->GetName() : TEXT("None"));
}

AMWMistletoeFoliage* UMWRemoteCallObject::SpawnMistletoeOnServer(
	UWorld* World,
	const FVector& Location,
	const FRotator& Rotation)
{
	if (!World)
	{
		UE_LOG(LogMistletoeWreath, Warning, TEXT("SpawnMistletoeOnServer: World is null."));
		return nullptr;
	}

	if (World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogMistletoeWreath, Warning, TEXT("SpawnMistletoeOnServer: Refusing to spawn on client."));
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AMWMistletoeFoliage* Spawned = World->SpawnActor<AMWMistletoeFoliage>(
		AMWMistletoeFoliage::StaticClass(),
		Location,
		Rotation,
		SpawnParams);

	if (Spawned)
	{
		UE_LOG(
			LogMistletoeWreath,
			Log,
			TEXT("SpawnMistletoe: Spawned %s at %s (rot %s)."),
			*Spawned->GetName(),
			*Location.ToCompactString(),
			*Rotation.ToCompactString());
	}
	else
	{
		UE_LOG(
			LogMistletoeWreath,
			Warning,
			TEXT("SpawnMistletoe: Failed to spawn AMWMistletoeFoliage at %s."),
			*Location.ToCompactString());
	}

	return Spawned;
}
