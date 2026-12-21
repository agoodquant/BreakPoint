// Coarser sheen on moving limbs, with small patches of moisture.
// Use the deformed UV tangent frame for the matching normal map.
float2 cells=Coord*1197.;
float scale=max(fwidth(cells.x),fwidth(cells.y));
float3 h=frac(floor(cells).xyx*float3(.1307,.1201,.1067));
h+=dot(h,h.yzx+31.73);
float grain=(frac((h.x+h.y)*h.z)-.5)*(1.-smoothstep(1.06,4.6,scale));
float fine=Micro.x+.46*Micro.y;
float moisture=saturate(Activity)*(.66+.32*grain+.12*fine);
float fibres=.42*grain+.323*fine;
float edge=saturate(Glance);
float3 skin=Base.rgb*(1.+.058*fibres);
skin*=1.+float3(.045,-.037,-.055)*moisture;
float shade=Field.g;
skin+=edge*float3(.009,.006,.004)*(1.-shade);
skin*=1.-float3(.871,.946,.973)*shade;
skin*=1.+float3(-.134,-.045,-.023)*Field.b;
// Broad, dry planes over the knee and shin break up the reflection
// from the court lights. Keep the occasional bright sweat bead.
float leg=1.-smoothstep(-.39,-.18,Site.x);
float knee=1.-smoothstep(.035,.28,abs(-Site.x-1.));
float rough=Dry+leg*(.046+.037*knee)-(.113-.034*leg)*moisture+
            .049*fibres-.093*moisture*smoothstep(.163,.47,grain);
return float4(skin,clamp(rough+.172*shade,.27,.73));
