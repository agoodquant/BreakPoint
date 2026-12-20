// The globe carries a fixed scleral atlas and a second optical projection
// for the rotating iris beneath the view-dependent reflections.
float3 N=normalize(NormalWS);
float3 V=normalize(Observer);
float size=length(fwidth(EyeUV));
float2 p=EyeUV-.5;
float r=length(p);
float angle=atan2(p.y,p.x);
float detail=1.-smoothstep(.009,.05,size);
float streak=sin(47.*angle+2.*sin(12.*angle+45.*r));
streak+=.7*sin(114.*angle+8.*sin(13.*angle-14.*r));
streak+=.4*sin(217.*angle+17.*r);
float ring=1.-smoothstep(.173,.241,r);
float field=dot(IrisMap.rgb,float3(.45,.34,.21));
float bands=lerp(.87,.596+.711*field,detail);
float3 iris=Pigment.rgb*(.172+ring*(.648+.133*detail*streak))*bands;
// A darker limbal ring separates the iris from the sclera as
// the lid follows a downward gaze.
iris*=1.-.24*smoothstep(.163,.234,r);
float border=clamp(.418*size,.0035,.028);
float3 body=lerp(float3(.0014,.00091,.00081),iris,smoothstep(Aperture-border,Aperture+border,r));
float collarette=smoothstep(Aperture,Aperture+.017,r)*(1.-smoothstep(Aperture+.025,Aperture+.088,r));
body+=float3(.025,.011,.0037)*detail*collarette*(1.+.278*streak);
body*=.446+.554*(1.-smoothstep(.199,.247,r));
float upper=(Rim.r-.502)*3.312;
float lower=(Rim.g-.502)*3.312;
float off=abs(Rim.b-.502)*3.312;
float canthus=smoothstep(.569,1.27,off);
float3 white=lerp(float3(.331,.287,.261),float3(.231,.14,.119),canthus);
white*=lerp(float3(.442,.382,.381),float3(1.12,1.09,1.11),saturate(Sclera.rgb*1.34));
white*=.761-.259*smoothstep(.15,.456,r);
body=lerp(body,white,smoothstep(.23-border,.259+border,r));
float lash=.244+.756*smoothstep(-.031,.509,upper);
float rim=.324+.676*smoothstep(-.021,.21,lower);
float bevel=1.-.434*canthus;
body*=lash*rim*bevel;
// The stadium roof and sky form a broken highlight across the cornea.
// Keep the catchlights fixed in the world while the pupil tracks a toss.
float3 H=normalize(V+float3(.0,.0,.167));
float3 Rx=normalize(cross(H,abs(H.z)>.997?float3(0.,1.,0.):float3(0.,0.,1.)));
float3 Ry=cross(Rx,H);
float2 light=float2(dot(N,Rx),dot(N,Ry));
float coverage=1.-smoothstep(.105,.317,size);
float l=length((light+float2(.106,-.013))*float2(.671,1.08));
float b=length((light-float2(.102,.036))*float2(.752,1.));
float spark=(1.-smoothstep(.012,.059+.29*size,l))+.31*(1.-smoothstep(.005,.043+.2*size,b));
float sky=.0095*smoothstep(-.017,.13,light.y)*(1.-smoothstep(.14,.194,light.y));
float tear=.062*(1.-smoothstep(.0,.043+.23*size,abs(lower-.064)))*smoothstep(.24,.6,abs(light.x));
// A second, much dimmer reflection rides on the lower meniscus.
// It recedes at the corners, follows the real lid and survives a side gaze.
float film=(1.-smoothstep(.023,.062+.275*size,abs(lower-.069)))*bevel;
float strip=1.-smoothstep(.041,.152+size,abs(light.x-.176));
float wet=(.023*pow(1.-saturate(dot(N,V)),2.)+sky)*lash*bevel;
wet+=film*(.018+.123*strip)*smoothstep(.054,.17,upper);
float glint=smoothstep(.156,.37,off)*(1.-smoothstep(.43,.682,off));
wet+=glint*.065*(1.-smoothstep(.047,.147,abs(upper-.17)))*bevel;
spark*=smoothstep(.015,.149,upper)*smoothstep(.01,.082,lower);
return body+wet+float3(.769,.834,.904)*(tear+spark*coverage*(.60+.412*detail)*smoothstep(.68,.92,dot(N,H)));
