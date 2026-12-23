#include "Falcon.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Camera/CameraActor.h"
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
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Stage=0,Wait=8,Frozen=0.,Stored=FVector(),Angle=0.f,Limit=FPlatformTime::Seconds()+120]() mutable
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
        const auto& F=P.Flight;
        const FVector Pos(F.P.x,F.P.y,F.P.z);
        auto Key=[PC](FKey K,EInputEvent Event)
        {
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Pressed?1.f:0.f));
        };
        auto Tap=[&](FKey K){ Key(K,IE_Pressed); Key(K,IE_Released); };
        auto Mouse=[PC](FKey K,float Delta)
        {
            auto Axis=FInputKeyEventArgs::CreateSimulated(K,IE_Axis,Delta);
            Axis.NumSamples=1;
            Axis.DeltaTime=1.f/60;
            PC->InputKey(Axis);
        };
        auto CheckHeading=[&]()
        {
            const auto V=F.Velocity;
            const auto Direction=FVector(V.z,V.x,V.y).GetSafeNormal();
            const double Alignment=Direction.Dot(Mode->Eye->GetActorForwardVector());
            UE_LOG(LogTemp,Display,TEXT("MouseFlight yaw=%.4f pitch=%.4f speed=%.2f alignment=%.7f"),
                F.Yaw,F.Pitch,peregrine::len(V),Alignment);
            TestTrue(TEXT("Velocity aligned with actual camera"),Alignment>.99999);
        };
        Wait=Mode->Frame+4;
        switch(Stage)
        {
        case 0:
            TestTrue(TEXT("Free on load, without autoplay"),P.Free && !F.Hits && peregrine::len(F.Velocity)<.001f);
            TestTrue(TEXT("Live sound"),Mode->Mix.IsValid() && !Mode->Sound);
            Stored=Pos;
            Mode->Time=38;
            break;
        case 1:
        {
            TestTrue(TEXT("No 37s reset or idle drift"),Pos.Equals(Stored,.01) && Mode->Time>38);
            Mouse(EKeys::MouseX,32);
            break;
        }
        case 2:
            TestTrue(TEXT("Mouse steers without moving"),F.Yaw>.001f && Pos.Equals(Stored,.01));
            Key(EKeys::D,IE_Pressed); Key(EKeys::E,IE_Pressed); Key(EKeys::F,IE_Pressed);
            Tap(EKeys::B); Tap(EKeys::One);
            break;
        case 3:
            if(Pos.X-Stored.X<28) return false;
            TestTrue(TEXT("Cross the old walls in two dimensions"),F.Hits==0 && Pos.Y-Stored.Y>22 && P.StrokeMix>.5 && Mode->ShowBounds);
            Key(EKeys::D,IE_Released); Key(EKeys::E,IE_Released); Key(EKeys::F,IE_Released);
            Tap(EKeys::B); Tap(EKeys::Zero); Key(EKeys::Right,IE_Pressed);
            Frozen=Mode->Time;
            break;
        case 4:
            if(Mode->Time-Frozen<.92) return false;
            Key(EKeys::Right,IE_Released);
            break;
        case 5:
            TestTrue(TEXT("Player can look elsewhere"),F.Yaw>1 && !F.Hits);
            Stored=Pos; Angle=F.Yaw;
            break;
        case 6:
            TestTrue(TEXT("No recentring on release"),Stored.Equals(Pos,.01) && FMath::Abs(Angle-F.Yaw)<.001);
            Tap(EKeys::SpaceBar);
            break;
        case 7:
            Frozen=Mode->Time;
            break;
        case 8:
            TestTrue(TEXT("Paused"),Mode->Hold && Mode->Time==Frozen);
            Tap(EKeys::SpaceBar);
            Mode->Pilot->Reset(4);
            Key(EKeys::W,IE_Pressed); Key(EKeys::LeftShift,IE_Pressed);
            break;
        case 9:
            if(!F.Face) return false;
            TestTrue(TEXT("Only at north edge"),F.Face==2 && F.P.z>1599 && F.P.z<=1600);
            break;
        case 10:
            if(F.Face || F.P.z>1550) return false;
            TestTrue(TEXT("Turn into open world"),F.Hits==1 && F.Forward().z<-.9f);
            Key(EKeys::W,IE_Released); Key(EKeys::LeftShift,IE_Released); Tap(EKeys::R);
            break;
        case 11:
            TestTrue(TEXT("Reset is stationary"),P.Free && !F.Hits && !F.Face && F.P.z==-145);
            Tap(EKeys::Z);
            break;
        case 12:
            TestTrue(TEXT("Cloud launch"),F.P.y>800 && !F.Hits);
            Tap(EKeys::X);
            break;
        case 13:
            TestTrue(TEXT("River launch"),F.P.y<10 && !F.Hits);
            Tap(EKeys::C);
            break;
        case 14:
            TestTrue(TEXT("Falls launch"),F.P.z==365 && !F.Hits);
            Tap(EKeys::R);
            break;
        case 15:
            Stored=Pos;
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Mouse(EKeys::MouseY,235);
            Mouse(EKeys::MouseX,-172);
            break;
        case 16:
            CheckHeading();
            TestTrue(TEXT("Left mouse flies up and left"),F.Pitch>0 && F.Yaw<0 && Pos.Y>Stored.Y);
            Mouse(EKeys::MouseY,-311);
            Mouse(EKeys::MouseX,460);
            break;
        case 17:
            CheckHeading();
            TestTrue(TEXT("Mouse dive right"),F.Pitch<0 && F.Yaw>0);
            Key(EKeys::LeftMouseButton,IE_Released);
            Tap(EKeys::RightMouseButton);
            break;
        case 18:
            TestTrue(TEXT("Mouse cruise engaged"),Mode->Cruise);
            CheckHeading();
            Tap(EKeys::RightMouseButton);
            Frozen=Mode->Time;
            break;
        default:
            if (Mode->Time-Frozen<.9) return false;
            TestTrue(TEXT("Cruise off and stopped"),!Mode->Cruise && peregrine::len(F.Velocity)<.04f);
            return true;
        }
        ++Stage;
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
