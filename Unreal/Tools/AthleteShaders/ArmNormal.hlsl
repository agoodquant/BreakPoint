// Convert centimetres of raised skin into the moving tangent frame.
// Local UV islands stretch differently and can be mirrored. Project the
// height derivatives onto the same U direction as SurfaceDirection.
float3 a=ddx(Position),b=ddy(Position);
float2 x=ddx(Coord),y=ddy(Coord);
float2 dh=float2(ddx(Field.x),ddy(Field.x));
float order=sign(x.x*y.y-x.y*y.x);
float3 u=(a*y.y-b*x.y)*order;
float3 v=(b*x.x-a*y.x)*order;
float lu=max(1.e-8,length(u));
float3 tangent=u/lu;
float shear=dot(v,tangent);
float lv=max(1.e-8,length(v-tangent*shear));
float du=order*dot(dh,float2(y.y,-x.y))/lu;
float dv=(order*dot(dh,float2(-y.x,x.x))-du*shear)/lv;
float2 tilt=clamp(float2(du,dv),-.274,.274);
float2 normal=Detail.xy*1.235+Micro.xy*.308-tilt;
return normalize(float3(normal,max(.33,Detail.z)));
