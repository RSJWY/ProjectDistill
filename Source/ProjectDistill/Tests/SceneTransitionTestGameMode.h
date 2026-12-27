#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "SceneTransitionTestGameMode.generated.h"

class SWidget;

/** Project-only interactive fixture; no test UI or maps belong to the reusable plugin. */
UCLASS()
class ASceneTransitionTestHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UFUNCTION()
	void RequestFailed(const FString& Map, const FString& Reason);
	TSharedPtr<SWidget> Panel;
	FString Status;
};

UCLASS()
class ASceneTransitionTestGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ASceneTransitionTestGameMode();
};
