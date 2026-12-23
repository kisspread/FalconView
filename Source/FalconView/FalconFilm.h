#pragma once
#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

// Only used by the automated flight review. Fixed-step capture cannot use the
// device clock. The audio proof advances the same input sequence at 60 Hz.
struct FFalconFilm
{
    FProcHandle Encoder;
    void* Pipe = nullptr;
    int32 Written = 0;
    bool Failed = false;

    void Write(int Width, int Height, const TArray<FColor>& Pixels, bool Turn)
    {
        if (Failed) return;
        if (!Pipe)
        {
            void* Read = nullptr;
            if (!FPlatformProcess::CreatePipe(Read,Pipe,true)) { Failed=true; return; }
            const FString Base = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
                TEXT("Sound")/(Turn ? TEXT("Turn") : TEXT("Pilot")));
            const FString Args = FString::Printf(TEXT("-v error -y -f rawvideo -pix_fmt bgra -s %dx%d -r 60 -i pipe:0 -i \"%s.wav\" ")
                TEXT("-vf scale=out_color_matrix=bt709:out_range=limited,format=yuv420p -color_primaries bt709 -colorspace bt709 ")
                TEXT("-color_trc bt709 -c:v libx264 -crf 18 -preset veryfast -c:a aac -b:a 256k -movflags +faststart \"%s.mp4\""),
                Width,Height,*Base,*Base);
            Encoder = FPlatformProcess::CreateProc(TEXT("ffmpeg.exe"),*Args,false,true,true,nullptr,0,nullptr,nullptr,Read);
            FPlatformProcess::ClosePipe(Read,nullptr);
            if (!Encoder.IsValid()) { Failed=true; return; }
        }
        int Sent = 0;
        const int Bytes = Width*Height*4;
        if (Pixels.Num()!=Width*Height ||
            !FPlatformProcess::WritePipe(Pipe,reinterpret_cast<const uint8*>(Pixels.GetData()),Bytes,&Sent) ||
            Sent!=Bytes) Failed=true;
        else ++Written;
    }

    ~FFalconFilm()
    {
        if (Pipe) FPlatformProcess::ClosePipe(nullptr,Pipe);
        int Code = -1;
        if (Encoder.IsValid())
        {
            FPlatformProcess::WaitForProc(Encoder);
            FPlatformProcess::GetProcReturnCode(Encoder,&Code);
            FPlatformProcess::CloseProc(Encoder);
        }
        UE_LOG(LogTemp,Display,TEXT("FalconFilm frames=%d code=%d failed=%d"),Written,Code,int(Failed));
    }
};
