// Convert the measured height to a surface gradient in centimetres.
// A shared shoulder vertex can belong to two different pattern pieces.
// At the boundary ignore discontinuous UV derivatives and retain the
// smooth normal of the actual deformed shirt.
float3 n=normalize(NormalWS);
float3 dx=ddx(Position),dy=ddy(Position);
float3 x=cross(dy,n),y=cross(n,dx);
float area=dot(dx,x);
float2 delta=float2(ddx(Field.x),ddy(Field.x));
float3 slope=(x*delta.x+y*delta.y)*sign(area)/max(1.e-7,abs(area));
float span=max(fwidth(Coord.x),fwidth(Coord.y));
float mask=(1.-smoothstep(.024,.084,span))*smoothstep(.002,.14,abs(area)/max(1.e-7,length(x)*length(y)));
slope*=mask*min(1.,.379*rsqrt(max(1.e-6,dot(slope,slope))));
return normalize(n-slope);
