#include "FalconRT.h"
#include "SceneView.h"
#include "RendererInterface.h"
#include "FXRenderingUtils.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "ShaderCompilerCore.h"

class FFalconLightCS final : public FGlobalShader {
 DECLARE_GLOBAL_SHADER(FFalconLightCS);
 SHADER_USE_PARAMETER_STRUCT(FFalconLightCS,FGlobalShader);
 BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
  SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
  SHADER_PARAMETER_RDG_BUFFER_SRV(RaytracingAccelerationStructure, ValleyTLAS)
  SHADER_PARAMETER_RDG_TEXTURE(Texture2D, BaseColorRT)
  SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DeviceDepth)
  SHADER_PARAMETER_RDG_TEXTURE(Texture2D, NormalRT)
  SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, ResultRT)
  SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, Statistics)
  SHADER_PARAMETER_TEXTURE(Texture2D, NoiseData)
  SHADER_PARAMETER_TEXTURE(Texture3D, Clouds)
  SHADER_PARAMETER_TEXTURE(Texture2D, FlowData)
  SHADER_PARAMETER_SAMPLER(SamplerState, RepeatLinear)
  SHADER_PARAMETER_SAMPLER(SamplerState, ClampLinear)
  SHADER_PARAMETER(FIntPoint, PixelOffset)
  SHADER_PARAMETER(FIntPoint, Dimensions)
  SHADER_PARAMETER(FMatrix44f, InverseClip)
  SHADER_PARAMETER(FMatrix44f, WorldToClip)
  SHADER_PARAMETER(FVector3f, EyeMeters)
  SHADER_PARAMETER(float, FlightTime)
  SHADER_PARAMETER(float, FlowSeconds)
  SHADER_PARAMETER(uint32, FreeFlight)
  SHADER_PARAMETER(FVector3f, ShutterTravel)
  SHADER_PARAMETER(uint32, CinemaQuality)
  SHADER_PARAMETER(uint32, Collect)
 END_SHADER_PARAMETER_STRUCT()
 static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& p){
  return IsRayTracingEnabledForProject(p.Platform)&&RHISupportsInlineRayTracing(p.Platform);
 }
 static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& p,FShaderCompilerEnvironment& e){
  FGlobalShader::ModifyCompilationEnvironment(p,e);
  e.CompilerFlags.Add(CFLAG_InlineRayTracing);
  e.CompilerFlags.Add(CFLAG_Wave32);
 }
};
IMPLEMENT_GLOBAL_SHADER(FFalconLightCS,"/FalconView/Valley.usf","ValleyCS",SF_Compute);

void FFalconRT::Dispatch(FPostOpaqueRenderParameters& in){
 // RendererModule::RenderPostOpaqueExtensions supplies the current FViewInfo (FSceneView).
 const FSceneView& v=*static_cast<const FSceneView*>(in.Uid);
 if(!v.Family||v.Family->Scene!=Scene||v.bIsSceneCapture||!in.NormalTexture||!Weather||!Current||!Noise)return;
 using namespace UE::FXRenderingUtils::RayTracing;
 if(!HasRayTracingScene(*Scene))return;
 auto* tlas=GetRayTracingSceneViewRDG(*Scene,v);
 if(!tlas)return;
 auto& graph=*in.GraphBuilder;
 if(Readback&&Readback->IsReady()){
  auto* n=static_cast<const uint32*>(Readback->Lock(24));
  UE_LOG(LogTemp,Display,TEXT("FalconDXR GPU t=%.3f water=%u reflectedHits=%u bedHits=%u sunBlocked=%u ambientHits=%u mistPixels=%u"),ProbeTime,n[0],n[1],n[2],n[3],n[4],n[5]);
  Readback->Unlock();Readback.Reset();
 }
 if(Frame==29)UE_LOG(LogTemp,Display,TEXT("FalconPixels Opaque scene %d x %d DXR"),in.ViewportRect.Width(),in.ViewportRect.Height());
 auto* p=graph.AllocParameters<FFalconLightCS::FParameters>();
 p->View=v.ViewUniformBuffer;
 p->ValleyTLAS=tlas;
 p->BaseColorRT=in.ColorTexture;
 p->DeviceDepth=in.DepthTexture;
 p->NormalRT=in.NormalTexture;
 p->PixelOffset=in.ViewportRect.Min;
 p->Dimensions=in.ViewportRect.Size();
 p->InverseClip=FMatrix44f(v.ViewMatrices.GetClipToTranslatedWorld());
 p->WorldToClip=FMatrix44f(v.ViewMatrices.GetTranslatedWorldToClip());
 p->EyeMeters=FVector3f(v.ViewMatrices.GetViewOrigin()*.01);
 p->FreeFlight=FreeFlight; p->FlightTime=Seconds; p->FlowSeconds=FlowSeconds;
 p->ShutterTravel=Travel; p->CinemaQuality=Quality;
 p->NoiseData=Noise;
 p->Clouds=Weather;
 p->FlowData=Current;
 p->RepeatLinear=TStaticSamplerState<SF_Bilinear,AM_Wrap,AM_Wrap,AM_Wrap>::GetRHI();
 p->ClampLinear=TStaticSamplerState<SF_Bilinear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
 auto* stats=graph.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(4,6),TEXT("Falcon.Stats"));
 p->Statistics=graph.CreateUAV(stats);
 AddClearUAVPass(graph,p->Statistics,0u);
 p->Collect=(!Readback&&((++Frame%60)==30||Frame==40))?1u:0u;
 auto desc=FRDGTextureDesc::Create2D(in.ColorTexture->Desc.Extent,in.ColorTexture->Desc.Format,FClearValueBinding::None,TexCreate_ShaderResource|TexCreate_UAV);
 auto* result=graph.CreateTexture(desc,TEXT("Falcon.Radiance"));
 p->ResultRT=graph.CreateUAV(result);
 TShaderMapRef<FFalconLightCS> shader(GetGlobalShaderMap(v.GetFeatureLevel()));
 const bool probe=p->Collect!=0;
 const auto size=p->Dimensions;
 FComputeShaderUtils::AddPass(graph,RDG_EVENT_NAME("Falcon DXR %dx%d",size.X,size.Y),shader,p,FComputeShaderUtils::GetGroupCount(size,FIntPoint(8,8)));
 AddCopyTexturePass(graph,result,in.ColorTexture,in.ViewportRect.Min,in.ViewportRect.Min,size);
 if(probe){
  ProbeTime=Seconds;
  Readback=MakeUnique<FRHIGPUBufferReadback>(TEXT("Falcon.HitCounts"));
  AddEnqueueCopyPass(graph,Readback.Get(),stats,24);
 }
}
