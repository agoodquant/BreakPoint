// Blend the scanned base normals with finer pores. Change slope at a
// compression fold, without baking a dark stripe into the player's face.
float2 uv=float2(abs(Coord.x-.5),Coord.y);
float side=Coord.x<.5 ? -1. : 1.;
float px=max(fwidth(Coord.x),fwidth(Coord.y));
float small=1.-smoothstep(.0024,.0081,px);
float tiny=1.-smoothstep(.001,.0048,px);
float mask=smoothstep(.16,.264,uv.y)*(1.-smoothstep(.71,.86,uv.y));
float pores=(.251+.17*mask)*tiny;
float lip=1.-smoothstep(.52,1.24,length((uv-float2(0.,.581))*float2(10.,24.)));
// The neck covers more skin per texel than the centre of the face.
float throat=smoothstep(.638,.784,uv.y);
float2 bump=Detail.xy*lerp(1.035,1.239,mask)*(1.-.285*throat);
bump+=Micro.xy*pores*(1.-.77*lip-.57*throat);
// Two vertical furrows between the brows and a broken, shallow arch.
float v=uv.y-.305;
float bow=uv.x-(.0145-.132*v+.0012*sin(111.*v+side));
float bridge=1.-smoothstep(.018,.061,abs(v));
float g=bow/.0051;
float h=(bow-.0102-.064*v)/.0039;
float brow=g*exp(-g*g)+.422*h*exp(-h*h);
bump.x-=side*(.069+.39*Act.x)*bridge*brow*small;
bump.y-=.132*(.069+.39*Act.x)*bridge*brow*small;
float w=(uv.y-.251-.414*uv.x*uv.x+.0016*sin(58.*uv.x))/.0041;
float across=1.-smoothstep(.048,.172,uv.x);
bump.y-=(.067+.332*Raised)*w*exp(-w*w)*across*small;
// The cheek carries the corner of the mouth. The nasolabial fold and
// the two short creases behind the eye catch the light during the drive.
float y=saturate((uv.y-.486)/.132);
float nose=.046+.072*y+.011*sin(y*3.14);
float crease=(uv.x-nose)/.007;
float lengthMask=smoothstep(0.,.225,y)*(1.-smoothstep(.678,1.,y));
float dy=.548+.262*cos(y*3.14);
bump+=float2(-side,dy)*(.074+.245*Act.y)*crease*exp(-crease*crease)*lengthMask*small;
float t=uv.x-.168;
float eye=smoothstep(-.013,.004,t)*(1.-smoothstep(.009,.053,t));
float a=(uv.y-.384-.29*t-.0015*sin(108.*t))/.0036;
float b=(uv.y-.395-.56*t+.0009*sin(126.*t))/.0029;
bump.y-=(.074+.241*Act.y)*eye*(a*exp(-a*a)+.61*b*exp(-b*b))*tiny;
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
