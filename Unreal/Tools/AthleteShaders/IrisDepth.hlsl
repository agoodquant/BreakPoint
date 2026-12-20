// Ray has already crossed the wet surface. Intersect it with the
// iris plane, in units of the globe diameter. The optical dome flattens
// at the limbus where the iris meets the wall of the eye.
float3 forward=normalize(Axis);
float3 right=normalize(float3(-forward.y,forward.x,0.));
float3 down=cross(right,forward);
float2 p=Coord-.5;
float r2=dot(p,p);
float sag=.361-sqrt(max(.055,.361*.361-r2));
float depth=max(0.,.111-sag);
float3 direction=normalize(Ray);
float travel=depth/max(.38,-dot(direction,forward));
float2 offset=float2(dot(direction,right), dot(direction,down));
return Coord+travel*offset;
