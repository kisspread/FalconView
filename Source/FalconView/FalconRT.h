#pragma once
#include "CoreMinimal.h"
#include "RHIGPUReadback.h"

struct FFalconRT {
 FSceneInterface* Scene=nullptr;
 FTextureRHIRef Noise, Weather, Current;
 float Seconds=0,FlowSeconds=0,ProbeTime=0;
 int Frame=0;
 uint32 Quality=0, FreeFlight=0;
 FVector3f Travel=FVector3f::ZeroVector;
 TUniquePtr<FRHIGPUBufferReadback> Readback;
 void Dispatch(class FPostOpaqueRenderParameters& Params);
};
