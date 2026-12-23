// All rock features are evaluated in metres in the original (Y-up) coordinate frame.
p=p.yzx;
float range=length(EyePos.yzx*.01-p);
float3 geo=normalize(Parameters.TangentToWorld[2].yzx);
geo*=dot(geo,ViewDir.yzx)<0?-1:1;
float3 w=geo*geo;
w=w*w;
w/=max(1.e-7,w.x+w.y+w.z);
struct StoneField {
 float4 read3(Texture2D tex,SamplerState sm,float3 q,float3 weight){
  float2 x=float2(.96*q.z+.28*q.y,.96*q.y-.28*q.z);
  float2 y=float2(.8*q.x-.6*q.z,.6*q.x+.8*q.z);
  float2 z=float2(.96*q.x-.28*q.y,.28*q.x+.96*q.y);
  float4 a=Texture2DSampleBias(tex,sm,x/32+float2(.231,.783),-.42);
  float4 b=Texture2DSampleBias(tex,sm,y/32+float2(.512,.237),-.42);
  float4 c=Texture2DSampleBias(tex,sm,z/32+float2(.847,.349),-.42);
  return a*weight.x+b*weight.y+c*weight.z;
 }
};
StoneField stoneField;
