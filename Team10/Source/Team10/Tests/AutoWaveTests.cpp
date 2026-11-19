#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Controller/T10PlayerController.h"
#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoWaveTest, "Team10.Wave.AutomaticProgression",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAutoWaveTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Team10.T10GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();
    AT10GameModeBase* GM = World->GetAuthGameMode<AT10GameModeBase>();
    AT10GameStateBase* GS = World->GetGameState<AT10GameStateBase>();
    if (!TestNotNull(TEXT("Game mode"), GM) || !TestNotNull(TEXT("Game state"), GS))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }
    GS->MaxWave = 5;
    auto ChangePhase = [GS](ET10GamePhase Phase)
    {
        const ET10GamePhase Previous = GS->Phase;
        GS->Phase = Phase;
        GS->OnPhaseChanged.Broadcast(Phase, Previous);
    };
    auto Advance = [World](float Seconds)
    {
        for (int32 Step = 0; Step < FMath::CeilToInt(Seconds / 0.05f); ++Step)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, 0.05f);
        }
    };
    TestTrue(TEXT("Starts preparing"), GS->GetPhase() == ET10GamePhase::Preparing);
    Advance(2.0f);
    TestEqual(TEXT("No early wave"), GS->GetCurrentWave(), 0);
    Advance(1.2f);
    TestEqual(TEXT("First wave starts without a button"), GS->GetCurrentWave(), 1);
    GM->NotifySpawnFinished();
    TestTrue(TEXT("Clear returns to preparation"), GS->GetPhase() == ET10GamePhase::Preparing);
    Advance(3.2f);
    TestEqual(TEXT("Next wave starts automatically"), GS->GetCurrentWave(), 2);
    TestTrue(TEXT("Automatic start resets wave elapsed time"), GS->GetWaveElapsedTime() < 1.0f);

    // Exercise the selection completion route without requiring a UI player.
    ChangePhase(ET10GamePhase::AugmentSelect);
    Advance(4.0f);
    TestEqual(TEXT("Selection blocks wave progression"), GS->GetCurrentWave(), 2);
    GM->CompleteAugmentSelect();
    Advance(3.2f);
    TestEqual(TEXT("Selection completion resumes waves"), GS->GetCurrentWave(), 3);

    GM->NotifySpawnFinished();
    GM->RequestStartWave();
    TestEqual(TEXT("Manual start resets wave elapsed time"), GS->GetWaveElapsedTime(), 0.0f);
    Advance(3.2f);
    TestEqual(TEXT("Manual start does not cause a second automatic start"), GS->GetCurrentWave(), 4);
    GM->NotifySpawnFinished();
    AT10PlayerController* Player = World->SpawnActor<AT10PlayerController>();
    TestNotNull(TEXT("Player controller for result pause"), Player);
    ChangePhase(ET10GamePhase::Defeat);
    TestTrue(TEXT("Defeat pauses the world and game state"), World->IsPaused() && GS->GetIsPaused());
    GM->RequestTogglePause();
    TestTrue(TEXT("Normal pause toggle cannot resume after defeat"), World->IsPaused());
    Advance(4.0f);
    TestTrue(TEXT("Defeat cancels queued start"), GS->GetPhase() == ET10GamePhase::Defeat);
    if (Player)
    {
        Player->SetPause(false);
    }
    GS->bIsPaused = false;
    GS->CurrentWave = 5;
    ChangePhase(ET10GamePhase::InWave);
    GM->NotifySpawnFinished();
    Advance(4.0f);
    TestTrue(TEXT("Final wave stays victorious"), GS->GetPhase() == ET10GamePhase::Victory);
    TestTrue(TEXT("Victory pauses the world and game state"), World->IsPaused() && GS->GetIsPaused());

    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}

#endif
