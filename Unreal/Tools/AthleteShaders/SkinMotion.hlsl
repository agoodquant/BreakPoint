// Two continuous height fields in face UVs, illuminated by the same
// light as the scan. Separate forehead, orbit and mouth responses on
// the shot clock. Positive U is the player's left on this mesh.
float2 p=float2(abs(Coord.x-.5),Coord.y);
float side=smoothstep(-.018,.018,Coord.x-.5);
float cheek=lerp(Pull.g,Pull.r,side);
float lowerFace=smoothstep(.43,.513,p.y);
float lids=smoothstep(.329,.376,p.y);
float mouth=smoothstep(.536,.592,p.y);
float central=1.-smoothstep(.061,.107,p.x);
float bridge=saturate(.7*cheek+.36*Act.x+.32*Act.y);
float press=lerp(Act.x,lerp(.62*Act.x,bridge,central),lids);
press=lerp(press,.39*Act.z+.51*Act.y+.71*cheek,lowerFace);
press=lerp(press,Pull.b,smoothstep(.58,.62,p.y));
float lift=lerp(1.39*Raised,.923*Act.y+.688*cheek,lids);
lift=lerp(lift,.69*Act.y+.43*Act.z+.24*cheek,lowerFace);
lift=lerp(lift,.94*Blow+.226*Pull.b+.15*Act.z,mouth*central);
// No UV wraps onto hair or throat. A fraction of the folds stays in
// the resting skin. Linear sampling filters the same slopes on a cut.
float edge=max(abs(Coord.x-.5),abs(Coord.y-.421875));
float span=1.-smoothstep(.228,.248,edge);
float px=max(fwidth(Coord.x),fwidth(Coord.y));
float fade=span*(1.-smoothstep(.0027,.0091,px));
float a=saturate(.105+1.09*press);
float b=saturate(.129+lift);
float2 slope=((Press.xy-.50196)*a+(Lift.xy-.50196)*b)*.982;
float shelter=saturate(Press.b*a+Lift.b*b);
float flush=saturate(PressHeat*max(a-.105,0.)+LiftHeat*max(b-.129,0.));
return float4(slope,shelter,flush)*fade;
