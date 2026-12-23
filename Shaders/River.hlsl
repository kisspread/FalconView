// Wave spectrum and foam adapted from water.metal, in the original Y-up coordinates.
float t=ClockSec;
p=p.yzx;
float dist=distance(p,EyePos.yzx*.01);
float2 xz=p.xz;
float z=p.z;
float cx=30*(1-cos(max(z,0)*.0112))+6.5*sin(z*.015)-56*smoothstep(225,475,z)+100*smoothstep(660,1180,z)-55*smoothstep(-50,-385,z)+28*smoothstep(-90,-190,z);
float2 q=float2(p.x-cx,z-2.57*t);
float3 sun=normalize(float3(.06,.453,1)),solar=float3(1.74,1.26,.802);
float3 rd=-ViewDir.yzx;
float4 w=float4(Tint,1);
struct Waves{
 float height(Texture2D tex,SamplerState sm,float2 q,float t,float2 w){
 float swell=Texture2DSampleLevel(tex,sm,(q*float2(.34,.68)+float2(.3,-.09)*t)/256,0).r*2-1;
 float crossWind=Texture2DSampleLevel(tex,sm,(mul(float2x2(.82,.573,-.573,.82),q)*1.08+float2(.417,.31)*t)/256,0).r*2-1;
 float crests=Texture2DSampleLevel(tex,sm,(q*float2(.91,1.91)+.3*crossWind)/32,0).g*2-1;
 float roll=Texture2DSampleLevel(tex,sm,(mul(float2x2(.8,-.6,.6,.8),q*.17)+.171*t)/32,0).g*2-1;
 float eddy=Texture2DSampleLevel(tex,sm,(q*float2(1.17,1.62)+.45*float2(crests,swell))/256,0).r*2-1;
 return .052*swell+.021*crossWind+.016*crests+.061*roll+.099*w.g+w.r*(.183*crossWind+.112*crests+.085*eddy);
 }
};
Waves waves;
float dh=clamp(dist*.00047,.012,.119);
float2 l=float2(dh,0);
float2 slope=float2(waves.height(FieldTex,FieldTexSampler,q+l,t,w.rg)-waves.height(FieldTex,FieldTexSampler,q-l,t,w.rg),
waves.height(FieldTex,FieldTexSampler,q+l.yx,t,w.rg)-waves.height(FieldTex,FieldTexSampler,q-l.yx,t,w.rg))/(2*dh);
float2 fine=f.field(FieldTex,FieldTexSampler,f.rot(q*float2(5.1,7.3))+.14*t).rg-.5;
fine+=.73*(f.field(FieldTex,FieldTexSampler,f.rot(q*18,.67,-.74)-.56*t).br-.5);
slope+=fine*(.132+.43*w.r)*smoothstep(250,13,dist);
float3 n=normalize(float3(-slope.x,1,-slope.y));
float3 refl=reflect(rd,n);
refl.y=abs(refl.y);
float fres=.039+.961*pow(1-saturate(dot(-rd,n)),5);
float canyon=smoothstep(293,415,z)*smoothstep(735,624,z);
float2 texel=1./float2(1536,3072);
float2 baseUV=(p.xz+768.5)*texel;
float4 bed=Texture2DSampleLevel(Banks,BanksSampler,baseUV,0);
float lit=bed.a;
float depth=clamp(-bed.r,.03,16.0);
float variation=f.fractal(FieldTex,FieldTexSampler,q*float2(.13,.057))*.19+f.fractal(FieldTex,FieldTexSampler,xz*.034)*.22;
float lake=smoothstep(760,1100,z);
float3 deep=lerp(float3(.009,.123,.117),float3(.004,.045,.057),lake)*(1+variation*2.35)*(.52+.73*lit)*(.93-.62*n.z);
float3 absorption=exp(-depth*float3(.94,.389,.342));
float4 gravel=f.field(FieldTex,FieldTexSampler,(p.xz-depth*n.xz)*2.1);
float caustic=1-smoothstep(.014,.092,gravel.a);
float3 pebble=lerp(float3(.039,.042,.035),float3(.23,.214,.151),saturate(1.15*gravel.g+.21*gravel.r));
deep=lerp(deep,pebble*(float3(.17,.267,.384)+lit*.81*solar)*(.9+.62*caustic),absorption);
// Trace the reflected ray through the generated terrain and canopy heights.
float3 sky=lerp(float3(.42,.57,.78),float3(1.1,.95,.84),pow(saturate(dot(refl,sun)),5));
float reach=1.35,vis=1,forest=0,hit=900;
[loop] for(int j=0;j<32;j++){
 float2 loc=baseUV+texel*reach*refl.xz;
 if(any(loc<0)||any(loc>1))break;
 float4 bank=Texture2DSampleLevel(Banks,BanksSampler,loc,0);
 float cover=smoothstep(-.23,.25,(bank.g-reach*refl.y-.14)/(1+.016*reach));
 if(cover>0){
  hit=min(hit,reach);forest=max(forest,bank.b*cover);vis*=1-cover;
  if(vis<.01)break;
 }
 reach=reach*1.17+1.36;
}
float3 rock=lerp(float3(.037,.046,.07),float3(.024,.04,.021),forest);
float3 mirror=lerp(rock+float3(.12,.149,.175)*(1-exp(-hit*.002)),sky,vis);
float shine=saturate(dot(refl,sun));
mirror+=solar*(17*pow(shine,1850)+.9*pow(shine,118)+.129*pow(shine,14))*vis*lit;
float3 water=lerp(deep,mirror,min(.975,fres));
float2 uv=q+float2(.327,.15)*f.fractal(FieldTex,FieldTexSampler,q*.85);
float4 web=f.field(FieldTex,FieldTexSampler,uv*float2(1.4,.71));
float4 spume=f.field(FieldTex,FieldTexSampler,uv*float2(7.31,4.87)+.663*web.gb+t*.132);
float patches=f.fractal(FieldTex,FieldTexSampler,uv*float2(.27,.178)+web.br*.26);
float energy=w.r,froth=w.g;
float potential=.34*smoothstep(.42,.04,depth)*smoothstep(-.12,.37,energy+.18)+froth*.57+energy*(.225+.29*patches)+.13*patches+energy*.35*(1-n.y);
float bubbles=.61*web.g+.51*spume.g+.19*spume.r+.19*web.a;
float foam=smoothstep(.954,1.443,bubbles+potential)*smoothstep(.053,.386,potential+.17*web.a);
float flecks=f.field(FieldTex,FieldTexSampler,f.rot(uv*18)).r;
foam+=smoothstep(.71,.87,flecks)*smoothstep(.078,.67,froth+.11*web.g)*.71;
float3 spray=(float3(.232,.343,.458)+lit*solar*.65)*(.52+.45*spume.g+.21*web.g)*(.67+.31*n.y);
float shadow=0;
if(t>4.8 && t<22.4){
 float2 centers[7]={Shadow0.xy,Shadow1.xy,Shadow2.xy,Shadow3.xy,Shadow4.xy,Shadow5.xy,Shadow6.xy};
 [unroll]for(int i=0;i<7;i++){
  float2 ds=(p.xz-centers[i]+.087*slope)*float2(1.17,1.82);
  shadow=max(shadow,exp(-dot(ds,ds)*2.5));
 }
}
return lerp(water,spray,saturate(foam))*(1-.72*shadow);
