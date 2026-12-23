// Tangent-plane perturbation preserves the world scale on vertical cliffs.
float scale=lerp(1.,.23,smoothstep(40,380,range));
float4 b=stoneField.read3(FieldTex,FieldTexSampler,p*(.39*scale),w);
float4 c=stoneField.read3(FieldTex,FieldTexSampler,p*(2.47*scale),w);
float4 d=stoneField.read3(FieldTex,FieldTexSampler,p*(14.9*scale),w);
float3 perturb=float3(b.r-c.b,b.b-d.g,c.r-b.g);
perturb+=float3(d.b-c.r,c.g-b.g,d.r-c.b)*.55;
float k=lerp(.57,.39,smoothstep(40,3200,range));
float3 normal=normalize(geo+k*(perturb-geo*dot(geo,perturb)));
return normal.zxy;
