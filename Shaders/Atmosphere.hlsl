// Inversion deck, adapted from Peregrine weather.metal. Work in metres, Y up.
struct Deck {
float sq(float x){return x*x;}
float sstep(float a,float b,float x){float t=saturate((x-a)/(b-a));return t*t*(3-2*t);}
float window(float a,float b,float c,float d,float x){return sstep(a,b,x)*sstep(d,c,x);}
float4 cloudTex(Texture3D tex,SamplerState sm,float3 uv){return Texture3DSampleLevel(tex,sm,uv,0);}
float3 air(float3 color,float3 o,float3 d,float dist,float3 sun){
    float h=max(0.f,o.y+d.y*dist*.45f);
    float3 optical=float3(.000092,.000123,.000176)*dist*exp(-h*.00055f);
    optical+=float3(.00026f,.00029f,.00036f)*dist*exp(-h*.0047f);
    float3 T=exp(-optical);
    float co=saturate(dot(sun,d));
    float3 fog=float3(.34f,.46f,.694f)+float3(1.74,1.26,.802)*(.04f*co+.12f*pow(co,8.f)+.42f*pow(co,85.f));
    fog*=.72f+.28f*sstep(0,560,h);
    return lerp(fog,color,T);
}
// A broken mountain inversion. Erosion and the local shear are in world space,
// so the same billows can be seen above, inside, and below the cloud deck.
float cloudMass(Texture3D tex, SamplerState sm,float3 pos,float t,float level) {
    float3 p=pos+float3(-1.52f,.12f,-.47f)*(t-8);
    // Wind tears off the highest crests, leaving shreds of cloud close to
    // the eye. Follow the shear on the upper edge across the saddle.
    float cap=0;
    if(p.y>550 && p.x>-229 && p.x<202 && p.z<-302 && p.z>-870) {
        float3 v=p-float3(-29,697,-656);
        float3 w=p-float3(23,647,-352);
        float plume=1.f-length(v*float3(.0068f,.0148f,.00683f));
        float fracture=1.f-length(w*float3(.023f,.028f,.032f));
        if(max(plume,fracture)>-.36f) {
            float4 block=cloudTex(tex,sm,p/402.f+float3(.5f,.11f,.38f))-.5f;
            float4 fray=cloudTex(tex,sm,p/113.f+block.rgb*.087f+float3(0,-.01f*t,0))-.5f;
            float4 detail=cloudTex(tex,sm,p/36.f+.032f*fray.gbr)-.5f;
            float micro=dot(fray,float4(.39f,.28f,.19f,.175f))+dot(detail,float4(.141f,.153f,.095f,.065f));
            float tuft=plume+dot(block,float4(.94f,.48f,.28f,.13f))+.79f*micro;
            float filament=fracture+dot(block,float4(.41f,.51f,.28f,.24f))+micro;
            cap=.0167f*sstep(.21f,.787f,tuft)+.024f*sstep(.091f,.51f,filament);
            cap*=window(555.f,593.f,752.f,777.f,p.y)*sstep(-318.f,-349.f,p.z);
        }
    }
    if(pos.y>=715.f)return cap;
    float h=(p.y-512.f)/183.f;
    float3 uc=p/1610.f+float3(.62f,.75f,.127f);
    float4 large=cloudTex(tex,sm,uc*.377f+float3(.19f,-.116f,.54f));
    float4 cell=cloudTex(tex,sm,uc+float3(0,.013f*large.r,.022f*large.g));
    float base=dot(cell-.5f,float4(.92f,.48f,.269f,.141f))+.65f*(large.r-.5f)+.26f*(large.b-.5f);
    base+=.113f-.383f*sq(h+.16f*(large.r-.5f))-.18f*sstep(-.5f,-1.f,h);
    float2 local=p.xz-float2(0,-198-p.y*.355f);
    float4 tuft=cloudTex(tex,sm,p/259.f+float3(.33f,.23f,.097f));
    float tangle=dot(tuft-.5f,float4(.84f,.74f,.38f,.24f));
    float edge=local.y+.27f*local.x+16.f*(cell.b+cell.r-1)+26.f*tangle;
    float gap=max((edge-15.f)/(46.f+56.f*sstep(452,625,p.y)),max(-edge/102.f,max(-local.x/213.f,local.x/114.f)));
    gap+=.28f*(cell.g-.5f)+.19f*(cell.a-.5f)+.18f*(large.b-.5f);
    base-=.67f*sstep(1.49f,.87f,gap);
    base+=.173f*sstep(155,51,length(p.xz-float2(14,-235)))*sstep(62,115,local.y);
    base-=.328f*sstep(310.f,820.f,p.z)*sstep(1490.f,680.f,abs(p.x));
    base-=.122f*sstep(.38f,.84f,large.g);
    float curl=p.z+286.f+.11f*(p.y-475.f)+.28f*(p.x+10.f);
    curl+=sstep(5,59,abs(p.x+14.f))*(14.f*sin(.072f*p.x+.011f*p.y)+33.f*tangle)+6.2f*tangle;
    float puff=sq((p.x+5.f)/101.f)+sq((p.y-475.f)/47.f)+sq(curl/24.f);
    base=max(base,.608f*(1.f-puff)+.38f*(cell.g-.5f)+.29f*(cell.b-.5f));
    if(base<-.12f)return cap;
    float4 fine=cloudTex(tex,sm,p/341.f+float3(0,.13f+t*.00022f,.57f));
    base+=dot(fine-.5f,float4(.181f,.202f,.142f,.087f));
    if(level<.9f && base>-.06f) {
        float4 wisps=cloudTex(tex,sm,p/69.7f+float3(.91f,.26f,-t*.0013f));
        base+=(1-level)*dot(wisps-.5f,float4(.099f,.091f,.075f,.054f));
    }
    return cap+sstep(-.034f,.42f,base)*(.052f+.052f*sstep(1.2f,.45f,puff))*window(333,374,661,715,p.y);
}
float cloudLight(Texture3D vol, SamplerState sm,float3 p,float3 sun,float t,float scale){
    float tau=0;
    float step=8;
    [loop] for(int k=0;k<5;k++){
        if(p.y>777)break;
        tau+=cloudMass(vol,sm,p+sun*(.5f*step),t,.65f+.35f*scale)*step;
        p+=sun*step;
        step*=1.61f;
    }
    return tau;
}
float phaseHG(float g,float cosT){float q=1+g*g-2*g*cosT;return (1-g*g)/(q*sqrt(q));}
float4 overcast(Texture3D vol, SamplerState sm,float3 o,float3 rd,float3 sun,float t,float maxDist,float jitter,int quality) {
    float k=1/(abs(rd.y)>.0001f?rd.y:.0001f);
    float a=(333.f-o.y)*k,b=(777.f-o.y)*k;
    float lo=max(.04f,min(a,b)),hi=min(min(maxDist,14500.f),max(a,b));
    if(hi<=lo)return 0;
    float d=lo;
    float mu=dot(rd,sun);
    float hg=.255f*phaseHG(.73f,mu)+.40f*phaseHG(.39f,mu)+.345f*phaseHG(-.2f,mu);
    float3 sum=0;
    float transmit=1;
    int maxSteps=quality>0?132:80;
    [loop] for(int i=0;i<maxSteps && d<hi && transmit>.006f;i++) {
        float step=clamp(1.80f+.0103f*d,2.2f,39.f)*(quality>0?1.56f:2.35f);
        step=min(step,hi-d);
        float depth=d+jitter*step;
        float3 p=o+rd*depth;
        d+=step;
        float detail=sstep(350,2200,depth);
        float mass=cloudMass(vol,sm,p,t,detail);
        if(mass<.000025f)continue;
        float tau=cloudLight(vol,sm,p,sun,t,detail);
        float lighting=sstep(340,655,p.y);
        float powder=.53f+.47f*(1-exp(-mass*93.f));
        float multi=.35f*exp(-.37f*tau)+.117f*exp(-.095f*tau);
        float direct=.985f*hg*exp(-.986f*tau);
        float3 sky=float3(.201f,.33f,.605f)*(.132f+.45f*lighting+.19f*exp(-.49f*tau));
        float3 color=sky+float3(1.74,1.26,.802)*(.646f*direct+multi)*powder;
        if(depth<88.f && o.y<681) {
            float4 trace=cloudTex(vol,sm,p/131.f+float3(-t*.012f,t*.001f,.09f))-.5f;
            float warp=dot(trace,float4(1.42f,.61f,.374f,.21f));
            float gust=sstep(88,24,depth)*window(432,473,612,658,p.y);
            color*=1+gust*(.13f*warp+.078f*dot(sun,rd));
            color+=gust*float3(1.74,1.26,.802)*(.017f+.014f*warp)*sstep(-.87f,.69f,mu);
        }
        color=air(color,o,rd,depth,sun);
        float tr=exp(-mass*step);
        sum+=transmit*(1-tr)*color;
        transmit*=tr;
    }
    return float4(sum,1-transmit);
}
};
Deck deck;
float3 eye=EyePos.yzx*.01;
float3 rd=-ViewDir.yzx;
float3 sun=normalize(float3(.06,.453,1));
float dist=DepthCm*.01/max(.38,abs(dot(ViewDir,Nrm)));
if(dist<1.8)return 0;
float jitter=.27+.46*frac(52.982*frac(dot(Parameters.SvPosition.xy,float2(.06711056,.00583715))));
float4 cloud=deck.overcast(Weather,WeatherSampler,eye,rd,sun,ClockSec,dist,jitter,1);
float h=max(0,eye.y+.45*rd.y*dist);
float low=exp(-.0048*h);
float co=saturate(dot(rd,sun));
float3 solar=float3(1.74,1.26,.802);
float deep=smoothstep(525,150,eye.y);
float3 haze=lerp(float3(.29,.401,.68),float3(.109,.171,.283),deep);
haze+=solar*(.03+.085*co*co+.152*pow(co,7)+.46*pow(co,37));
float ground=1-smoothstep(27000,33000,dist);
float fog=ground*(1-exp(-dist*(.000114*exp(-.00035*h)+low*.000325)));
float alpha=cloud.a+fog*(1-cloud.a);
return float4((cloud.rgb*float3(1.08,1.04,1.095)+haze*(1-cloud.a)*fog)/max(1e-5,alpha),alpha);
