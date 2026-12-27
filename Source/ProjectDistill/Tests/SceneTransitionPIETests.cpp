#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Editor.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Scene/SceneTransitionSubsystem.h"
#include "Scene/SceneLoadingSettings.h"
#include "Widgets/SWindow.h"

namespace
{
bool HasLoadingScreen(const TSharedRef<SWidget>& Widget)
{
	if (Widget->GetTypeAsString() == TEXT("SSceneLoadingScreen")) { return true; }
	FChildren* Children = Widget->GetChildren();
	for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
	{
		if (HasLoadingScreen(Children->GetChildAt(Index))) { return true; }
	}
	return false;
}

class FCheckPIELoadingScreen : public IAutomationLatentCommand
{
public:
	explicit FCheckPIELoadingScreen(FAutomationTestBase* InTest) : Test(InTest) {}
	virtual bool Update() override
	{
		if (FPlatformTime::Seconds() - Started > 60)
		{
			Test->AddError(TEXT("Timed out waiting for PIE loading screen and map travel."));
			return true;
		}
		UWorld* World = GEditor->PlayWorld;
		if (!World || !World->HasBegunPlay()) { return false; }
		UGameViewportClient* Viewport = World->GetGameInstance()->GetGameViewportClient();
		if (!Viewport || !Viewport->GetWindow().IsValid()) { return false; }
		const TSharedRef<SWindow> Window = Viewport->GetWindow().ToSharedRef();
		USceneTransitionSubsystem* Subsystem = World->GetGameInstance()->GetSubsystem<USceneTransitionSubsystem>();
		if (!bRequested)
		{
			OriginalInstance = World->GetGameInstance();
			Test->TestFalse(TEXT("PIE missing map rejected"), Subsystem->OpenMap(TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Tests/Missing.Missing")))));
			Test->TestFalse(TEXT("Rejected request creates no overlay"), HasLoadingScreen(Window));
			const TSoftObjectPtr<UWorld> Destination(FSoftObjectPath(TEXT("/Game/Tests/SceneTransition/Transition_B.Transition_B")));
			RequestedAt = FPlatformTime::Seconds();
			if (!Test->TestTrue(TEXT("PIE travel accepted"), Subsystem->OpenMap(Destination))) { return true; }
			Test->TestTrue(TEXT("Loading page attached to actual editor window Slate tree"), HasLoadingScreen(Window));
			Test->TestFalse(TEXT("PIE duplicate request rejected"), Subsystem->OpenMap(Destination));
			bRequested = true;
			return false;
		}
		if (Subsystem->IsTransitioning())
		{
			Test->TestTrue(TEXT("Overlay remains attached throughout PIE travel"), HasLoadingScreen(Window));
			return false;
		}
		Test->TestEqual(TEXT("PIE actually arrived in B"), UWorld::RemovePIEPrefix(World->GetPackage()->GetName()), FString(TEXT("/Game/Tests/SceneTransition/Transition_B")));
		Test->TestTrue(TEXT("PIE GameInstance preserved"), OriginalInstance.Get() == World->GetGameInstance());
		Test->TestFalse(TEXT("PIE loading overlay removed on completion"), HasLoadingScreen(Window));
		Test->TestTrue(TEXT("PIE minimum display time respected"),
			FPlatformTime::Seconds() - RequestedAt >= GetDefault<USceneLoadingSettings>()->MinimumDisplayTime - 0.1);
		return true;
	}
private:
	FAutomationTestBase* Test;
	double Started = FPlatformTime::Seconds();
	double RequestedAt = 0;
	bool bRequested = false;
	TWeakObjectPtr<UGameInstance> OriginalInstance;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSceneTransitionPIETest, "ProjectDistill.SceneTransition.PIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSceneTransitionPIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Tests/SceneTransition/Transition_A")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckPIELoadingScreen(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
