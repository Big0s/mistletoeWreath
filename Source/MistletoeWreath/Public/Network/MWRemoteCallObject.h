#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "MWRemoteCallObject.generated.h"

class AMWMistletoeFoliage;
class UFGPushNotificationWidget;
class UTexture2D;

/**
 * Remote Call Object for Mistletoe Wreath client/server RPCs.
 * Registered via UMWGameInstanceModule::RemoteCallObjects.
 */
UCLASS()
class MISTLETOEWREATH_API UMWRemoteCallObject : public UFGRemoteCallObject
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* DefaultHudNotificationWidgetClassPath =
		TEXT("/Game/FactoryGame/Interface/UI/InGame/HUDNotifications/BPW_HUDNotification_Default.BPW_HUDNotification_Default_C");
	static constexpr double DefaultNotificationDurationSeconds = 7.0;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server RPC invoked by a multiplayer client to spawn a temporary Mistletoe clump. */
	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SpawnMistletoe(const FVector& Location, const FRotator& Rotation);

	/** Client RPC invoked by the server to push a native Satisfactory HUD toast notification (icon, title, description). */
	UFUNCTION(Client, Reliable)
	void Client_ShowUnlockNotification(
		const FText& Title,
		const FText& Description,
		const FString& IconAssetPath);

	/**
	 * Populates ExposeOnSpawn Blueprint properties (mTitle, mDescription, mIcon, mDuration, mInstigator)
	 * on a BPW_HUDNotification_Default (UFGPushNotificationWidget) instance prior to PushNotificationWidget().
	 * Returns true if the core title/description properties were found and set.
	 */
	static bool ConfigureNotificationWidget(
		UFGPushNotificationWidget* Widget,
		const FText& Title,
		const FText& Description,
		UTexture2D* IconTexture,
		double DurationSeconds = DefaultNotificationDurationSeconds,
		UObject* Instigator = nullptr);

	/** Authority-only helper that spawns AMWMistletoeFoliage on the server. */
	static AMWMistletoeFoliage* SpawnMistletoeOnServer(
		UWorld* World,
		const FVector& Location,
		const FRotator& Rotation);

private:
	/** Required by Satisfactory's RCO replication system so the subobject replicates to clients. */
	UPROPERTY(Replicated)
	bool bDummyReplicated = true;
};
