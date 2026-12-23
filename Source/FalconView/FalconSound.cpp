#include "FalconSound.h"

#include "Audio.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "DreamSFXGraphAsset.h"
#include "DreamSFXGraphInstance.h"
#include "DreamSFXLive.h"
#include "Engine/World.h"
#include "Flight/Pilot.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundBase.h"
#include "UObject/StrongObjectPtr.h"

namespace FalconAudio
{
    using namespace peregrine;
    constexpr int Rate = 48000;
    constexpr int Layers = 4;
    constexpr float Gain[Layers] = {.76f,.43f,.61f,.63f};
    const TCHAR* const Names[Layers] = {
        TEXT("falcon.slipstream"), TEXT("falcon.primaries"), TEXT("falcon.flock"), TEXT("falcon.whitewater")
    };

    struct FCall
    {
        int Bird = -1;
        float Age = 0, Hz = 790, Amp = 0, Pan = 0;
    };

    struct FListener
    {
        V LastEye{}, LastGull[gullCount]{};
        float LastBeat = 0, LastFold = 0, LastFan = 0;
        float Speed = 0, Lift = 0, Vapour = 0, Shelter = 0, Bank = 0, Tuck = 0;
        float Down = 0, Up = 0, FanL = 0, FanR = 0, Sweep = 0;
        float Pass = 0, PassPan = 0, River = 0, Spray = 0, Torrent = 0, Wall = 0, Stream = 0;
        FCall Call[2];

        void Flock(float T, const Sight& S, float Dt, bool Cut)
        {
            // One voice follows the lead gull. A second locks to the first
            // responding neighbour, so a change of nearest bird cannot tear a cry.
            Pass = PassPan = 0;
            float Energy = 0;
            float Distance[gullCount], Pan[gullCount], Closing[gullCount];
            for (int I=0; I<gullCount; ++I)
            {
                const Gull G = bird(T,I);
                const V Offset = G.pos-S.p;
                const float D = len(Offset);
                const V Unit = norm(Offset);
                const float Approach = Cut ? 0.f : dot(LastGull[I]-Offset,Unit)/Dt;
                LastGull[I] = Offset;
                Distance[I] = D;
                Pan[I] = .91f*dot(Unit,S.r);
                Closing[I] = Approach;
                const float Proximity = smooth(24,2,D);
                const float Pulse = .55f+.45f*fabsf(G.flap);
                const float Wake = sq(Proximity)*Pulse/(1+sq(D/6));
                Energy += Wake;
                PassPan += Wake * Pan[I];
            }
            if (T<=4.8f || T>=22.4f)
            {
                Call[0] = Call[1] = FCall{};
                return;
            }
            if (Energy>.0001f) PassPan /= Energy;
            Pass = clamp(sqrtf(Energy)*.97f);
            for (int N=0; N<2; ++N)
            {
                FCall& C = Call[N];
                if (C.Bird < 0)
                {
                    float Nearest = N ? 55.f : 23.f;
                    for (int I=N; I<(N ? gullCount : 1); ++I)
                    {
                        if (Distance[I] < Nearest && (Closing[I]>6 || Cut))
                        {
                            C.Bird = I;
                            Nearest = Distance[I];
                        }
                    }
                }
                if (C.Bird < 0) continue;
                const int I = C.Bird;
                const float D = Distance[I];
                const float U = C.Age / (N ? .335f : .475f);
                const float Contour = 564 + 322*smooth(0,.17f,U) - 313*smooth(.34f,1,U)
                    + 35*sinf(U*18) + 21*sinf(U*39);
                const float Doppler = clamp(343.f/(343.f-clamp(Closing[I],-106,106)),.73f,1.32f);
                C.Hz = Contour * (N ? 1.12f+.014f*I : 1.f)*Doppler;
                C.Pan = Pan[I];
                const float Env = band(0,.11f,.49f,1,U)*(.86f+.14f*sinf(U*10));
                C.Amp = Env*(N ? .69f : 1.f)/sqrtf(1+sq(D/17));
                C.Age += Dt;
                // Re-arm only after leaving the encounter.
                if (U>1 && D>75) C = FCall{};
            }
        }

        void Sample(const FFalconPilot& Pilot, float T, float Dt, bool Cut)
        {
            if (Cut) *this = FListener{};
            Dt = max(.0001f,Dt);
            const Sight S = Pilot.View(T);
            const V P = S.p;
            const V Velocity = Cut ? (position(T+.012f)-position(T-.012f))*(Pilot.Rate/.024f) : (P-LastEye)/Dt;
            LastEye = P;
            const V Wind = v(1.52f,-.12f,.47f);
            Speed = min(160.f,len(Velocity-Wind));
            Bank = sinf(S.bank);
            const auto L = Pilot.Wing(T,-1), R = Pilot.Wing(T,1);
            FanL = clamp(L.expose);
            FanR = clamp(R.expose);
            Tuck = L.tuck;
            const float Fan = .5f*(FanL+FanR);
            const float Stroke = Cut ? 0 : (L.beat-LastBeat)/(Dt*13.1f);
            const float Spread = Cut || fabsf(Fan-LastFan)>.32f ? 0 : fabsf(Fan-LastFan)/Dt;
            Sweep = Cut ? 0 : clamp(.34f*fabsf(Tuck-LastFold)/Dt+.105f*Spread);
            LastBeat = L.beat;
            LastFan = Fan;
            LastFold = Tuck;
            Down = clamp(-Stroke);
            Up = clamp(Stroke);
            Lift = clamp(.46f*fabsf(Bank)+.55f*Fan+.35f*Down);
            // Approximate low cloud and the plume in Cascade.ush without reading
            // a GPU texture back. Telephoto focus attenuates the listener's bed.
            const V Plume = (P-v(-29,697,-656))*v(.0068f,.0148f,.00683f);
            Vapour = max(band(333,386,636,715,P.y),smooth(1,.32f,len(Plume)));
            const float X = channel(P.z)-P.x;
            const float OverWater = smooth(breadth(P.z)+6,breadth(P.z)-3,fabsf(X));
            const float Ground = OverWater/(1+sq(P.y/6.3f));
            const float Foam = clamp(.54f+.36f*fbm(P.z*.059f,P.x*.074f,3));
            River = Ground*(.68f+.27f*Foam);
            Spray = Ground*Foam*clamp(Speed/57)*smooth(4,.8f,P.y);
            const V Pool = v(-41.57f,2,469.8f)-P;
            Torrent = smooth(143,15,len(Pool))/sqrtf(1+sq(len(Pool)/32));
            Wall = .84f*dot(norm(Pool),S.r);
            Stream = .42f*dot(norm(v(X,-6,0)),S.r);
            Shelter = max(.54f*Ground,.96f*smooth(.49f,.055f,S.lens));
            Flock(T+Pilot.FlockOffset,S,Dt,Cut);
        }

        void Values(int Layer, TArray<FDreamSFXValue>& Out) const
        {
            Out.Reset(8);
            auto Set = [&](const TCHAR* Name, float Value) { Out.Add({FName(Name),Value}); };
            switch (Layer)
            {
            case 0:
                Set(TEXT("speed"),Speed); Set(TEXT("bank"),Bank); Set(TEXT("tuck"),Tuck);
                Set(TEXT("lift"),Lift); Set(TEXT("vapour"),Vapour); Set(TEXT("shelter"),Shelter);
                break;
            case 1:
                Set(TEXT("down"),Down); Set(TEXT("up"),Up); Set(TEXT("fanL"),FanL);
                Set(TEXT("fanR"),FanR); Set(TEXT("sweep"),Sweep); Set(TEXT("draft"),clamp(Speed/103));
                break;
            case 2:
                Set(TEXT("leadHz"),Call[0].Hz); Set(TEXT("leadAmp"),Call[0].Amp); Set(TEXT("leadPan"),Call[0].Pan);
                Set(TEXT("replyHz"),Call[1].Hz); Set(TEXT("replyAmp"),Call[1].Amp); Set(TEXT("replyPan"),Call[1].Pan);
                Set(TEXT("pass"),Pass); Set(TEXT("passPan"),PassPan);
                break;
            case 3:
                Set(TEXT("river"),River); Set(TEXT("spray"),Spray); Set(TEXT("torrent"),Torrent);
                Set(TEXT("direction"),Wall); Set(TEXT("drift"),Stream);
                break;
            }
        }
    };

    FString Directory() { return FPaths::ProjectSavedDir()/TEXT("Sound"); }

    USoundBase* Source(int Index)
    {
        const FString Path = DreamSFX::V2::GraphPackageName(Names[Index]);
        return LoadObject<USoundBase>(nullptr,*(Path+TEXT(".")+FPaths::GetCleanFilename(Path)));
    }

    bool Save(const FString& Name, TConstArrayView<float> PCM, int Channels, int Hz)
    {
        if (PCM.IsEmpty() || Channels<=0 || Hz<=0) return false;
        TArray<int16> Data;
        Data.Reserve(PCM.Num());
        float Peak = 0;
        int Clips = 0;
        double Energy = 0;
        for (float X : PCM)
        {
            if (!FMath::IsFinite(X)) return false;
            Peak = max(Peak,fabsf(X));
            Clips += fabsf(X)>=1;
            Energy += double(X)*X;
            Data.Add(int16(clamp(X,-1,1)*32767));
        }
        TArray<uint8> Bytes;
        SerializeWaveFile(Bytes,reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*sizeof(int16),Channels,Hz);
        IFileManager::Get().MakeDirectory(*Directory(),true);
        UE_LOG(LogTemp,Display,TEXT("FalconMix file=%s frames=%d channels=%d rate=%d peak=%.5f rms=%.6f clips=%d"),
            *Name,PCM.Num()/Channels,Channels,Hz,Peak,FMath::Sqrt(Energy/PCM.Num()),Clips);
        return FFileHelper::SaveArrayToFile(Bytes,*(Directory()/Name)) && !Clips && Peak>.00001f;
    }
}

struct FFalconSound::FImpl
{
    TWeakObjectPtr<AActor> Owner;
    TStrongObjectPtr<UAudioComponent> Voices[FalconAudio::Layers];
    TArray<FDreamSFXValue> Values;
    FalconAudio::FListener Listener;
    bool Capture = false, Recording = false, Started = false, Paused = false;
    float NextReport = 0;
};

FFalconSound::FFalconSound() : Data(MakeUnique<FImpl>()) {}
FFalconSound::~FFalconSound() { Finish(); }

bool FFalconSound::Open(AActor& Owner, bool Record)
{
    using namespace FalconAudio;
    if (!Owner.GetWorld()->AllowAudioPlayback() || !Owner.GetWorld()->GetAudioDevice().IsValid())
        return false;
    Data->Owner = &Owner;
    Data->Capture = Record;
    for (int I=0; I<Layers; ++I)
    {
        auto* Graph = Source(I);
        if (!Graph)
        {
            UE_LOG(LogTemp,Error,TEXT("Missing %s. Run Scripts/BuildSound.ps1"),Names[I]);
            return false;
        }
        Graph->InitResources();
        auto* Voice = NewObject<UAudioComponent>(&Owner,NAME_None,RF_Transient);
        Data->Voices[I].Reset(Voice);
        Voice->bAutoActivate = false;
        Voice->bAllowSpatialization = false; // Each graph mixes its own stereo bearings.
        Voice->bStopWhenOwnerDestroyed = true;
        Voice->SetSound(Graph);
        Voice->SetVolumeMultiplier(Gain[I]);
        Voice->RegisterComponent();
    }
    return true;
}

void FFalconSound::Update(const FFalconPilot& Pilot, float Route, float DeltaSeconds, bool Cut)
{
    using namespace FalconAudio;
    if (!Data->Owner.IsValid()) return;
    if (Data->Capture && !Data->Recording)
    {
        auto Device = Data->Owner->GetWorld()->GetAudioDevice();
        if (Device.IsValid())
        {
            Device->StartRecording(nullptr,55);
            Data->Recording = true;
        }
    }
    auto& S = Data->Listener;
    S.Sample(Pilot,Route,DeltaSeconds,Cut);
    int Active = 0;
    for (int I=0; I<Layers; ++I)
    {
        S.Values(I,Data->Values);
        auto* Voice = Data->Voices[I].Get();
        if (!IsValid(Voice)) return;
        const bool Start = !Data->Started || (!Data->Paused && !Voice->IsPlaying());
        FString Error;
        if (!UDreamSFXLive::Drive(Voice,Data->Values,Error,Start ? FName(TEXT("idle")) : NAME_None,Start))
        {
            UE_LOG(LogTemp,Error,TEXT("FalconMix %s: %s"),Names[I],*Error);
            Finish();
            return;
        }
        if (Start && Data->Paused) Voice->SetPaused(true);
        Active += Voice->IsPlaying();
    }
    Data->Started = true;
    if (Cut || (Data->Recording && (Route>=Data->NextReport || S.Pass>.12f)))
    {
        UE_LOG(LogTemp,Display,TEXT("FalconMix t=%.3f active=%d speed=%.1f down=%.2f cry=%.2f wake=%.2f river=%.2f falls=%.2f"),
            Route,Active,S.Speed,S.Down,S.Call[0].Amp,S.Pass,S.River,S.Torrent);
        Data->NextReport = Route+.45f;
    }
}

void FFalconSound::Pause(bool Paused)
{
    Data->Paused = Paused;
    for (auto& V : Data->Voices) if (IsValid(V.Get())) V->SetPaused(Paused);
}

void FFalconSound::Solo(int32 Layer)
{
    for (int I=0; I<FalconAudio::Layers; ++I)
    {
        auto* V = Data->Voices[I].Get();
        if (IsValid(V)) V->AdjustVolume(.055f,Layer==0 || Layer==I+1 ? 1.f : .00001f);
    }
}

void FFalconSound::Finish()
{
    if (Data->Recording && Data->Owner.IsValid() && Data->Owner->GetWorld())
    {
        auto Device = Data->Owner->GetWorld()->GetAudioDevice();
        if (Device.IsValid())
        {
            float Ch=0, Hz=0;
            const auto& Audio = Device->StopRecording(nullptr,Ch,Hz);
            if (!FalconAudio::Save(TEXT("Device.wav"),MakeArrayView(Audio.GetData(),Audio.Num()),int(Ch),int(Hz)))
                UE_LOG(LogTemp,Error,TEXT("FalconMix device capture invalid"));
        }
    }
    Data->Recording = false;
    Data->Owner.Reset();
    for (auto& V : Data->Voices)
    {
        if (IsValid(V.Get()))
        {
            V->Stop();
            V->DestroyComponent();
        }
        V.Reset();
    }
}

static bool VerifyCorridor()
{
    using namespace peregrine;
    const auto& Box = FFalconCorridor::Get();
    int Cases = 0;
    // Approach all six faces, hold the triggering key through recovery and
    // check both containment and actual reverse travel, including hitches.
    for (float Dt : {1.f/120,1.f/30,.1f,.25f})
    {
        for (int Target : {-3,-2,-1,1,2,3})
        {
            FFalconPilot P;
            FFalconInput I;
            double T = Target==1 ? 36.7 : Target==-1 ? .3 : 23.;
            if (Target==-1) P.Direction=-1;
            if (FMath::Abs(Target)==2) I.Steer=Target*.5f;
            if (FMath::Abs(Target)==3) I.Climb=Target/3.f;
            const int StartDir = P.Direction;
            double Contact = -1, Clock = T;
            bool WrongFace = false;
            for (int J=0; J*Dt<4.4f; ++J)
            {
                P.Advance(T,Dt,I);
                if (P.Face)
                {
                    Contact=T;
                    WrongFace |= P.Face!=Target;
                }
                const FVector Centre(Box.Distance(T),P.Side,P.Height);
                const FBox Bird(Centre-Box.HalfBird,Centre+Box.HalfBird);
                const auto S = P.View(float(T));
                if (!Box.Bounds.ExpandBy(.0001).IsInsideOrOn(Bird.Min) ||
                    !Box.Bounds.ExpandBy(.0001).IsInsideOrOn(Bird.Max) ||
                    !FMath::IsFinite(dot(S.f,S.u)) || fabsf(len(S.f)-1)>.0002f ||
                    fabsf(dot(S.f,S.r))>.0002f || P.FlowTime(float(T))<=Clock) return false;
                Clock=P.FlowTime(float(T));
            }
            if (Contact<0 || WrongFace || P.Hits!=1 || P.Direction!=-StartDir || P.Face ||
                (T-Contact)*P.Direction<.45 || fabsf(P.Side)>.01f || fabsf(P.Height)>.01f)
            {
                UE_LOG(LogTemp,Error,TEXT("FalconBox target=%d dt=%.4f hits=%d dir=%d route=%.3f"),
                    Target,Dt,P.Hits,P.Direction,T);
                return false;
            }
            ++Cases;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FalconBox passed=%d length=%.2fm"),Cases,Box.Metres[Box.Last]);
    return true;
}

// NullRHI listening test and frame-locked export. No renderer or audio device
// is needed. Supply precisely the game controls for each 1/60 s of PCM.
bool FFalconSound::Proof()
{
    using namespace FalconAudio;
    constexpr int Frames = Rate/60;
    IFileManager::Get().MakeDirectory(*Directory(),true);
    if (!VerifyCorridor()) return false;
    for (int Test=0; Test<3; ++Test)
    {
        DreamSFX::V2::FGraphInstance Graphs[Layers];
        for (int I=0; I<Layers; ++I)
        {
            auto* Sound = Source(I);
            const auto* Asset = Sound ? FindObjectFast<UDreamSFXGraphAsset>(Sound,TEXT("DreamSFXGraph")) : nullptr;
            FString Error;
            if (!Asset || !Graphs[I].Prepare(Asset->GetGraph(),Rate,Error) || !Graphs[I].SetState(TEXT("idle")))
            {
                UE_LOG(LogTemp,Error,TEXT("FalconMix setup %s %s"),Names[I],*Error);
                return false;
            }
        }
        TArray<float> Stereo;
        TArray<FDreamSFXValue> Values;
        float Buffer[Frames*2];
        FalconAudio::FListener S;
        FFalconPilot Pilot;
        const bool Boundary = Test==2;
        double Route = Boundary ? 23. : 0.;
        FString Table = TEXT("seconds,route,speed,bank,fold,down,up,sweep,lead,reply,wake,pan,river,falls,airRms,wingRms,flockRms,waterRms\n");
        const double Start = FPlatformTime::Seconds();
        for (int Frame=0; Route<durationSeconds-1.e-6 && Frame<(Boundary ? 360 : 60*80); ++Frame)
        {
            S.Sample(Pilot,float(Route),1.f/60,Frame==0);
            Table += FString::Printf(TEXT("%.5f,%.5f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f"),
                Frame/60.,Route,S.Speed,S.Bank,S.Tuck,S.Down,S.Up,S.Sweep,S.Call[0].Amp,S.Call[1].Amp,S.Pass,S.PassPan,S.River,S.Torrent);
            const int At = Stereo.AddZeroed(Frames*2);
            for (int I=0; I<Layers; ++I)
            {
                S.Values(I,Values);
                for (const auto& V : Values)
                    if (!Graphs[I].SetInput(V.Name,V.Value)) return false;
                if (Graphs[I].Render(Buffer,Frames)!=Frames || Graphs[I].HasRenderError()) return false;
                double Energy = 0;
                for (int J=0; J<Frames*2; ++J)
                {
                    const float X = Buffer[J]*Gain[I];
                    Stereo[At+J] += X;
                    Energy += double(X)*X;
                }
                Table += FString::Printf(TEXT(",%.7f"),FMath::Sqrt(Energy/(2*Frames)));
            }
            Table += TEXT("\n");
            const auto Input = Boundary ? FFalconInput::Boundary((Frame+1)/60.f) :
                Test==1 ? FFalconInput::Demo(float(Route)) : FFalconInput{};
            Pilot.Advance(Route,1.f/60,Input,true);
        }
        UE_LOG(LogTemp,Display,TEXT("FalconMix test cpu wall=%.3fs audio=%.3fs"),FPlatformTime::Seconds()-Start,Stereo.Num()/(Rate*2.));
        for (int I=0; I<Stereo.Num(); ++I)
            Stereo[I] *= smooth(0,Rate*.03f,float(min(I,Stereo.Num()-1-I)/2));
        if (Boundary && (Pilot.Hits!=1 || Pilot.Direction!=-1 || Route>=23)) return false;
        if (!Boundary && (Pilot.Hits || Route<durationSeconds-1.e-6)) return false;
        const FString Base = Boundary ? TEXT("Turn") : Test==1 ? TEXT("Pilot") : TEXT("Flight");
        if (!FFileHelper::SaveStringToFile(Table,*(Directory()/(Base+TEXT(".csv"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
            || !Save(Base+TEXT(".wav"),Stereo,2,Rate)) return false;
    }
    return true;
}
