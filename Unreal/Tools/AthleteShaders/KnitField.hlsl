// Coord addresses a pattern piece. Strain holds the current amount
// of gathered cloth and the centre of its principal fold, in that cut.
// Height is in centimetres. Filter both height and colour at distance.
float2 px=fwidth(Coord);
float span=max(px.x,px.y);
float fine=1.-smoothstep(.0049,.027,span);
float nearView=1.-smoothstep(.025,.079,span);
float u=Coord.x,v=Coord.y;
float crest=0.,trough=0.,binding=0.,wall=0.,seam=0.;
float wet=0.;
float load=saturate(Strain.x);
float jitter=cos(52.3*u+13.6*v)*sin(35.1*v-6.81*u);
if (u<6.01)
{
    float dist=abs(frac(u/3.)*3.-1.5);
    float outboard=smoothstep(.047,1.22,dist);
    float y=v-Strain.y;
    float seat=1.-smoothstep(2.87,3.16,v);
    float side=outboard*seat;
    float hinge=.173*sin(1.72*dist+1.9*Strain.y);
    float front=1.-step(3.,u);
    // Fan the shorter folds out under the armpit. The far end at
    // the lower ribs travels as the chest pulls across the shoulder.
    float a=y-1.44-.342*dist-hinge-.19*front;
    float b=y-1.039-.307*dist-.079*cos(3.92*u+.8*v)-.37*Strain.y;
    float c=y-.687+.236*dist-.112*cos(2.58*u)-.056*sin(1.53*v+3.14*u);
    float3 lines=float3(a,b,c)*float3(12.7,15.9,10.6);
    float3 weight=float3(.61+.38*side,.66,.74)*load*side;
    crest+=dot(weight,exp2(-lines*lines));
    float3 roll=lines+float3(1.22,1.38,1.45);
    trough+=dot(weight,exp2(-roll*roll*.81));
    // A small radial pleat below the clavicle and the folded lip
    // of the neck tape. Fade near the UV boundary under the arm.
    float neck=smoothstep(2.48,3.08,v)*(1.-smoothstep(3.28,3.43,v));
    float drift=dist-.70-.243*(3.28-v)-.36*Strain.y;
    float pleat=drift*17.;
    crest+=neck*(.21+.39*load)*exp2(-pleat*pleat);
    trough+=neck*(.25+.57*load)*exp2(-(pleat+1.36)*(pleat+1.36));
    float edge=abs(v-3.533);
    binding=smoothstep(3.386,3.432,v);
    wall=abs(edge-.088);
    seam=abs(dist-(.65+.085*cos(3.35*(v-1.7))-.163*smoothstep(1.84,2.77,v)));
    seam=min(seam,abs(v-3.385));
    float neckDark=1.-smoothstep(.102,.59,abs(v-3.175)+.16*dist+.037*jitter);
    float pit=smoothstep(.79,1.34,dist+.039*jitter)*(1.-smoothstep(.22,.779,abs(v-1.794)));
    float back=(1.-front)*(1.-smoothstep(.19,.98,dist+.086*jitter))*smoothstep(.37,2.17,v);
    wet=max(pit,max(.82*back,.74*neckDark));
}
else if (u>=12. && u<14.1)
{
    float around=(u-12.)*3.14159;
    float t=v/1.4;
    float fade=smoothstep(.034,.156,t)*(1.-smoothstep(.808,.936,t));
    float ridge=t-Strain.y;
    float2 crease=float2(ridge+.068+.035*sin(around*2.+1.38*t),
                         ridge+.239+.133*sin(around)+.029*cos(4.1*around-1.64*t));
    float2 lines=crease*float2(28.,22.);
    float2 weight=float2(1.,.74)*load*fade;
    crest+=dot(weight,exp2(-lines*lines));
    float2 roll=lines+float2(1.43,1.67);
    trough+=dot(weight,exp2(-roll*roll*.85));
    binding=smoothstep(1.212,1.292,v);
    wall=abs(abs(v-1.301)-.033);
    seam=min(abs(abs(u-13.)-.5),abs(v-1.249));
    wet=smoothstep(.4,.94,-cos(around))*(1.-smoothstep(.04,.52,t+.018*jitter));
}
else
{
    wall=abs(u-8.758);
    seam=abs(u-8.80-.18*smoothstep(.11,.63,v))+.79*smoothstep(.51,.64,v);
}
float notch=1.-smoothstep(.005,.018+span,seam);
float edgeRail=1.-smoothstep(.002,.013+span,min(abs(seam-.018),wall));
float thread=(.49+.51*cos(220.1*u))*(.5+.5*sin(298.*v+sin(221.*u)));
float rib=(.5+.5*sin(328.*u+2.41*v))*binding;
float profile=(.108*crest-.058*trough)+.019*edgeRail-.012*notch;
float stitch=.0043*thread+.0068*rib;
float damp=saturate(wet*Moisture);
float shade=1.+nearView*(.089*crest-.279*trough-.107*notch+.068*edgeRail)
             +fine*(.096*rib-.061*thread)-.297*damp;
return float3(profile*nearView+stitch*fine,shade,damp);
