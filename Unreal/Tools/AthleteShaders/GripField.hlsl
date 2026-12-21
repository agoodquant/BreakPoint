// Overgrip on a 34 mm handle. Find distance along and across the wrap
// from the cylinder. Derive the pixel footprint before atan2 wraps, and
// keep every angular frequency periodic over one revolution.
float2 spoke=Spoke;
float mm=185.*Coord.y;
float across=length(fwidth(spoke))*17.;
float pixel=max(across,fwidth(mm));
// Leave the original frame paint and end badge alone.
[branch] if (Coord.x<.5) return float3(0.,1.,0.);
float angle=atan2(spoke.y,spoke.x+1.e-7);
float shape=1.-smoothstep(2.6,6.4,pixel);
float edge=1.-smoothstep(.76,2.85,pixel);
float speck=1.-smoothstep(.31,.98,pixel);
float fine=1.-smoothstep(.125,.49,pixel);

// The lap is bevelled on one side and rolled on the other. Start it
// above the flared heel. A little variation in tension breaks the spiral.
float wave=.24*sin(3.*angle+.052*mm)+.13*sin(5.*angle-.107*mm);
float turn=(mm+wave-6.4)/18.5-angle*.159154943;
float y=18.5*(frac(turn+.5)-.5);
float h=abs(y);
float lap=smoothstep(2.,8.5,mm)*edge;
float hollow=1.-smoothstep(.122,.527+.43*pixel,h);
float raised=smoothstep(.06,.71+.18*pixel,y)*(1.-smoothstep(1.,3.48,y));
float recess=smoothstep(.05,1.04,-y)*(1.-smoothstep(1.17,4.7,-y));
float planes=cos(8.*angle);
float bevel=(planes-.21*cos(16.*angle))*smoothstep(3.4,17.4,mm)*shape;

// Three staggered rows punched through the surface layer. Preserve the
// rim around each dimple and let the holes disappear before they alias.
float strip=3.*frac(turn);
float row=floor(strip)-1.;
float x=angle*(23.*.159154943)+.5*abs(row)+.23*sin(2.*angle+.035*mm);
float2 hole=float2(4.64*(frac(x+.5)-.5),(18.5/3.)*(frac(strip)-.5));
float radius=length(hole);
float pit=(1.-smoothstep(.24,.56+.25*pixel,radius))*speck;
float ring=(1.-smoothstep(.08,.246+.14*pixel,abs(radius-.576)))*speck;
float tooth=sin(mm*7.51+16.*angle+sin(55.*angle-.14*mm))*cos(143.*angle+mm*4.72);

// The palm dulls the white tape and polishes the high spots. The
// moving contact mask is sampled in the same frame as the finger pads.
float cover=saturate((1.-Pigment.r)*1.63);
float pressure=1.-.46*cover;
float scuff=.48+.235*sin(4.*angle+.115*mm)+.154*cos(11.*angle-.175*mm+wave);
scuff+=.061*sin(57.*angle-.83*mm)*edge+.12*tooth*fine;
float wear=saturate((.38+.43*Moisture)*scuff+.36*cover+.13*Moisture);
float relief=.0195*bevel+lap*(.031*raised-.017*recess-.027*hollow);
relief+=.004*tooth*fine-.0167*pit+.0053*ring;
float light=.827+lap*(.09*raised-.114*recess-.42*hollow);
light+=.027*bevel-.457*pit+.094*ring+.058*tooth*fine;
light-=.098*wear+.15*cover;
return float3(relief*pressure,light,wear);
