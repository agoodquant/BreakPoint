// The iris and pupil sit behind the cornea. Their refracted UVs move
// with the gaze. Distances from the lids and incident sky do not.
float3 N=normalize(NormalWS);
float3 V=normalize(Observer);
float2 p=EyeUV-.5;
float r=length(p);
float size=length(fwidth(EyeUV));
float border=clamp(.38*size,.003,.03);
float detail=1.-smoothstep(.012,.068,size);
float angle=atan2(p.y,p.x+1.e-7);
float pitch=size/max(.063,r);
float strand=sin(26.*angle+1.6*sin(11.*angle+37.*r));
strand+=.69*sin(71.*angle+5.*sin(13.*angle-15.*r))*(1.-smoothstep(.029,.118,pitch));
float field=dot(IrisMap.rgb,float3(.51,.31,.18));
float weave=lerp(.88,.51+1.07*field,detail);
float pupil=smoothstep(Aperture-border,Aperture+border,r);
float ring=pupil*(1.-smoothstep(Aperture+.017,Aperture+.069,r));
// Light gathers across the lower half of the recessed pigment. The
// inner ring is warmer and the outer limbus stays dark at oblique views.
float fill=smoothstep(-.147,.199,p.y-.24*p.x);
float3 iris=Pigment.rgb*weave*(.601+.702*fill+.193*detail*strand);
iris+=float3(.031,.013,.0033)*detail*ring*(1.+.39*strand);
iris*=.916-.786*smoothstep(.159,.233,r);
float3 body=lerp(float3(.00084,.00068,.00058),iris,pupil);
float upper=(Rim.r-.502)*3.312;
float lower=(Rim.g-.502)*3.312;
float side=(Rim.b-.502)*3.312;
float corner=smoothstep(.54,1.169,abs(side));
float3 white=lerp(float3(.29,.259,.246),float3(.24,.109,.085),corner);
white*=lerp(float3(.408,.352,.349),float3(1.04,1.01,1.03),saturate(Sclera.rgb*1.34));
white*=.792-.253*smoothstep(.15,.456,r);
body=lerp(body,white,smoothstep(.219-border,.251+border,r));
float lash=.182+.818*smoothstep(-.029,.51,upper);
float rim=.316+.684*smoothstep(-.023,.234,lower);
float bevel=1.-.505*corner;
body*=lash*rim*bevel;

// Two differently sized openings in the stands. Reflect their *world*
// directions in the optical normals so a turn carries them over the
// pupil. Integrate thin edges over a pixel to avoid shimmering on pans.
float3 ray=reflect(-V,N);
float2 axis=float2(.812,.584);
float azimuth=dot(ray.xy,axis);
float crossway=dot(ray.xy,float2(-axis.y,axis.x));
float soft=clamp(.41*length(fwidth(ray)),.017,.52);
float roof=ray.z-.369-.068*crossway;
float band=1.-smoothstep(.046,.109+soft,abs(roof));
float opening=1.-smoothstep(.051,.142+soft,abs(azimuth-.16*crossway));
float bay=1.-smoothstep(.028,.086+soft,abs(crossway+.344*azimuth));
float post=1.-smoothstep(.011,.04+soft,abs(azimuth-.264*crossway));
float sky=smoothstep(.066,.46,ray.z)*(1.-smoothstep(.59,.93,ray.z));
float primary=lerp(.58,1.14,smoothstep(-.27,.16,crossway))*opening;
// The daylight gaps make small moving catchlights. Keep the much
// wider reflection of the sky faint, especially in the high toss.
// Integrate the two axes of the opening as it gets smaller than a pixel.
float falloff=.181/(.181+soft);
float reflected=band*(primary+.435*bay)*(1.-post*.72)*falloff*falloff;
float canopy=sky*(.0064+.0093*saturate(.51+.66*azimuth));
float sill=1.-smoothstep(.015,.064+soft,abs(ray.z-.117-.057*azimuth));
float bounce=sill*(.005+.066*opening+.023*bay)*(.105/(.105+soft));
float coverage=1.-smoothstep(.069,.213,size);
float clear=smoothstep(.019,.119,upper)*smoothstep(.017,.129,lower);
float fresnel=pow(1.-saturate(dot(N,V)),3.);
// The server can look almost straight down at the ball. Trace the wet
// surface to the painted court in centimetres when the sky is hidden.
// Integrate the markings over the footprint of a pixel on the ground.
float2 paint=abs(Position.xy+ray.xy*(Position.z/max(.078,-ray.z)));
float2 blur=clamp(.62*fwidth(paint),1.24,81.);
float2 outer=abs(paint-float2(1184.,548.5));
float baseline=1.-smoothstep(3.,5.+blur.x,outer.x);
float service=(1.-smoothstep(1.,3.+blur.x,abs(paint.x-638.)))*(1.-smoothstep(411.,416.,paint.y));
float singles=min(outer.y,abs(paint.y-409.));
float sidelines=1.-smoothstep(1.,3.+blur.y,singles);
float deck=max(max(baseline,service)*7./(7.+blur.x)*(1.-smoothstep(548.,555.,paint.y)),
               sidelines*4./(4.+blur.y)*(1.-smoothstep(1187.,1192.,paint.x)));
float stripe=deck*smoothstep(.14,.47,-ray.z);
// Compare the reflected ray with the fitted underside of the bill,
// in head space. Filter across the rim so the glint can travel behind
// it without flickering on a subpixel eyelid. An uncovered eye uses
// height 2, outside the range of any unit ray.
float3 localRay=normalize(HeadRay);
float lateral=localRay.y*rsqrt(max(.012,dot(localRay.xy,localRay.xy)));
float limit=Visor.x+lateral*(Visor.y+lateral*Visor.z);
float altitude=localRay.z-limit;
float feather=clamp(.62*fwidth(altitude),.041,.24);
float shade=smoothstep(-feather,feather,altitude);
// Each wall has seven banks of two rows of lamps. Intersect the
// reflection with the actual end and side planes (Stadium.cpp, cm).
// A bank narrows to a few pixels across the court. Average its height
// and width separately, including its loss of brightness at long range.
float2 wallSign=sign(ray.xy);
float2 depth=(float2(2262.,1562.)-wallSign*Position.xy)/max(abs(ray.xy),.11);
float2 along=Position.yx+depth*ray.yx;
float2 up=Position.z+depth*ray.z;
float2 spacing=abs(along-490.*clamp(round(along/490.),-3.,3.));
float2 spread=clamp(.56*fwidth(along),12.,625.);
float2 footprint=clamp(.54*fwidth(up),11.,545.);
float2 row=1.-smoothstep(abs(22.-footprint),22.+footprint,abs(up-1010.));
float2 bulbs=1.-smoothstep(abs(142.-spread),142.+spread,spacing);
float2 bank=row*bulbs*min(1.,22./footprint)*min(1.,142./spread);
float lights=max(bank.x,bank.y);
// The opposite scoreboard sits below the roofline, so its small glint
// can remain visible when the visor shades the upper part of the eye.
float signX=abs(along.x*wallSign.x+812.);
float board=(1.-smoothstep(abs(72.-spread.x),72.+spread.x,signX))*min(1.,72./spread.x);
board*=(1.-smoothstep(abs(35.-footprint.x),35.+footprint.x,abs(up.x-150.)))*min(1.,35./footprint.x);
float skyLight=(.79*reflected+canopy+1.62*bounce+.84*lights+.23*board)*(1.-.957*shade);
// White paint reflects a fraction of the sky. At normal incidence
// keep its image faint, even when the entire baseline is visible.
float paintLight=(.031+.042*fresnel)*stripe;
float surface=(skyLight+paintLight+.028*fresnel)*clear;
// A little reflected clay and a warmer inner corner.
float low=smoothstep(.12,.51,-ray.z)*(1.-smoothstep(.72,1.,-ray.z));
body+=float3(.0054,.0021,.00094)*low*lash*rim*bevel;
float inner=1.-smoothstep(.069,.32,abs(side+.91));
body+=float3(.018,.0034,.0029)*inner*rim;

// The lower tear line is measured on the moving globe in centimetres.
// A wet sliver catches light at the lid instead of darkening the iris.
float dy=clamp(fwidth(lower),.022,.198);
float meniscus=1.-smoothstep(.008,.034+.48*dy,abs(lower-.044));
float sweep=1.-smoothstep(.102,.565,abs(side+.34*azimuth+.129));
float sparkle=.069+.244*sweep*(.47+.53*opening)+.099*bay;
float tear=meniscus*sparkle*(.058/(.058+dy))*smoothstep(.052,.152,upper);
tear+=inner*.033*(1.-smoothstep(.019,.089,abs(upper-.116)));
return float4(body,(surface+tear)*bevel*coverage);
