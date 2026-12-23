// Material kind comes from grove.hpp. Bark, needles and alder leaves have separate responses.
float kind=KindUV.x;
float3 tint=InstanceTint*Tint;
float ao=lerp(.38,1.08,saturate(HeightAO));
float3 wood=Tint*float3(.156,.114,.078);
float3 foliage=tint*(kind>3.5?float3(.49,.45,.38):float3(.29,.40,.245));
float grain=f.n(float2(p.x+.73*p.y,p.z)*float2(16,2.5));
return kind<2.5?wood*(.52+.72*grain):foliage*ao*(.93+.14*f.n(p.xy*.31));
