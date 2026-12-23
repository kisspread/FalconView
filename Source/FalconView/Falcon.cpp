#include "Falcon.h"
#include "Async/ParallelFor.h"
THIRD_PARTY_INCLUDES_START
#include "Flight/rocks.hpp"
#include "Flight/avian.hpp"
THIRD_PARTY_INCLUDES_END
#include "Flight/Pilot.h"
#include "FalconSound.h"
#include "FalconFilm.h"
#include "DrawDebugHelpers.h"
#include "ShaderCore.h"
#include "FalconRT.h"
#include "TextureResource.h"
class FFalconModule final : public FDefaultGameModuleImpl {
 public:
 virtual void StartupModule() override {
  AddShaderSourceDirectoryMapping(TEXT("/FalconView"),FPaths::ProjectDir()/TEXT("Shaders"));
 }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FFalconModule,FalconView,"FalconView");
AFalconMode::AFalconMode(){DefaultPawnClass=nullptr;PrimaryActorTick.bCanEverTick=true;}
#include "Engine/Texture2D.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"
#include "RendererInterface.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace peregrine {
static FVector Axis(V a){return {a.z,a.x,a.y};}
static FColor Color(uint32 a){return FColor(a&255,(a>>8)&255,(a>>16)&255,a>>24);}
static UMaterialInterface* Mat(const TCHAR* name){
 return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Falcon/M_%s.M_%s"),name,name));
}
static UProceduralMeshComponent* Surface(AActor* owner,UMaterialInterface* mat){
 auto* c=NewObject<UProceduralMeshComponent>(owner);
 c->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 c->SetMaterial(0,mat);
 c->RegisterComponent();
 return c;
}
static void Upload(UProceduralMeshComponent* c,const Mesh& m){
 if(m.pt.empty()){if(c->GetNumSections())c->ClearAllMeshSections();return;}
 auto* old=c->GetProcMeshSection(0);
 bool reuse=old&&old->ProcVertexBuffer.Num()==int(m.pt.size());
 TArray<FVector> pos,ns;
 TArray<FColor> cols;
 TArray<FVector2D> uv;
 TArray<int32> idx;
 pos.Reserve(m.pt.size());ns.Reserve(m.pt.size());cols.Reserve(m.pt.size());
 for(auto& a:m.pt){pos.Add(Axis(a.p)*100);ns.Add(Axis(a.n));cols.Add(Color(a.tint));if(a.kind>=30)uv.Emplace((a.kind-30)*.5,0.);}
 if(reuse){c->UpdateMeshSection(0,pos,ns,uv,cols,{});return;}
 idx.Reserve(m.tri.size()*3);
 for(auto a:m.tri){idx.Add(a.a);idx.Add(a.c);idx.Add(a.b);}
 c->CreateMeshSection(0,pos,idx,ns,{},cols,{},false);
}
static void Populate(AActor* owner,World& scene,int firstStone){
 TMap<int,TArray<FColor>> tints;
 TMap<int,TArray<FInstancedStaticMeshInstanceData>> bases;
 TArray<TArray<FTransform>> groups;
 groups.SetNum(scene.meshes.size());
 const bool cinema=FParse::Param(FCommandLine::Get(),TEXT("Cinema"));
 for(auto& o:scene.obj){
  int key=o.mesh;
  if(!key)continue;
  // Keep all understory, shoreline stones and every source LOD for cinema.
  // Rasterize cheaper branches outside the flight corridor in interactive mode.
  if(!cinema){
   float off=fabsf(o.t.x-alpine::glenX(o.t.z));
   if(key<=10&&(off>58||o.t.y>54||o.t.z< -265||o.t.z>830))key+=10;
   if(key>=11&&key<=20&&off>178)key+=10;
  }
  FQuat rot=FRotationMatrix::MakeFromXZ(Axis(o.z),Axis(o.y)).ToQuat();
  tints.FindOrAdd(key).Add(Color(o.tint));
  // The source adds lateral shear to the up axis. TRS alone loses that shear.
  bases.FindOrAdd(key).Emplace(FMatrix(Axis(o.z),Axis(o.x),Axis(o.y),Axis(o.t)*100));
  groups[key].Emplace(rot,Axis(o.t)*100,FVector(len(o.z),len(o.x),len(o.y)));
 }
 int32 lod[5]={};
 for(int k=1;k<firstStone;k++)lod[(k-1)/10+(k>35?1:0)]+=groups[k].Num();
 UE_LOG(LogTemp,Display,TEXT("FalconDetail conifers=%d/%d/%d alder=%d/%d"),lod[0],lod[1],lod[2],lod[3],lod[4]);
 for(int k=1;k<groups.Num();++k){
  if(groups[k].IsEmpty())continue;
  auto* mat=Mat(k>=firstStone?TEXT("Granite"):TEXT("Fir"));
  auto* mesh=NewObject<UStaticMesh>(owner);
  mesh->GetStaticMaterials().Add(FStaticMaterial(mat));
  FMeshDescription desc;
  FStaticMeshAttributes(desc).Register();
  FMeshDescriptionBuilder b;
  b.SetMeshDescription(&desc); b.SetNumUVLayers(1);
  auto g=b.AppendPolygonGroup();
  auto& m=scene.meshes[k];
  for(auto& a:m.pt){
   auto id=b.AppendInstance(b.AppendVertex(Axis(a.p)*100));
   FVector n=Axis(a.n),u,w;n.FindBestAxisVectors(u,w);
   b.SetInstanceTangentSpace(id,n,u,1);
   // Preserve the source primitive kind (wood, needles, leaves, granite or cliff).
   b.SetInstanceUV(id,FVector2D(double(a.kind),a.p.y));
   FColor color=Color(a.tint);
   b.SetInstanceColor(id,FVector4f(color.R,color.G,color.B,color.A)/255.f);
  }
  for(auto a:m.tri)b.AppendTriangle(FVertexInstanceID(a.a),FVertexInstanceID(a.c),FVertexInstanceID(a.b),g);
  UStaticMesh::FBuildMeshDescriptionsParams opts;
  opts.bFastBuild=true;opts.bBuildSimpleCollision=false;opts.bCommitMeshDescription=false;
  mesh->BuildFromMeshDescriptions({&desc},opts);
  auto* ism=NewObject<UInstancedStaticMeshComponent>(owner);
  ism->SetStaticMesh(mesh);
  ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  ism->SetCastShadow(true);
  ism->SetNumCustomDataFloats(3);
  ism->AddInstances(groups[k],false,false,false);
  auto& full=bases[k];
  ensure(ism->BatchUpdateInstancesData(0,full.Num(),full.GetData(),false,true));
  auto& colors=tints[k];
  for(int i=0;i<colors.Num();i++){
   auto color=colors[i];
   ism->SetCustomDataValue(i,0,color.R/255.f,false);
   ism->SetCustomDataValue(i,1,color.G/255.f,false);
   ism->SetCustomDataValue(i,2,color.B/255.f,false);
  }
  ism->RegisterComponent();
 }
}
// One metre per texel. R stores the bed, G the terrain/objects silhouette,
// B the canopy mask and A the local solar horizon in the original coordinates.
static UTexture2D* Horizon(const alpine::Land& land,const World& world,int firstStone){
 constexpr int width=1536,depth=3072;
 TArray<FVector4f> field;
 field.SetNumUninitialized(width*depth);
 ParallelFor(depth,[&](int j){
  for(int i=0;i<width;i++){
   float h=land.at(i-768.f,j-768.f);
   field[j*width+i]=FVector4f(h,h,0,1);
  }
 });
 for(auto& a:world.obj){
  if(!a.mesh||a.t.y>580)continue;
  bool tree=int(a.mesh)<firstStone;
  float radius=len(a.x)*(tree?.135f:.91f);
  if(radius<.4f)continue;
  float height=len(a.y),x=a.t.x+768,z=a.t.z+768;
  for(int j=max(0,int(z-radius));j<=min(depth-1,int(z+radius));j++)
   for(int i=max(0,int(x-radius));i<=min(width-1,int(x+radius));i++){
    float d=(sq(i-x)+sq(j-z))/sq(radius);
    if(d>=1)continue;
    float h=a.t.y+height*(tree?1-.71f*sqrtf(d):sqrtf(1-d));
    auto& cell=field[j*width+i];
    if(h>cell.Y){cell.Y=h;cell.Z=tree?1.f:0.f;}
   }
 }
 TArray<FFloat16Color> pixels;
 pixels.SetNumUninitialized(field.Num());
 ParallelFor(depth,[&](int j){
  for(int i=0;i<width;i++){
   auto v0=field[j*width+i];float optical=0;
   if(v0.X<1.f){
    for(float step=1;step<1400;step+=1+.044f*step){
     int y=j+int(step),x=i+int(.06f*step+.5f);
     if(y>=depth||x>=width)break;
     optical=max(optical,(field[y*width+x].Y-.453f*step)/(.51f+step*.017f));
     if(optical>=1)break;
    }
   }
   pixels[j*width+i]=FFloat16Color(FLinearColor(v0.X,v0.Y,v0.Z,1-clamp(optical)));
  }
 });
 auto* tex=UTexture2D::CreateTransient(width,depth,PF_FloatRGBA,NAME_None,
  TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(pixels.GetData()),pixels.Num()*sizeof(FFloat16Color)));
 tex->SRGB=false;tex->Filter=TF_Bilinear;tex->AddressX=tex->AddressY=TA_Clamp;tex->UpdateResource();
 return tex;
}
// Extra fracture detail on high cliffs only. Edge decisions use undeformed endpoints,
// so adjacent tiles agree on boundary splits. Leave the forest and shore untouched.
static void Fracture(Mesh& tile){
 TMap<uint64,uint32> halves;
 auto priority=[](V a,V b){
  float rise=fabsf(a.y-b.y);
  if(rise<5.f || max(a.y,b.y)<615.f)return 0.f;
  V q=(a+b)*.5f;
  if(fabsf(q.x)>2400.f||fabsf(q.z)>2600.f)return 0.f;
  float lateral=sq(a.x-b.x)+sq(a.z-b.z);
  return rise*rise>lateral*1.55f?rise:0.f;
 };
 auto divide=[&](auto& self,uint32 a,uint32 b,uint32 c,int depth)->void{
  V pa=tile.pt[a].p,pb=tile.pt[b].p,pc=tile.pt[c].p;
  float ab=priority(pa,pb),bc=priority(pb,pc),ca=priority(pc,pa);
  if(depth>=14||max(ab,max(bc,ca))<=0){tile.face(a,b,c);return;}
  if(bc>ab&&bc>=ca){uint32 old=a;a=b;b=c;c=old;}
  else if(ca>ab&&ca>bc){uint32 old=c;c=b;b=a;a=old;}
  uint64 key=(uint64(min(a,b))<<32)|max(a,b);
  uint32 m;
  if(auto* stored=halves.Find(key)){m=*stored;}
  else{
   const auto& va=tile.pt[a];const auto& vb=tile.pt[b];
   uint32 tint=(va.tint&vb.tint)+(((va.tint^vb.tint)&0xfefefefeu)>>1);
   m=tile.add((V(va.p)+V(vb.p))*.5f,norm(V(va.n)+V(vb.n)),tint);
   halves.Add(key,m);
  }
  self(self,a,m,c,depth+1);
  self(self,m,b,c,depth+1);
 };
 auto original=std::move(tile.tri);
 tile.tri.reserve(original.size());
 for(auto t:original)divide(divide,t.a,t.b,t.c,0);
 for(auto& vert:tile.pt){
  V p=vert.p,n=vert.n;
  if(p.y<610||fabsf(p.x)>2400||fabsf(p.z)>2600)continue;
  float weight=smooth(610,730,p.y)*smooth(.78f,.25f,n.y)*smooth(2400,1800,fabsf(p.x))*smooth(2600,1900,fabsf(p.z));
  if(weight<=0)continue;
  // Sample several non-parallel planes so an edge-on projection cannot
  // turn into a stripe. The derivative is in original world metres.
  auto fracture=[](V q){
   float a=simplex(.069f*q.x+.033f*q.y,.063f*q.y-.042f*q.x+.017f*q.z);
   float b=simplex(.057f*q.z-.048f*q.y,.041f*q.z+.074f*q.y+.012f*q.x);
   float c=simplex(.097f*q.z+.094f*q.x,.135f*q.y+.049f*q.x-.063f*q.z);
   return .69f*a+.61f*b+.32f*c;
  };
  vert.p=p+n*(weight*fracture(p));
  auto slope=[&](V d){return .32f*(fracture(p+d)-fracture(p-d));};
  V grad=v(slope(v(1,0,0)),slope(v(0,1,0)),slope(v(0,0,1)));
  vert.n=norm(n-(grad-n*dot(grad,n))*weight);
 }
}
static void Valley(AActor* owner,UMaterialInstanceDynamic* water,UMaterialInterface* falls,TArray<TObjectPtr<UTexture>>* assets,alpine::Land& land){
 World scene;
 land.make(scene,.90f);
 UE_LOG(LogTemp,Display,TEXT("Peregrine terrain %d x %d"),land.nx,land.nz);
 auto& earth=scene.meshes[0];
 // Preserve the original eroded grid, diagonals and normals, including the steep ridges.
 // Share one boundary row and column between adjacent tiles without duplicating faces.
 constexpr int stride=256;
 auto* alpineMat=Mat(TEXT("Alpine"));
 int32 faces=0,refined=0;
 for(int row=0;row<land.nz-1;row+=stride){
  int rows=min(stride,land.nz-1-row);
  for(int left=0;left<land.nx-1;left+=stride){
   int cols=min(stride,land.nx-1-left);
   Mesh tile;
   tile.pt.reserve((rows+1)*(cols+1));
   tile.tri.reserve(rows*cols*2);
   for(int j=0;j<=rows;++j){
    auto begin=earth.pt.begin()+(row+j)*land.nx+left;
    tile.pt.insert(tile.pt.end(),begin,begin+cols+1);
    if(j==rows)break;
    for(int i=0;i<cols;++i){
     int a=j*(cols+1)+i,below=a+cols+1;
     tile.face(a,below,a+1);tile.face(below,below+1,a+1);
    }
   }
   faces+=int(tile.tri.size());
   Fracture(tile);
   refined+=int(tile.tri.size());
   Upload(Surface(owner,alpineMat),tile);
  }
 }
 check(faces==int(earth.tri.size()));
 UE_LOG(LogTemp,Display,TEXT("FalconDetail terrain source=%d refined=%d"),faces,refined);
 earth=Mesh();
 alpine::woods(scene,land,.9f);
 int firstStone=int(scene.meshes.size());
 alpine::WakeField wake;
 alpine::scree(scene,land,wake,.9f);
 UE_LOG(LogTemp,Display,TEXT("Peregrine generated %d placements"),int(scene.obj.size()));
 if(assets){
  auto* flow=UTexture2D::CreateTransient(wake.width,wake.depth,PF_R8G8B8A8,NAME_None,
    TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(wake.value.data()),wake.value.size()*4));
  flow->SRGB=false;flow->UpdateResource();assets->Add(flow);
 }else water->SetTextureParameterValue(TEXT("ReliefMap"),Horizon(land,scene,firstStone));
 Populate(owner,scene,firstStone);
 Mesh river;
 for(int j=-1;j<=5121;j++){
  float z=j<0?-2400:j>5120?2500:j*.25f-430;
  for(int i=-1;i<=257;i++){
   float x=i<0?-1900:i>256?1900:alpine::glenX(z)+(i-128)*.39f;
   int u=int((x+128)*6),w=int((z+430)*6);
   uint32 tint=(u>=0&&u<wake.width&&w>=0&&w<wake.depth)?wake.value[w*wake.width+u]:0;
   if(hypotf(x+41.57f,z-469.8f)<5)tint=~0u;
   int a=river.add(v(x,assets?-.48f:0.f,z),v(0,1,0),tint);
   if(i>=0&&j>=0)river.quad(a-260,a-1,a,a-259);
  }
 }
 auto* stream=Surface(owner,assets?Mat(TEXT("Gull")):water);stream->SetCastShadow(false);stream->SetVisibleInRayTracing(false);Upload(stream,river);
 if(assets)return;
 Mesh veil;
 for(int layer=-1;layer<=1;layer++)for(int j=0;j<=100;j++){
  float age=j*.03265f;
  for(int i=0;i<27;i++){
   float z=471.1f-.42f*age+(i-13)*(.38f+.21f*age);
   float x=-46.77f+1.601f*age+.21f*sinf(i*3.1f+j*.07f+layer)+layer*(.19f+.27f*age);
   int a=veil.add(v(x,51.98f-age*age/.20387f,z),v(1,0,0),0);
   if(i&&j)veil.quad(a-28,a-1,a,a-27);
  }
 }
 // Layer the spray through the pool volume at the original cascade location.
 for(int i=0;i<10;++i){
  float z=460.f+i*2.f;
  int a=veil.add(v(-54,0,z),v(0,0,1));
  veil.add(v(-28,0,z),v(0,0,1));
  veil.add(v(-28,13,z),v(0,0,1));
  veil.add(v(-54,13,z),v(0,0,1));
  veil.quad(a,a+1,a+2,a+3);
 }
 auto* mist=Surface(owner,falls);mist->SetCastShadow(false);Upload(mist,veil);
}
}
void AFalconMode::BeginPlay(){
 Super::BeginPlay();
 if(FParse::Param(FCommandLine::Get(),TEXT("SoundProof"))){
  const bool OK=FFalconSound::Proof();
  UE_LOG(LogTemp,Display,TEXT("FalconMix proof success=%d"),OK);
  FPlatformMisc::RequestExitWithStatus(false,OK?0:1);
  return;
 }
 Pilot=MakeShared<FFalconPilot>();
 using namespace peregrine;
 auto& renderer=FModuleManager::LoadModuleChecked<IRendererModule>(TEXT("Renderer"));
 ResolutionProbe=renderer.RegisterPostOpaqueRenderDelegate(FPostOpaqueRenderDelegate::CreateLambda(
  [count=0](FPostOpaqueRenderParameters& params) mutable {
   ++count;
   if(count==30||count==48||count==300)
    UE_LOG(LogTemp,Display,TEXT("FalconPixels Opaque scene %d x %d, frame %d"),params.ViewportRect.Width(),params.ViewportRect.Height(),count);
  }));
 auto* owner=GetWorld()->SpawnActor<AActor>();
 Eye=GetWorld()->SpawnActor<ACameraActor>();
 auto* camera=Eye->GetCameraComponent();
 camera->bConstrainAspectRatio=true;
 auto& pp=camera->PostProcessSettings;
 pp.bOverride_AutoExposureMethod=true;pp.AutoExposureMethod=AEM_Manual;
 pp.bOverride_AutoExposureApplyPhysicalCameraExposure=true;pp.AutoExposureApplyPhysicalCameraExposure=false;
 pp.bOverride_AutoExposureBias=true;pp.AutoExposureBias=0;
 pp.bOverride_MotionBlurAmount=true;pp.MotionBlurAmount=.055f;
 pp.bOverride_VignetteIntensity=true;pp.VignetteIntensity=.29f;
 pp.bOverride_BloomIntensity=true;pp.BloomIntensity=.58f;
 pp.bOverride_BloomThreshold=true;pp.BloomThreshold=1.15f;
 pp.bOverride_SceneFringeIntensity=true;pp.SceneFringeIntensity=0;
 auto* pc=GetWorld()->GetFirstPlayerController();
 pc->bAutoManageActiveCameraTarget=false;
 pc->SetViewTarget(Eye);
 Birds=Surface(owner,Mat(TEXT("Gull")));
 Wings=Surface(owner,Mat(TEXT("Quill")));Wings->SetCastShadow(false);
 for(auto name:{TEXT("River"),TEXT("Falls"),TEXT("Atmosphere")})Surfaces.Add(UMaterialInstanceDynamic::Create(Mat(name),this));
 const bool dxr=IsRayTracingEnabled()&&GRHISupportsInlineRayTracing&&!FParse::Param(FCommandLine::Get(),TEXT("LegacyWater"));
 UE_LOG(LogTemp,Display,TEXT("FalconDXR active=%d inline=%d"),dxr,GRHISupportsInlineRayTracing);
 Pilot->Terrain=MakeShared<alpine::Land>();
 Valley(owner,Surfaces[0],Surfaces[1],dxr?&TraceAssets:nullptr,*Pilot->Terrain);
 if(dxr){
  TraceAssets.Add(LoadObject<UTexture>(nullptr,TEXT("/Game/Falcon/T_Field.T_Field")));
  TraceAssets.Add(LoadObject<UTexture>(nullptr,TEXT("/Game/Falcon/T_Inversion.T_Inversion")));
  Trace=MakeShared<FFalconRT,ESPMode::ThreadSafe>();
  Trace->Scene=GetWorld()->Scene;
  Trace->Quality=(FParse::Param(FCommandLine::Get(),TEXT("Cinema"))||FParse::Param(FCommandLine::Get(),TEXT("FlightHQ")))?1:0;
  renderer.RemovePostOpaqueRenderDelegate(ResolutionProbe);
  ResolutionProbe=renderer.RegisterPostOpaqueRenderDelegate(FPostOpaqueRenderDelegate::CreateLambda(
   [rt=Trace](FPostOpaqueRenderParameters& params){rt->Dispatch(params);}));
 }
 Mesh layer;
 layer.add(v(-.18f,-.18f,.09f),v(0,0,-1));
 layer.add(v(.18f,-.18f,.09f),v(0,0,-1));
 layer.add(v(.18f,.18f,.09f),v(0,0,-1));
 layer.add(v(-.18f,.18f,.09f),v(0,0,-1));
 layer.quad(0,1,2,3);
 Air=Surface(owner,Surfaces[2]);Air->SetCastShadow(false);
 Air->SetTranslucentSortPriority(10);if(!dxr)Upload(Air,layer);
 FParse::Value(FCommandLine::Get(),TEXT("FlightStep="),Step);
 FParse::Value(FCommandLine::Get(),TEXT("FlightFPS="),ExportFPS);
 if(FParse::Param(FCommandLine::Get(),TEXT("SoundFilm"))){
  Step=1./60;
  Film=MakeShared<FFalconFilm>();
  Capture=UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&AFalconMode::WriteFrame);
 }else if(ExportFPS>0){
  Step=1.0/ExportFPS;
  Output.Reset(IFileManager::Get().CreateFileWriter(*(FPaths::ProjectSavedDir()/TEXT("Flight.bgra"))));
  check(Output);
  Capture=UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&AFalconMode::WriteFrame);
 }
 if(Step>0)pp.MotionBlurAmount=Step>.05 ? 0 : .065f;
 const TCHAR* Args=FCommandLine::Get();
 BoundaryDemo=FParse::Param(Args,TEXT("BoundaryDemo"));
 ExploreDemo=FParse::Param(Args,TEXT("ExploreDemo"));
 DemoControls=FParse::Param(Args,TEXT("PilotDemo")) || (Film && !ExploreDemo && !BoundaryDemo);
 const bool Review=DemoControls || FParse::Param(Args,TEXT("OriginalScore")) ||
  FParse::Param(Args,TEXT("FlightStudy")) || Step>0;
 Pilot->Free=BoundaryDemo || ExploreDemo || !Review;
 if(Pilot->Free){
  pc->bShowMouseCursor=false;
  pc->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
 }else{
  Pilot->Terrain.Reset();
  FParse::Value(Args,TEXT("FlightStart="),Time);
  Time=FMath::Clamp(Time,0.,36.999);
 }
 Pilot->Reset(BoundaryDemo?4:0);
 UE_LOG(LogTemp,Display,TEXT("FalconFlight free=%d initial=(%.2f,%.2f,%.2f)"),int(Pilot->Free),
  Pilot->Flight.P.x,Pilot->Flight.P.y,Pilot->Flight.P.z);
 Pose();
 if(Step<=0 && !FParse::Param(FCommandLine::Get(),TEXT("FlightStudy"))){
  if(FParse::Param(FCommandLine::Get(),TEXT("OriginalScore"))){
   if(auto* wav=LoadObject<USoundWave>(nullptr,TEXT("/Game/Falcon/soundtrack.soundtrack")))
    Sound=UGameplayStatics::CreateSound2D(this,wav,1,1,0,nullptr,false,false);
  }else{
   Mix=MakeShared<FFalconSound>();
   if(!Mix->Open(*this,FParse::Param(FCommandLine::Get(),TEXT("FlightRecord"))))Mix.Reset();
  }
 }
 UE_LOG(LogTemp,Display,TEXT("Peregrine ready, DreamSFX=%d original=%d"),Mix.IsValid(),Sound!=nullptr);
}
void AFalconMode::Pose(){
 using namespace peregrine;
 auto s=Pilot->View(float(Time));
 Eye->SetActorLocationAndRotation(Axis(s.p)*100,FRotationMatrix::MakeFromXY(Axis(s.f),Axis(s.r)).ToQuat());
 Eye->GetCameraComponent()->SetFieldOfView(2*atanf(.966f*s.lens)/rad);
 Air->SetWorldTransform(Eye->GetActorTransform());
 float t=float(Time);
 const float flowTime=Pilot->FlowTime(t);
 const bool freeFlight=Pilot->Free;
 if(ShowBounds && freeFlight){
  const FBox box=FFalconAirspace::Bounds();
  const FVector c=box.GetCenter(),e=box.GetExtent();
  const FColor colour=Pilot->Flight.Face?FColor::Orange:FColor::Cyan;
  DrawDebugBox(GetWorld(),FVector(c.Z,c.X,c.Y)*100,FVector(e.Z,e.X,e.Y)*100,colour,false,-1,0,4);
  // Draw a grid on the four distant walls so they are visible from inside.
  for(int i=0;i<=16;++i){
   const double y=i*10000.;
   for(double z:{box.Min.Z,box.Max.Z})
    DrawDebugLine(GetWorld(),{z*100,box.Min.X*100,y},{z*100,box.Max.X*100,y},colour,false,-1,0,1.6f);
   for(double x:{box.Min.X,box.Max.X})
    DrawDebugLine(GetWorld(),{box.Min.Z*100,x*100,y},{box.Max.Z*100,x*100,y},colour,false,-1,0,1.6f);
  }
 }
 if(Trace){
  const float halfShutter=.5f*.36f*(1-.45f*band(18.19f,20.45f,28.8f,30.34f,t))/60.f;
  const V dv=freeFlight ? Pilot->Flight.Velocity*(.36f/60.f) :
   (gaze(t+halfShutter).p-gaze(t-halfShutter).p)*Pilot->Rate;
  const FVector3f delta(dv.x,dv.y,dv.z);
  auto* flow=TraceAssets[0]->GetResource();auto* field=TraceAssets[1]->GetResource();auto* volume=TraceAssets[2]->GetResource();
  ENQUEUE_RENDER_COMMAND(FalconFrame)([rt=Trace,t,flow,field,volume,delta,flowTime,freeFlight](FRHICommandListImmediate&){
   rt->FreeFlight=freeFlight;rt->Seconds=t;rt->FlowSeconds=flowTime;rt->Travel=delta;
   if(flow&&field&&volume){rt->Current=flow->TextureRHI;rt->Noise=field->TextureRHI;rt->Weather=volume->TextureRHI;}
  });
 }
 float exposure=freeFlight ? 1.04f+.58f*smooth(145,8,s.p.y) : .884f+.183f*band(5.84f,7.87f,8.7f,10.74f,t)+.255f*band(12.01f,15.6f,19.96f,20.91f,t)+.762f*band(23.31f,24.69f,29.93f,32.53f,t);
 Eye->GetCameraComponent()->PostProcessSettings.AutoExposureBias=log2f(exposure);
 Upload(Birds,Pilot->Birds(t));
 Upload(Wings,Pilot->Wings(t));
 Wings->SetWorldTransform(Eye->GetActorTransform());
 for(int i=0;i<gullCount;i++){
  V a=Pilot->Gull(t,i).pos;
  Surfaces[0]->SetVectorParameterValue(FName(*FString::Printf(TEXT("Shadow%d"),i)),FLinearColor(a.x-.06f*a.y/.453f,a.z-a.y/.453f,0,1));
 }
 for(auto m:Surfaces)m->SetScalarParameterValue(TEXT("Seconds"),flowTime);
}
void AFalconMode::Tick(float Delta){
 Super::Tick(Delta);
 if(!Eye)return;
 auto* pc=GetWorld()->GetFirstPlayerController();
 ++Frame;
 if(Frame==42){
  auto* client=GetWorld()->GetGameViewport();
  if(client&&client->Viewport){
   const auto size=client->Viewport->GetSizeXY();
   uint32 dpi=0;
#if PLATFORM_WINDOWS
   if(auto window=client->GetWindow();window&&window->GetNativeWindow()){
    auto handle=static_cast<HWND>(window->GetNativeWindow()->GetOSWindowHandle());
    if(handle)dpi=::GetDpiForWindow(handle);
   }
#endif
   auto readVar=[](const TCHAR* Key){auto* cv=IConsoleManager::Get().FindConsoleVariable(Key);return cv?cv->GetFloat():-1.f;};
   UE_LOG(LogTemp,Display,TEXT("FalconPixels Viewport %d x %d, HWND DPI %u, primary %.1f, secondary %.1f, desktop mode %.0f"),
     size.X,size.Y,dpi,readVar(TEXT("r.ScreenPercentage")),readVar(TEXT("r.SecondaryScreenPercentage.GameViewport")),readVar(TEXT("r.ScreenPercentage.Default.Desktop.Mode")));
  }
 }
 if(Frame==55&&FParse::Param(FCommandLine::Get(),TEXT("FlightMeasure"))){FPlatformMisc::RequestExit(false);return;}
 // Prime temporal history with moving geometry. Restore the exact start time before frame zero.
 if(Frame<=35 && (!Pilot->Free || Film || ExploreDemo || BoundaryDemo)){
  if(Frame>=22){
   const double start=Time;
   Time=start+(Frame-36)*(Step>0&&Step<.05?Step:1./60.);
   Pose();
   Time=start;
  }
  return;
 }
 // Repeatable short studies at the summit, river, canopy and canyon.
 if(FParse::Param(FCommandLine::Get(),TEXT("FlightStudy"))){
  constexpr double stamps[]={.5,2.6,5.25,7.9,17.7,19.65,21.5,22.24,26.6,29.85,30.36,35.5};
  int i=(Frame-36)/7,sub=(Frame-36)%7;
  if(i>=int(UE_ARRAY_COUNT(stamps))){FPlatformMisc::RequestExit(false);return;}
  Time=stamps[i]+(sub-6)/60.;
  Pose();
  if(sub==6)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Study%02d.png"),i),false,false);
  return;
 }
 const bool live=Pilot->Free && !Film && !ExploreDemo && !BoundaryDemo;
 bool seek=Frame==(live?1:36);
 int spawn=BoundaryDemo?4:0;
 if(pc->WasInputKeyJustPressed(EKeys::B))ShowBounds=!ShowBounds;
 if(pc->WasInputKeyJustPressed(EKeys::SpaceBar)){Hold=!Hold;if(Sound)Sound->SetPaused(Hold);if(Mix)Mix->Pause(Hold);}
 if(pc->WasInputKeyJustPressed(EKeys::R)){Time=0;seek=true;}
 if(live){
  const FKey spots[]={EKeys::Z,EKeys::X,EKeys::C};
  for(int i=0;i<3;++i)if(pc->WasInputKeyJustPressed(spots[i])){spawn=i+1;seek=true;}
 }else if(!Pilot->Free){
  for(auto key:{EKeys::Left,EKeys::Right})if(pc->WasInputKeyJustPressed(key)){Time=FMath::Clamp(Time+(key==EKeys::Left?-1:1),0.,36.999);seek=true;}
 }
 if(Mix){
  const FKey keys[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
  for(int i=0;i<5;++i)if(pc->WasInputKeyJustPressed(keys[i]))Mix->Solo(i);
 }
 if(!Hold&&!seek){
  const float dt=Step>0?float(Step):Delta;
  DemoTime=Film ? (Frame-36)/60. : DemoTime+dt;
  if(Pilot->Free){
   FFalconInput input;
   if(BoundaryDemo)input=FFalconInput::Boundary(float(DemoTime));
   else if(ExploreDemo)input=FFalconInput::Explore(float(DemoTime),dt);
   else{
    auto axis=[pc](FKey pos,FKey neg){return float(pc->IsInputKeyDown(pos))-float(pc->IsInputKeyDown(neg));};
    if(pc->WasInputKeyJustPressed(EKeys::RightMouseButton))Cruise=!Cruise;
    if(pc->IsInputKeyDown(EKeys::S))Cruise=false;
    const bool forward=Cruise || pc->IsInputKeyDown(EKeys::LeftMouseButton) || pc->IsInputKeyDown(EKeys::W);
    input.Throttle=float(forward)-float(pc->IsInputKeyDown(EKeys::S));
    input.Steer=axis(EKeys::D,EKeys::A);
    input.Climb=axis(EKeys::E,EKeys::Q);
    input.Stroke=pc->IsInputKeyDown(EKeys::F)||pc->WasInputKeyJustPressed(EKeys::F);
    input.Boost=pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift);
    input.Slow=pc->IsInputKeyDown(EKeys::LeftControl)||pc->IsInputKeyDown(EKeys::RightControl);
    float mx=0,my=0;
    pc->GetInputMouseDelta(mx,my);
    input.YawDelta=mx*.026f+axis(EKeys::Right,EKeys::Left)*dt*1.46f;
    input.PitchDelta=my*.026f+axis(EKeys::Up,EKeys::Down)*dt*1.16f;
   }
   const auto& flight=Pilot->Flight;
   const int oldFace=flight.Face;
   Pilot->Advance(Time,dt,input);
   if(oldFace!=flight.Face)
    UE_LOG(LogTemp,Display,TEXT("FalconBox face=%d hits=%d t=%.3f p=(%.2f,%.2f,%.2f) yaw=%.2f"),
     flight.Face,flight.Hits,Time,flight.P.x,flight.P.y,flight.P.z,flight.Yaw);
   if((Film||FParse::Param(FCommandLine::Get(),TEXT("FlightRecord")))&&Frame%30==6)
    UE_LOG(LogTemp,Display,TEXT("FreeFlight t=%.3f p=(%.2f,%.2f,%.2f) yaw=%.2f pitch=%.2f speed=%.2f hits=%d"),
     Time,flight.P.x,flight.P.y,flight.P.z,flight.Yaw,flight.Pitch,peregrine::len(flight.Velocity),flight.Hits);
  }else if(DemoControls)Pilot->Advance(Time,dt,FFalconInput::Demo(float(Time)));
  else Time+=Step>0?Step:Delta;
 }
 static const int32 captureLimit=[](){int32 n=0;FParse::Value(FCommandLine::Get(),TEXT("FlightFrames="),n);return n;}();
 const bool single=FParse::Param(FCommandLine::Get(),TEXT("FlightOnce"));
 if((!Pilot->Free&&Time>=37-1.e-7)||(Step>0&&captureLimit>0&&Frame-36>=captureLimit)
    ||(Step<=0&&single&&((BoundaryDemo&&DemoTime>=6.0)||(ExploreDemo&&DemoTime>=12.0)||(live&&DemoTime>=37.0)))){
  if(Film){UGameViewportClient::OnScreenshotCaptured().Remove(Capture);Film.Reset();}
  if(Output){
   UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
   Output->Close();
   Output.Reset();
  }
  UE_LOG(LogTemp,Display,TEXT("Peregrine complete %d frames"),Frame-36);
  if(Step>0||FParse::Param(FCommandLine::Get(),TEXT("FlightOnce"))){
   if(Mix)Mix->Finish();
   FPlatformMisc::RequestExit(false);return;
  }
  Time=0;seek=true;
 }
 if(seek){Pilot->Reset(spawn);DemoTime=0;Cruise=false;}
 if(seek&&Sound&&Step<=0){Sound->Play(Time);Sound->SetPaused(Hold);}
 if(!Hold||seek){
  Pose();
  if(Mix)Mix->Update(*Pilot,float(Time),Delta,seek);
 }
 if(Step>0)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Flight%05d.png"),Frame-36),false,false);
}


void AFalconMode::WriteFrame(int32 Width,int32 Height,const TArray<FColor>& Pixels){
 if(Film)Film->Write(Width,Height,Pixels,BoundaryDemo?TEXT("Turn"):ExploreDemo?TEXT("Explore"):TEXT("Pilot"));
 if(Output&&Pixels.Num()==Width*Height)Output->Serialize(const_cast<FColor*>(Pixels.GetData()),Pixels.Num()*sizeof(FColor));
}
#include "Engine/VolumeTexture.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#endif

// Ports of common.metal makeNoise and makeVolume. Store linear bytes in UE assets.
namespace peregrine {
struct FieldBaker {
 static float gradient(float x,float y,int n,uint32 seed){
  int ix=int(x),iy=int(y); x-=ix;y-=iy;
  auto w=[](float t){return t*t*t*(10+t*(6*t-15));};
  auto g=[&](int a,int b){
   float t=2*PiF*h01(seed+((ix+a)&(n-1))+739159u*((iy+b)&(n-1)));
   return (x-a)*cosf(t)+(y-b)*sinf(t);
  };
  return 1.68f*lerp(lerp(g(0,0),g(1,0),w(x)),lerp(g(0,1),g(1,1),w(x)),w(y));
 }
 static FColor encode(float a,float b,float c,float d){
  return FColor(uint8(clamp(a)*255+.5f),uint8(clamp(b)*255+.5f),uint8(clamp(c)*255+.5f),uint8(clamp(d)*255+.5f));
 }
 static FColor surface(float x,float y){
  float a=0,b=0,g=.5f;
  for(int i=0;i<6;i++){
   int n=32<<i;
   float t=gradient(x*n,y*n,n,57284u+i*912u);
   a+=g*t;b+=g*fabsf(t);g*=.56f;
  }
  float p=x*128,q=y*128,r=10,s=10;
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   int u=int(p)+i,vv=int(q)+j;
   uint32 h=(u&127)+(vv&127)*739159u;
   float d=sq(u+h01(h)-p)+sq(vv+h01(h+0x49281u)-q);
   s=min(s,max(d,r));r=min(r,d);
  }
  return encode(.5f+.49f*gradient(x*256,y*256,256,324),.5f+.68f*a,1.12f*b,sqrtf(s)-sqrtf(r));
 }
 static float volume(V pt,int n,bool cells){
  V p=pt*float(n);
  int x=int(p.x),y=int(p.y),z=int(p.z);
  auto lattice=[&](int i,int j,int k){return ((x+i)&(n-1))+((y+j)&(n-1))*739159u+((z+k)&(n-1))*1904839u;};
  V d=p-v(float(x),float(y),float(z));
  if(cells){
   float a=10;
   for(int k=-1;k<=1;k++)for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
    uint32 h=lattice(i,j,k);
    V q=v(i+h01(h),j+h01(h+0x49281u),k+h01(h+0xa873c3bu))-d;
    a=min(a,dot(q,q));
   }
   return 1-clamp(sqrtf(a)*.965f);
  }
  float u=smooth(0,1,d.x),w=smooth(0,1,d.y);
  auto row=[&](int j,int k){return lerp(h01(lattice(0,j,k)),h01(lattice(1,j,k)),u);};
  return lerp(lerp(row(0,0),row(1,0),w),lerp(row(0,1),row(1,1),w),smooth(0,1,d.z));
 }
 static FColor cloud(V p){
  float a=.57f*volume(p,8,false)+.26f*volume(p,16,false)+.12f*volume(p,32,false)+.05f*volume(p,64,false);
  return encode(a,volume(p,8,true),volume(p,16,true),volume(p,32,true));
 }
};
}
UTexture* AFalconMode::BakeField(bool Volume){
#if WITH_EDITOR
 using namespace peregrine;
 FString name=Volume?TEXT("T_Inversion"):TEXT("T_Field");
 UPackage* package=CreatePackage(*(TEXT("/Game/Falcon/")+name));
 UTexture* tex=NewObject<UTexture>(package,Volume?UVolumeTexture::StaticClass():UTexture2D::StaticClass(),*name,RF_Public|RF_Standalone);
 int side=Volume?128:2048,depth=Volume?128:1;
 TArray<FColor> data;data.SetNumUninitialized(side*side*depth);
 ParallelFor(side*depth,[&](int j){
  for(int i=0;i<side;i++){
   data[j*side+i]=Volume?FieldBaker::cloud(v(i/128.f,(j%128)/128.f,(j/128)/128.f)):FieldBaker::surface(i/2048.f,j/2048.f);
  }
 });
 tex->Source.Init(side,side,depth,1,TSF_BGRA8,reinterpret_cast<uint8*>(data.GetData()));
 tex->SRGB=false;tex->CompressionSettings=TC_VectorDisplacementmap;
 tex->MipGenSettings=Volume?TMGS_NoMipmaps:TMGS_SimpleAverage;
 tex->NeverStream=true;
 FAssetRegistryModule::AssetCreated(tex);tex->PostEditChange();tex->MarkPackageDirty();
 return tex;
#else
 return nullptr;
#endif
}

void AFalconMode::EndPlay(const EEndPlayReason::Type Reason){
 if(Capture.IsValid())UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
 Film.Reset();
 Mix.Reset();
 if(Sound)Sound->Stop();
 if(auto* renderer=FModuleManager::GetModulePtr<IRendererModule>(TEXT("Renderer")))
  renderer->RemovePostOpaqueRenderDelegate(ResolutionProbe);
 if(Trace){FlushRenderingCommands();Trace.Reset();}
 Super::EndPlay(Reason);
}
