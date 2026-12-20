// A handful of fibres share one strip. Keep the lobe aligned with its
// length as the head turns. The broad source represents open sky above
// the court. The engine still lights and shadows the surface normally.
float3 v=normalize(Observer);
float3 a=normalize(Axis);
float3 n=normalize(NormalWS);
float3 h=normalize(v+float3(.04,-.097,1.027));
float u=Coord.x;
float t=saturate(Coord.y);
float rise=dot(a,h)-.075*dot(n,h);
float longitudinal=exp2(-21.*rise*rise);
float along=exp2(-6.3*rise*rise);
float exposed=smoothstep(.035,.76,t)*saturate(.35+.71*n.z);
float roll=1.-.31*u*u;
float ribbon=roll*(.947+.081*cos(10.5*u+2.2*t)*saturate(1.-2.92*fwidth(u)));
float lobe=exposed*roll*(.42*along+.58*longitudinal);
float3 melanin=Pigment*Pigment*float3(.946,.892,.843);
float3 sky=float3(.0068,.0062,.0058)*lobe;
float gloss=.535+.061*u*u-.089*lobe;
return float4(melanin*ribbon+sky,gloss);
