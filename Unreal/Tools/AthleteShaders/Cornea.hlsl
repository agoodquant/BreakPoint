// EyeUV is the refracted point on the rotating iris. The lid margins
// and reflected roof belong to the outer cornea, never to the pigment.
float3 N=normalize(NormalWS);
float3 V=normalize(Observer);
float2 p=EyeUV-.5;
float r=length(p);
float size=length(fwidth(EyeUV));
float angle=atan2(p.y,p.x);
float detail=1.-smoothstep(.009,.049,size);
float pitch=size/max(.06,r);
float grain=sin(33.*angle+1.78*sin(12.*angle+45.*r));
grain+=.7*sin(78.*angle+6.*sin(13.*angle-14.*r))*(1.-smoothstep(.02,.091,pitch));
float ring=1.-smoothstep(.164,.243,r);
float field=dot(IrisMap.rgb,float3(.45,.34,.21));
float bands=lerp(.82,.54+.862*field,detail);
float3 iris=Pigment.rgb*(.169+ring*(.795+.155*detail*grain))*bands;
float border=clamp(.332*size,.003,.027);
float pupil=smoothstep(Aperture-border,Aperture+border,r);
float collarette=pupil*(1.-smoothstep(Aperture+.024,Aperture+.082,r));
iris+=float3(.024,.01,.0031)*detail*collarette*(1.+.264*grain);
iris*=1.-.53*smoothstep(.18,.234,r);
float3 body=lerp(float3(.0012,.00084,.00078),iris,pupil);
float upper=(Rim.r-.502)*3.312;
float lower=(Rim.g-.502)*3.312;
float off=abs(Rim.b-.502)*3.312;
float corner=smoothstep(.52,1.19,off);
float3 white=lerp(float3(.29,.26,.243),float3(.217,.109,.085),corner);
white*=lerp(float3(.408,.352,.349),float3(1.04,1.01,1.03),saturate(Sclera.rgb*1.34));
white*=.749-.234*smoothstep(.15,.456,r);
body=lerp(body,white,smoothstep(.221-border,.251+border,r));
float lash=.221+.779*smoothstep(-.021,.516,upper);
float rim=.266+.734*smoothstep(-.022,.234,lower);
float bevel=1.-.505*corner;
body*=lash*rim*bevel;

// Sky openings and roof supports in world space. Pixel coverage keeps
// their reflections from popping on and off as the lids narrow.
float3 ray=reflect(-V,N);
float arc=atan2(ray.y,ray.x)*1.909859;
float bay=abs(frac(arc+.18)-.5);
float soft=clamp(.43*length(fwidth(ray)),.016,.48);
float aperture=1.-smoothstep(.092,.223+soft,bay);
float frame=1.-smoothstep(.024,.093+soft,abs(ray.z-.41));
float daylight=.685+.315*cos(arc*.523599+1.16);
float gleam=daylight*frame*(.032+.906*aperture)*(.129/(.129+soft));
float canopy=.026*smoothstep(.221,.476,ray.z)*(1.-smoothstep(.65,.942,ray.z));
// The light stands and the open courtside run lower than the roof.
// Their narrower reflection is visible even in a slight squint.
float sill=1.-smoothstep(.01,.041+soft,abs(ray.z-.147-.047*ray.y));
float low=sill*(.003+.051*aperture*aperture)*(.068/(.068+soft));
float coverage=1.-smoothstep(.069,.213,size);
float clear=smoothstep(.01,.1,upper)*smoothstep(.01,.123,lower);
float wet=clear*coverage*bevel;
float fresnel=pow(1.-saturate(dot(N,V)),3.);
// Keep reflected radiance independent of the key on the iris. The
// occlusion at the lid still cuts off reflections as the eye closes.
float reflection=(gleam+canopy+low+.023*fresnel)*wet;

// The shallow meniscus hugs the lower lid. Only a short section
// reflects an opening at a given view angle.
float margin=abs(lower-.042);
float film=(1.-smoothstep(.006,.03+min(.024,.29*size),margin));
float glint=smoothstep(.127,.39,off)*(1.-smoothstep(.5,.719,off));
float tear=film*(.016+.086*aperture)*smoothstep(.054,.17,upper);
tear+=glint*.024*(1.-smoothstep(.047,.131,abs(upper-.14)));
return float4(body,reflection+tear*bevel*coverage);
