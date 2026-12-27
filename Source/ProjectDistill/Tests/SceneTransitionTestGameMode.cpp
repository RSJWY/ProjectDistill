#include "SceneTransitionTestGameMode.h"
#include "Scene/SceneTransitionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

ASceneTransitionTestGameMode::ASceneTransitionTestGameMode()
{
	HUDClass = ASceneTransitionTestHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void ASceneTransitionTestHUD::BeginPlay()
{
	Super::BeginPlay();
	USceneTransitionSubsystem* Transition = GetGameInstance()->GetSubsystem<USceneTransitionSubsystem>();
	Transition->OnTransitionFailed.AddDynamic(this, &ThisClass::RequestFailed);
	const bool bIsA = GetWorld()->GetPackage()->GetName().EndsWith(TEXT("Transition_A"));
	const FString Destination = bIsA ? TEXT("/Game/Tests/SceneTransition/Transition_B.Transition_B")
		: TEXT("/Game/Tests/SceneTransition/Transition_A.Transition_A");
	Status = TEXT("Ready. PIE shows a viewport loading screen; Standalone uses MoviePlayer.");
	Panel = SNew(SBorder).Padding(48)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(10)
		[SNew(STextBlock).Text(FText::FromString(bIsA ? TEXT("SCENE TRANSITION / MAP A") : TEXT("SCENE TRANSITION / MAP B")))]
		+ SVerticalBox::Slot().AutoHeight().Padding(10)
		[SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Status); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(10)
		[SNew(SButton).Text(FText::FromString(TEXT("Open the other map"))).OnClicked_Lambda([this, Destination]
		{
			GetGameInstance()->GetSubsystem<USceneTransitionSubsystem>()->OpenMap(TSoftObjectPtr<UWorld>(FSoftObjectPath(Destination)));
			return FReply::Handled();
		})]
		+ SVerticalBox::Slot().AutoHeight().Padding(10)
		[SNew(SButton).Text(FText::FromString(TEXT("Try missing map (must stay here and show an error)"))).OnClicked_Lambda([this]
		{
			GetGameInstance()->GetSubsystem<USceneTransitionSubsystem>()->OpenMap(TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Tests/Missing.Missing"))));
			return FReply::Handled();
		})]
		+ SVerticalBox::Slot().AutoHeight().Padding(10)
		[SNew(SButton).Text(FText::FromString(TEXT("Send duplicate requests (second must be rejected)"))).OnClicked_Lambda([this, Destination]
		{
			USceneTransitionSubsystem* Subsystem = GetGameInstance()->GetSubsystem<USceneTransitionSubsystem>();
			Subsystem->OpenMap(TSoftObjectPtr<UWorld>(FSoftObjectPath(Destination)));
			const bool bSecondAccepted = Subsystem->OpenMap(TSoftObjectPtr<UWorld>(FSoftObjectPath(Destination)));
			UE_LOG(LogTemp, Display, TEXT("SceneTransition duplicate rejected: %s"), bSecondAccepted ? TEXT("NO") : TEXT("YES"));
			return FReply::Handled();
		})]
	];
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Panel.ToSharedRef());
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->SetInputMode(FInputModeUIOnly());
	}
}

void ASceneTransitionTestHUD::RequestFailed(const FString& Map, const FString& Reason)
{
	Status = Reason;
}

void ASceneTransitionTestHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetSubsystem<USceneTransitionSubsystem>()->OnTransitionFailed.RemoveDynamic(this, &ThisClass::RequestFailed);
	}
	if (Panel.IsValid() && GetWorld()->GetGameViewport())
	{
		GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
	Super::EndPlay(Reason);
}
