// The fine variation fades out beyond the portrait camera. It lives on the
// face UVs so it does not crawl across the cheek as the camera moves.
float2 cell=Coord*1560.;
float2 stepUV=fwidth(cell);
float detail=1.-smoothstep(.91,4.4,max(stepUV.x,stepUV.y));
float3 key=frac(float3(floor(cell).xyx)*float3(.1031,.103,.0973));
key+=dot(key,key.yzx+33.33);
float noise=(frac((key.x+key.y)*key.z)-.5)*detail;
float2 f=frac(cell*.207);
f=f*f*(3.-2.*f);
float2 b=floor(cell*.207);
// Decorrelate neighbouring pore patches in both atlas directions.
// A single projected hash leaves diagonal repeats on the jaw and neck.
float4 a0=frac((b.x+float4(0.,1.,0.,1.))*.1031);
float4 a1=frac((b.y+float4(0.,0.,1.,1.))*.11369);
float4 a2=frac((b.x+b.y+float4(0.,1.,1.,2.))*.13787);
float4 jitter=a0*(a1+17.1)+a1*(a2+17.1)+a2*(a0+17.1);
float4 h=frac((a0+a1+2.*jitter)*(a2+jitter));
float fleck=lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y)-.5;

// Gradual coverage around the temples and sideburns replaces an opaque cap.
// Increase extinction with shaft density without turning stubble to a beard.
float2 slope=float2(Coord.x-.5,Coord.y-.37);
float2 fol=float2(abs(slope.x)*604.+56.*slope.y,slope.y*391.);
float scale=length(fwidth(fol));
float3 salt=frac(floor(fol).xyx*float3(.1031,.11369,.13787));
salt+=dot(salt,salt.yxz+19.19);
float strand=(frac((salt.x+salt.y)*salt.z)-.5)*(1.-smoothstep(1.4,4.3,scale));
float scalp=smoothstep(.011,.856,Roots+Roots*(1.-Roots)*(1.19*strand+.53*fleck));
float growth=max(Weights.y,Weights.z);
float beard=growth*(1.017+.142*smoothstep(.18,.8,growth));
float brow=.775*pow(saturate(Weights.x*1.4),1.51);
float fuzz=max(brow,beard);
float pattern=.259*noise+.47*strand+.19*fleck;
float shade=max(fuzz+pattern*sqrt(saturate(fuzz*(1.-fuzz)))*1.44,scalp);
float3 pigment=Dye.rgb*lerp(.82,.50,scalp)*(1.+.29*noise+.31*strand+.17*fleck);
float3 skin=Complexion.rgb*(1.+.058*noise+.018*fleck);

// The forehead, nose, lips and cheekbones take the strongest highlights.
// We vary microsurface roughness instead of painting highlights into albedo.
float2 uv=float2(abs(Coord.x-.5),Coord.y);
float cheek=1.-smoothstep(.38,1.2,length((uv-float2(.137,.453))*float2(9.,14.)));
float forehead=1.-smoothstep(.4,1.33,length((uv-float2(0,.272))*float2(5.43,12.)));
float nose=1.-smoothstep(.32,1.2,length((uv-float2(0.,.445))*float2(18.,12.)));
float lips=1.-smoothstep(.38,1.12,length((uv-float2(0.,.583))*float2(10.,24.)));
// The lash line and the thin strip of moisture at the lower margin
// follow the skin UVs and remain attached throughout a blink.
float eyelid=smoothstep(.085,.099,uv.x)*(1.-smoothstep(.144,.156,uv.x));
float fold=uv.x-.121;
float span=max(.00095,fwidth(uv.y)*.56);
float lidShadow=eyelid*(1.-smoothstep(.00044,.0011+span,abs(uv.y-.3725-1.94*fold*fold)));
float tear=eyelid*(1.-smoothstep(.0002,.0009+span,abs(uv.y-.3853+.86*fold*fold)));
// Visibility is measured in the fitted facial mesh at two distances.
// Separate soft self-shadow from the narrow folds around the nares,
// eyelids, tragus and lips. A little more red reaches the penumbra.
float nearAO=saturate(Visibility.r);
float shadeAO=saturate(Visibility.g);
float ambient=1.-saturate(.39*nearAO+.82*shadeAO);
float cavity=1.-smoothstep(.082,.967,ambient);
float3 transmission=lerp(float3(.072,.039,.033),float3(1.,1.,1.),ambient);
transmission.r+=.043*ambient*(1.-ambient);
float lipsWide=1.-smoothstep(.073,.118,uv.x);
float seal=lipsWide*smoothstep(.558,.58,uv.y)*(1.-smoothstep(.591,.607,uv.y));
float interior=1.-smoothstep(.019,.039,uv.y);
float occlusion=lerp(1.,.47,seal)*lerp(1.,.26,interior);
skin*=transmission*occlusion;
// Warm the working skin and shelter the floor of the fold. Its facing
// bank still catches the key light through the matching tangent normals.
skin*=1.+float3(.061,-.088,-.098)*Motion.w;
skin*=1.-float3(.74,.91,.93)*Motion.z;
skin*=1.+float3(.044,-.045,-.063)*max(cheek,.38*nose)*Effort;
skin*=1.+float3(.01,-.055,-.036)*lips;
float throat=smoothstep(.621,.75,uv.y);
skin*=1.+lerp(.059,.018,throat)*Micro.y+.041*noise;
// A fine scattering rim catches the light on the hair of the cheek
// and ear. Suppress it under the visor, in deep folds and in the beard.
float fuzzLight=saturate(Glance)*ambient*ambient*(1.-saturate(shade+lips+.79*nose));
// Keep the ear translucent. The lower jaw sees a much smaller patch
// of bright sky, especially above the collar or a raised sleeve.
float edgeLight=lerp(1.,.24,smoothstep(.434,.598,uv.y)*(1.-smoothstep(.187,.27,uv.x)));
skin+=float3(.014,.0087,.0061)*fuzzLight*edgeLight*(1.+.22*noise);
float zone=max(max(.916*cheek,forehead),nose);
float moisture=saturate(.224+Effort)*(.218+.782*zone);
// Broken specular film. The colour stays attached to the face while
// the highlights move in response to the actual lights and normal.
float bead=smoothstep(.148,.45,fleck+noise*.38)*detail*moisture;
float rough=.51-.065*zone-.124*lips-.075*moisture+.056*fleck+.046*noise-.094*bead;
rough+=.023*forehead;
rough+=.143*cavity+.066*shadeAO+.081*seal+.086*Motion.z;
skin*=1.-.354*lidShadow*saturate(.0035/span);
skin*=1.+float3(.11,-.088,-.049)*tear*saturate(.0025/span);
rough=lerp(rough,.218,tear*saturate(.0032/span));
rough=lerp(rough,.593+.045*fleck,saturate(shade));
float damp=1.-smoothstep(.048,.082,uv.x);
float moistLip=damp*smoothstep(.591,.599,uv.y)*(1.-smoothstep(.605,.615,uv.y));
rough=lerp(rough,.254+.032*fleck,.64*moistLip);
float drop=saturate(Beads.z*(1.-shade));
skin*=1.-.101*drop;
rough=lerp(rough,.145,drop);
return float4(lerp(skin,pigment*lerp(1.,ambient,.39),saturate(shade)),clamp(rough,.165,.81));
