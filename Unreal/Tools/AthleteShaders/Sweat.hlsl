// Sparse sweat beads in the skin atlas. Positions, radius and runoff use
// separate random values per cell. Effort comes from the recorded rally.
// Return the change in normal slope and the wet fraction of this pixel.
float2 tex=Coord*float2(89.,94.);
float2 unitWidth=fwidth(tex);
float span=max(unitWidth.x,unitWidth.y);
float2 uv=float2(abs(Coord.x-.5),Coord.y);
float temp=smoothstep(.158,.932,Effort);
float temple=1.-smoothstep(.36,1.25,length((uv-float2(.207,.328))*float2(17.,7.63)));
float brow=1.-smoothstep(.494,1.14,length((uv-float2(.03,.23))*float2(6.7,13.7)));
float cheek=1.-smoothstep(.407,1.18,length((uv-float2(.144,.451))*float2(12.,16.)));
float nose=1.-smoothstep(.128,1.,length((uv-float2(.023,.416))*float2(24.,12.)));
float throat=1.-smoothstep(.22,.91,length((uv-float2(.139,.785))*float2(10.,15.)));
float zone=max(max(temple,brow),max(.61*cheek,max(.78*nose,.49*throat)));
float3 k=frac(floor(tex).xyx*float3(.1031,.103,.0973));
k+=dot(k,k.yzx+33.33);
float3 random=frac((k.xxy+k.yzz)*k.zyx);
float birth=smoothstep(.79,.93,random.z+.087*temp);
float mask=zone*(.32+.68*temp)*birth*(1.-smoothstep(.06,.196,span));
float2 d=frac(tex)-.5-.53*(random.xy-.5);
float radius=.063+.076*random.x+.035*temp;
float lengthen=smoothstep(.80,.99,random.y)*temp;
d.y=(d.y-.037*lengthen)/(1.+.56*lengthen);
float pad=clamp(span*.57,.009,.155);
float within=1.-smoothstep(radius-pad,radius+pad,length(d));
float wet=mask*within;
return float3(wet*d/radius,wet);
