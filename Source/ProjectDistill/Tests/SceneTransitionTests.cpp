#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Scene/SceneTransitionSubsystem.h"
#include "Scene/SceneLoadingSettings.h"
#include "MoviePlayer.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
UWorld* FindGameWorld()
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) { return Context.World(); }
	}
	return nullptr;
}

// State lives in the automation framework, surviving destruction of both test worlds.
class FSceneTravelRoundTrip : public IAutomationLatentCommand
{
public:
	explicit FSceneTravelRoundTrip(FAutomationTestBase* InTest) : Test(InTest), Started(FPlatformTime::Seconds()) {}
	virtual ~FSceneTravelRoundTrip() override
	{
		if (IsMoviePlayerEnabled())
		{
			GetMoviePlayer()->OnMoviePlaybackStarted().Remove(MovieStartedHandle);
			GetMoviePlayer()->OnMoviePlaybackFinished().Remove(MovieFinishedHandle);
		}
	}
	virtual bool Update() override
	{
		if (FPlatformTime::Seconds() - Started > 60)
		{
			Test->AddError(TEXT("Timed out waiting for the A -> B -> A round trip."));
			return true;
		}
		UWorld* World = FindGameWorld();
		if (!World || !World->GetGameInstance()) { return false; }
		USceneTransitionSubsystem* Subsystem = World->GetGameInstance()->GetSubsystem<USceneTransitionSubsystem>();
		if (Phase == 0)
		{
			if (!Test->TestTrue(TEXT("Rendered run requires MoviePlayer"), IsMoviePlayerEnabled())) { return true; }
			MovieStartedHandle = GetMoviePlayer()->OnMoviePlaybackStarted().AddLambda([this]
			{
				++ScreensStarted;
				ScreenStartedAt = FPlatformTime::Seconds();
			});
			MovieFinishedHandle = GetMoviePlayer()->OnMoviePlaybackFinished().AddLambda([this]
			{
				++ScreensFinished;
				Test->TestTrue(TEXT("Minimum loading screen duration respected"),
					FPlatformTime::Seconds() - ScreenStartedAt >= GetDefault<USceneLoadingSettings>()->MinimumDisplayTime - 0.1);
			});
			if (!Test->TestEqual(TEXT("Launch fixture A"), World->GetPackage()->GetName(), FString(TEXT("/Game/Tests/SceneTransition/Transition_A")))) { return true; }
			OriginalInstance = World->GetGameInstance();
			OriginalSubsystem = Subsystem;
			Test->TestFalse(TEXT("Null map rejected"), Subsystem->OpenMap({}));
			Test->TestFalse(TEXT("Missing map rejected"), Subsystem->OpenMap(Map(TEXT("Missing"))));
			Test->TestFalse(TEXT("Rejected requests leave subsystem idle"), Subsystem->IsTransitioning());
			if (!Test->TestTrue(TEXT("Map B accepted"), Subsystem->OpenMap(Map(TEXT("Transition_B"))))) { return true; }
			Test->TestTrue(TEXT("Busy immediately"), Subsystem->IsTransitioning());
			Test->TestFalse(TEXT("Duplicate rejected"), Subsystem->OpenMap(Map(TEXT("Transition_A"))));
			Test->TestTrue(TEXT("Duplicate does not cancel active travel"), Subsystem->IsTransitioning());
			Phase = 1;
			return false;
		}
		if (Subsystem->IsTransitioning()) { return false; }
		Test->TestTrue(TEXT("GameInstance survives travel"), OriginalInstance.Get() == World->GetGameInstance());
		Test->TestTrue(TEXT("Subsystem survives travel"), OriginalSubsystem.Get() == Subsystem);
		if (Phase == 1)
		{
			if (!Test->TestEqual(TEXT("Actually arrived at B"), World->GetPackage()->GetName(), FString(TEXT("/Game/Tests/SceneTransition/Transition_B")))) { return true; }
			if (!Test->TestTrue(TEXT("Return to A accepted"), Subsystem->OpenMap(Map(TEXT("Transition_A"))))) { return true; }
			Phase = 2;
			return false;
		}
		Test->TestEqual(TEXT("Actually returned to A"), World->GetPackage()->GetName(), FString(TEXT("/Game/Tests/SceneTransition/Transition_A")));
		Test->TestFalse(TEXT("Idle after round trip"), Subsystem->IsTransitioning());
		Test->TestEqual(TEXT("Loading screen started once per travel"), ScreensStarted, 2);
		Test->TestEqual(TEXT("Both loading screens finished"), ScreensFinished, 2);
		return true;
	}
private:
	static TSoftObjectPtr<UWorld> Map(const TCHAR* Name)
	{
		return TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("/Game/Tests/SceneTransition/%s.%s"), Name, Name)));
	}
	FAutomationTestBase* Test;
	double Started;
	int32 Phase = 0;
	int32 ScreensStarted = 0;
	int32 ScreensFinished = 0;
	double ScreenStartedAt = 0;
	FDelegateHandle MovieStartedHandle;
	FDelegateHandle MovieFinishedHandle;
	TWeakObjectPtr<UGameInstance> OriginalInstance;
	TWeakObjectPtr<USceneTransitionSubsystem> OriginalSubsystem;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSceneTransitionRoundTripTest, "ProjectDistill.SceneTransition.RoundTrip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FSceneTransitionRoundTripTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FSceneTravelRoundTrip(this));
	return true;
}
#endif
