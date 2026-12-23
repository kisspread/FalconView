#include "Falcon.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "FalconSound.h"
#include "Flight/Pilot.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "PlayInEditorDataTypes.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFalconControlsTest, "FalconView.Flight.Controls",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FFalconControlsTest::RunTest(const FString&)
{
    if (!GEditor || GEditor->IsPlaySessionInProgress()) return false;
    FRequestPlaySessionParams Play;
    Play.GlobalMapOverride=TEXT("/Game/Falcon/Valley");
    GEditor->RequestPlaySession(Play);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Stage=0,Wait=40,Frozen=0.,Limit=FPlatformTime::Seconds()+120]() mutable
    {
        if (FPlatformTime::Seconds()>Limit)
        {
            AddError(FString::Printf(TEXT("Falcon PIE timeout at stage %d"),Stage));
            return true;
        }
        UWorld* W=GEditor->PlayWorld;
        auto* PC=W?W->GetFirstPlayerController():nullptr;
        auto* Mode=W?Cast<AFalconMode>(W->GetAuthGameMode()):nullptr;
        if (!PC || !Mode || Mode->Frame<Wait || !Mode->Pilot) return false;
        const auto& P = *Mode->Pilot;
        auto Key=[PC](FKey K,EInputEvent Event)
        {
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Pressed?1.f:0.f));
        };
        auto Tap=[&](FKey K){ Key(K,IE_Pressed); Key(K,IE_Released); };
        Wait=Mode->Frame+4;
        switch(Stage)
        {
        case 0:
            TestTrue(TEXT("Dynamic mix"),Mode->Mix.IsValid() && !Mode->Sound);
            Key(EKeys::W,IE_Pressed); Key(EKeys::F,IE_Pressed); Tap(EKeys::B); Tap(EKeys::One);
            break;
        case 1:
            TestTrue(TEXT("Throttle, wings, collision display"),P.Rate>1 && P.StrokeMix>0 && Mode->ShowBounds);
            Key(EKeys::W,IE_Released); Key(EKeys::F,IE_Released); Tap(EKeys::B); Tap(EKeys::SpaceBar);
            break;
        case 2:
            TestTrue(TEXT("Paused"),Mode->Hold && !Mode->ShowBounds);
            Frozen=Mode->Time;
            break;
        case 3:
            TestEqual(TEXT("Clock stopped"),Mode->Time,Frozen);
            Tap(EKeys::Right);
            break;
        case 4:
            TestTrue(TEXT("Seek resets deltas"),FMath::Abs(Mode->Time-Frozen-1)<.0001 && !P.Stroking);
            Tap(EKeys::SpaceBar); Tap(EKeys::Zero); Key(EKeys::D,IE_Pressed);
            break;
        case 5:
            if (!P.Face) return false;
            TestTrue(TEXT("Right wall"),P.Face==2 && P.Side<=2.851f);
            break;
        case 6:
            if (P.Face) return false;
            TestTrue(TEXT("Heading reversed"),P.Direction==-1 && P.Hits==1);
            Frozen=Mode->Time;
            break;
        case 7:
            TestTrue(TEXT("Travelling back on route"),Mode->Time<Frozen && P.Hits==1);
            Key(EKeys::D,IE_Released); Tap(EKeys::R);
            break;
        default:
            TestTrue(TEXT("Forward after restart"),P.Direction==1 && !P.Hits && !P.Face);
            return true;
        }
        ++Stage;
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
