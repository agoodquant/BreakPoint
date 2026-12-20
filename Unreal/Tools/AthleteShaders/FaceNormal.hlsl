// Blend the scanned base normals with finer pores. Change slope at a
// compression fold, without baking a dark stripe into the player's face.
float2 uv=float2(abs(Coord.x-.5),Coord.y);
float px=max(fwidth(Coord.x),fwidth(Coord.y));
float tiny=1.-smoothstep(.001,.0048,px);
float mask=smoothstep(.16,.264,uv.y)*(1.-smoothstep(.71,.86,uv.y));
float pores=(.251+.17*mask)*tiny;
float lip=1.-smoothstep(.52,1.24,length((uv-float2(0.,.581))*float2(10.,24.)));
// The neck covers more skin per texel than the centre of the face.
float throat=smoothstep(.638,.784,uv.y);
float2 bump=Detail.xy*lerp(1.035,1.239,mask)*(1.-.285*throat);
bump+=Micro.xy*pores*(1.-.77*lip-.57*throat);
bump+=Motion.xy;
// Fine radial creases interrupt the sheen on a stretched lower lip.
// Resolve them only on the close lens to avoid shimmer on the baseline.
float seal=1.-smoothstep(.057,.081,uv.x);
float wetLip=seal*smoothstep(.548,.563,uv.y)*(1.-smoothstep(.612,.625,uv.y));
float s=Coord.x+.92*(Coord.x-.5)*(Coord.y-.585)+.0006*sin(99.*Coord.y);
float groove=sin(s*1324.+2.14*sin(315.*s))+.44*sin(2183.*s+.58*sin(85.*s));
bump.x+=groove*wetLip*(.043-.018*saturate(Act.z))*tiny;
// The same field controls normal deflection and surface roughness.
bump+=.483*Beads.xy;
return normalize(float3(bump,max(.34,Detail.z)));
