"""Run in UE Editor. Rebuild the valley's own materials, then create the showcase level."""
from pathlib import Path
import unreal as u

ROOT = "/Game/Falcon"
MAP = ROOT + "/Valley"
SHADERS = Path(__file__).resolve().parent.parent / "Shaders"
G = u.MaterialEditingLibrary
A = u.EditorAssetLibrary
P = u.MaterialProperty
L = u.get_editor_subsystem(u.LevelEditorSubsystem)
E = u.get_editor_subsystem(u.EditorActorSubsystem)
TOOLS = u.AssetToolsHelpers.get_asset_tools()
A.make_directory(ROOT)


def props(obj, **kwargs):
    for key, val in kwargs.items():
        obj.set_editor_property(key, val)
    return obj


def material(name, **args):
    path = ROOT + "/" + name
    m = A.load_asset(path) if A.does_asset_exist(path) else TOOLS.create_asset(
        name, ROOT, u.Material, u.MaterialFactoryNew())
    G.delete_all_material_expressions(m)
    return props(m, two_sided=True, **args)


def node(m, cls, x, y, **args):
    return props(G.create_material_expression(m, cls, x, y), **args)


def custom(m, title, source, inputs, size=3):
    names = [props(u.CustomInput(), input_name=k) for k in inputs]
    out = node(m, u.MaterialExpressionCustom, -495, -485 if title.endswith("World Normal") else -55, description=title, inputs=names,
               code=source, output_type=getattr(u.CustomMaterialOutputType, "CMOT_FLOAT" + str(size)))
    for name, item in inputs.items():
        src, pin = item if isinstance(item, tuple) else (item, "")
        if not G.connect_material_expressions(src, pin, out, name):
            raise RuntimeError("Missing input " + name)
    return out


def connect(src, prop, pin=""):
    if not G.connect_material_property(src, pin, prop):
        raise RuntimeError("Could not wire " + str(prop))


def save(m):
    errors = G.recompile_material(m)
    if errors or not A.save_loaded_asset(m, False):
        raise RuntimeError(f"Cannot compile or save {m.get_name()} {errors}")
    u.log("FALCON_SAVED " + m.get_name())


def mask(m, src, alpha, y):
    select = node(m, u.MaterialExpressionComponentMask, -215, y,
                  r=not alpha, g=not alpha, b=not alpha, a=alpha)
    if not G.connect_material_expressions(src, "", select, ""):
        raise RuntimeError("Cannot split RGBA")
    return select



noise="""
struct F {
 float2 rot(float2 v,float c=.8,float s=.6){return float2(c*v.x-s*v.y,s*v.x+c*v.y);}
 float4 field(Texture2D tex,SamplerState sm,float2 v){return Texture2DSample(tex,sm,v/32.);}
 float wave(Texture2D tex,SamplerState sm,float2 v){return 2*Texture2DSample(tex,sm,v/256.).r-1;}
 float fractal(Texture2D tex,SamplerState sm,float2 v){return 2*field(tex,sm,v).g-1;}
 float hash(float2 q){float3 x=frac(q.xyx*.1031);x+=dot(x,x.yzx+33.33);return frac((x.x+x.y)*x.z);}
 float n(float2 q){float2 p=floor(q),a=frac(q);a=a*a*(3-2*a);
 return lerp(lerp(hash(p),hash(p+float2(1,0)),a.x),lerp(hash(p+float2(0,1)),hash(p+1),a.x),a.y);}
 float fb(float2 q){return n(q)*.54+n(q*2.13)*.26+n(q*4.46)*.13+n(q*9.2)*.07;}
};
F f;
float3 p=Pos*.01;
"""
def surface(name,body,lit=False,rough=.86):
    if A.does_asset_exist(ROOT+"/M_"+name) and name not in ("Fir","Granite","Alpine") and "-DetailOnly" in u.SystemLibrary.get_command_line():
        return
    m=material("M_"+name,shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT if lit else u.MaterialShadingModel.MSM_UNLIT)
    if name in ("Fir","Granite"): props(m,used_with_instanced_static_meshes=True)
    vc=node(m,u.MaterialExpressionVertexColor,-970,160)
    inputs=dict(Pos=node(m,u.MaterialExpressionWorldPosition,-970,-250),Tint=vc,
        Nrm=node(m,u.MaterialExpressionPixelNormalWS,-970,-100),
        ViewDir=node(m,u.MaterialExpressionCameraVectorWS,-970,30),
        ClockSec=node(m,u.MaterialExpressionScalarParameter,-970,310,parameter_name="Seconds",default_value=0.))
    if name in ("Granite","Fir"):
        inputs["KindUV"]=node(m,u.MaterialExpressionTextureCoordinate,-1260,140)
        inputs["HeightAO"]=(vc,"A")
    if name=="River":
        inputs["Banks"]=node(m,u.MaterialExpressionTextureObjectParameter,-1450,450,parameter_name="ReliefMap",
            texture=A.load_asset(ROOT+"/T_Field"),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        for i in range(7):
            key="Shadow"+str(i)
            inputs[key]=node(m,u.MaterialExpressionVectorParameter,-1520,650+190*i,parameter_name=key,
                default_value=u.LinearColor(2000,2000,0,1))
    if name=="Quill":
        inputs["Span"]=(vc,"A")
        inputs["Layer"]=node(m,u.MaterialExpressionTextureCoordinate,-960,460)
    if name in ("Fir","Granite"):
        inputs["InstanceTint"]=node(m,u.MaterialExpressionPerInstanceCustomData3Vector,-965,615,data_index=0,const_default_value=u.LinearColor(1,1,1))
    if name in ("Sky","River","Granite","Alpine","Atmosphere"):
        vol=name=="Atmosphere"
        inputs["Weather" if vol else "FieldTex"]=node(m,u.MaterialExpressionTextureObject,-967,755,
            texture=A.load_asset(ROOT+("/T_Inversion" if vol else "/T_Field")),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        inputs["EyePos"]=node(m,u.MaterialExpressionCameraPositionWS,-960,925)
        if vol:
            inputs["DepthCm"]=node(m,u.MaterialExpressionSceneDepth,-955,1080)
    if name in ("Falls","Atmosphere"):
        props(m,blend_mode=u.BlendMode.BLEND_TRANSLUCENT)
        rgba=custom(m,name,noise+body,inputs,4)
        connect(mask(m,rgba,False,-85),P.MP_EMISSIVE_COLOR)
        connect(mask(m,rgba,True,85),P.MP_OPACITY)
        save(m)
        return
    if name in ("Alpine","Granite"):
        props(m,tangent_space_normal=False)
        # Use the untouched mesh normal for both projections. PixelNormalWS would feed back.
        inputs.pop("Nrm")
        head=noise+(SHADERS/"RockProjection.hlsl").read_text()
        bump=custom(m,name+" World Normal",head+(SHADERS/"RockNormal.hlsl").read_text(),inputs)

        connect(bump,P.MP_NORMAL)
        c=custom(m,name,head+body,inputs)
    else:
        c=custom(m,name,noise+body,inputs)
    if lit:
        connect(c,P.MP_BASE_COLOR)
        connect(node(m,u.MaterialExpressionConstant,-200,250,r=rough),P.MP_ROUGHNESS)
        connect(node(m,u.MaterialExpressionConstant,-230,342,r=.045 if name=="Fir" else .23),P.MP_SPECULAR)
        ambient={"Granite":".17,.202,.257","Fir":".21,.247,.254","Alpine":".216,.256,.375"}.get(name,".33,.39,.49")
        glow=custom(m,"Skylight","return Col*float3("+ambient+");",dict(Col=c))
        connect(glow,P.MP_EMISSIVE_COLOR)
    else:
        connect(c,P.MP_EMISSIVE_COLOR)
    save(m)

def shader(name,lit=False):
    surface(name,(SHADERS/(name+".hlsl")).read_text(),lit)

shader("Atmosphere")
shader("Sky")
shader("Alpine",True)
shader("Granite",True)
shader("Fir",True)
surface("Gull","return Tint;",True)
surface("Quill","""

float u=Tint.x,v=Tint.y*2-1,variation=Tint.z,r=abs(v),span=Span;
bool primary=Layer.x>.75;
float whisker=u-.159*r-.038*r*r;
float4 grain=f.n(float2(whisker*13+variation,.47*v));
float strand=f.n(float2(whisker*(primary?176:84),v*1.8)+variation)*2-1;
    float stripes=.5f+.5f*cos(6.2831853*(u*(primary?5.4f:2.61f)+.24f*v+.226f*variation+.16f*grain.g));
    float bands=smoothstep(.42f,.87f,stripes)*smoothstep(.041f,.84f,r)*smoothstep(.92f,.64f,u);
    float tip=smoothstep(.815f,.993f,u);
    float border=smoothstep(.63f,.974f,r);
    float shaft=1-smoothstep(.012f,.048f+.06f*(1-u),r);
    float frost=smoothstep(.913f,.994f,u+.022f*(grain.b-.5f));
    float3 slate=lerp(float3(.024f,.036f,.056f),float3(.114f,.151f,.222f),.42f*variation+.24f*(1-span));
    float3 dark=float3(.043f,.046f,.053f);
    float3 color=primary?dark:slate;
    color*=.81f+.23f*strand+.37f*grain.g;
    color=lerp(color,float3(.23f,.237f,.242f),bands*(primary?.50f:.36f));
    color*=1-.37f*tip;
    color=lerp(color,float3(.184f,.187f,.178f),shaft*.79f);
    color+=float3(.097f,.086f,.064f)*(.27f*border+.73f*frost);
return (Layer.x<.25?slate*.58:color)*1.34;
""",True)
shader("River")
surface("Falls","""float age=sqrt(max(0,51.98-p.z)*.20387);
float2 uv=float2((p.x-471.1+.42*age)/(.84+.202*age),ClockSec-age);
float thread0=f.n(uv*float2(.661,1.56));
float grain=f.n(uv*float2(3.8,4.9)+.6*thread0);
float detail=f.n(uv*float2(14.2,11.4)+grain*.29);
float life=age*.306;
float2 local=p.yx-float2(-41.57,469.8);
if(Tint.r>.5){
 float3 plume=float3(local.x-.55*p.z,p.z*.915,local.y-.1*p.z);
 float radius=length(plume*float3(.196,.17,.132));
 float spray=f.fb(plume.xz*.22+float2(.07,-.31)*ClockSec+plume.y*.14);
 float alpha=.365*smoothstep(1.64,.28,radius-.67*(spray-.5))*saturate(2*spray-.32);
 return float4(.44,.58,.71,alpha);
}
float twist=f.n(float2(uv.x*.96,2+ClockSec*.061))*2-1;
float thickness=.42+.62*twist+2.17*(thread0-.5)+1.57*(grain-.38)+1.03*(detail-.5);
float tendril=smoothstep(5.72,1.14,abs(uv.x)+.5*(thread0-.5));
float density=(1.18-life*.89)*tendril*max(.002,thickness-abs(uv.x)*.08)*2.55*smoothstep(0,5,51.98-p.z);
float dh=(.25+.79*grain+.57*detail)*(.84+.34*thread0);
return float4(float3(.395,.539,.717)*(.49+.45*dh)*(.79+.41*(1-life)),1-exp(-density*.73));""")
if not A.does_asset_exist(ROOT+"/soundtrack"):
    task=props(u.AssetImportTask(),filename=str(SHADERS.parent/"Content/Falcon/soundtrack.wav"),destination_path=ROOT,automated=True,save=True)
    TOOLS.import_asset_tasks([task])
if not A.does_asset_exist(MAP):
    assert L.new_level(MAP)
    def spawn(cls,rot=u.Rotator()):
        return E.spawn_actor_from_class(cls,u.Vector(0,0,0),rot)
    light=spawn(u.DirectionalLight,u.Rotator(pitch=-24.3,yaw=-176.56)).get_component_by_class(u.DirectionalLightComponent)
    props(light,mobility=u.ComponentMobility.MOVABLE,intensity=5.2,dynamic_shadow_distance_movable_light=56000.,dynamic_shadow_cascades=4)
    light.set_light_color(u.LinearColor(1,.85,.68))
    fog=spawn(u.ExponentialHeightFog).get_component_by_class(u.ExponentialHeightFogComponent)
    fog.set_fog_density(.009)
    fog.set_fog_height_falloff(.047)
    fog.set_fog_inscattering_color(u.LinearColor(.48,.635,.82))
    sky=spawn(u.StaticMeshActor)
    sky.set_actor_scale3d(u.Vector(85000,85000,85000))
    sm=sky.static_mesh_component
    sm.set_static_mesh(A.load_asset("/Engine/BasicShapes/Sphere"))
    sm.set_material(0,A.load_asset(ROOT+"/M_Sky"))
    sm.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    sm.set_cast_shadow(False)
    spawn(u.PlayerStart).set_actor_location(u.Vector(-64607,-21479,79523),False,False)
    assert L.save_current_level()
assert L.load_level(MAP)
for actor in E.get_all_level_actors():
    if isinstance(actor,u.ExponentialHeightFog):
        actor.get_component_by_class(u.ExponentialHeightFogComponent).set_fog_density(0.)
    if isinstance(actor,u.DirectionalLight):
        light=actor.get_component_by_class(u.DirectionalLightComponent)
        props(light,dynamic_shadow_distance_movable_light=225000.,dynamic_shadow_cascades=5,intensity=5.4)
        light.set_light_color(u.LinearColor(1.,.75,.52))
assert L.save_current_level()
assets=A.list_assets(ROOT)
assert len(assets)>=10
u.log("FALCON_READY "+str(assets))
