float3 d=-ViewDir.yzx,sun=normalize(float3(.06,.453,1)),solar=float3(1.74,1.26,.802);
bool reflected=false;
float time=ClockSec;
float mu=saturate(dot(d,sun)),h=max(d.y,.006f);
    float3 horizon=float3(.83f,.91f,1.04f);
    float3 sky=lerp(float3(.018f,.088f,.251f),horizon,exp(-h*5.9f));
    sky*=.78f+.26f*mu*mu;
    sky+=float3(1,.769f,.51f)*(.152f*pow(mu,5.f)+.38f*pow(mu,33.f)+.98f*pow(mu,180.f)+2.79f*pow(mu,1470.f));
    float2 uv=d.xz/h;
    float2 st=f.rot(uv*.68f,.61f,.79f);
    st.y+=.155f*f.wave(FieldTex,FieldTexSampler,st*.9f)+.047f*f.fractal(FieldTex,FieldTexSampler,st*3.2f);
    float veil=f.fractal(FieldTex,FieldTexSampler,st*float2(.65f,2.4f)+float2(time*.00071f,0))+.37f*f.fractal(FieldTex,FieldTexSampler,st*float2(2.32f,14));
    veil+=.14f*f.fractal(FieldTex,FieldTexSampler,st*float2(7.8f,32.1f));
    float cloudCover=.61f+.39f*smoothstep(-.48f,.55f,f.fractal(FieldTex,FieldTexSampler,st*.96f+12.73f));
    sky=lerp(sky,float3(1,.99f,.97f)+solar*.48f*pow(mu,7.f),.42f*cloudCover*smoothstep(.077f,.92f,veil)*smoothstep(.015f,.24f,d.y));
    // The fine capillary ripples unresolved by the water surface spread
    // the reflected solar disc without adding energy to the highlights.
    sky+=solar*(reflected?10.25f*pow(mu,4310.f):104.f*smoothstep(.999971f,.999983f,mu));
    return sky;
