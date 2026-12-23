#pragma once

#include "CoreMinimal.h"

struct FFalconPilot;
class FFalconSound
{
public:
    FFalconSound();
    ~FFalconSound();
    bool Open(AActor& Owner, bool Record);
    void Update(const FFalconPilot& Pilot, float Route, float DeltaSeconds, bool Cut);
    void Pause(bool Paused);
    void Solo(int32 Layer);
    void Finish();
    static bool Proof();
private:
    struct FImpl;
    TUniquePtr<FImpl> Data;
};
