#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Falcon.generated.h"

UCLASS()
class AFalconMode : public AGameModeBase
{
 GENERATED_BODY()
public:
 AFalconMode();
 UFUNCTION(BlueprintCallable,Category="Falcon")
 static UTexture* BakeField(bool Volume);
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Air;
 virtual void BeginPlay() override;
 virtual void Tick(float Delta) override;
private:
 friend class FFalconControlsTest;
 TSharedPtr<struct FFalconFilm> Film;
 UPROPERTY() TObjectPtr<class ACameraActor> Eye;
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Birds;
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Wings;
 UPROPERTY() TObjectPtr<class UAudioComponent> Sound;
 UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Surfaces;
 TSharedPtr<struct FFalconRT,ESPMode::ThreadSafe> Trace;
 UPROPERTY() TArray<TObjectPtr<UTexture>> TraceAssets;
 TSharedPtr<struct FFalconPilot> Pilot;
 TSharedPtr<class FFalconSound> Mix;
 bool DemoControls=false, BoundaryDemo=false, ExploreDemo=false, ShowBounds=false;
 double DemoTime=0;
 double Time=0;
 double Step=0;
 int32 ExportFPS=0;
 TUniquePtr<FArchive> Output;
 FDelegateHandle Capture,ResolutionProbe;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 void WriteFrame(int32 Width,int32 Height,const TArray<FColor>& Pixels);
 int32 Frame=0;
 bool Hold=false, Cruise=false;
 void Pose();
};
