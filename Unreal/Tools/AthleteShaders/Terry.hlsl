// Cotton pile on an 80 mm sweatband. Spoke carries the pair of
// unit-circle coordinates at the spoke of the moving forearm. Take
// derivatives on that circle, before the angle wraps. Every course
// contains an integral number of loops around the wrist.
float2 ring=Spoke;
float mm=80.*Coord.y;
float2 span=float2(41.*length(fwidth(ring)),fwidth(mm));
float fibre=max(span.x,span.y);
float circle=atan2(ring.x,ring.y+1.e-6);
float band=step(.5,dot(ring,ring));
float rough=1.-smoothstep(.62,1.54,fibre);
float rows=1.-smoothstep(1.34,3.36,fibre);
float detail=1.-smoothstep(.24,.79,fibre);

// A tucked edge, the two stitched hems and a denser row either
// side of the centre stripe. Break up the alignment along the ribs.
float course=mm+.24*sin(5.*circle+.18*mm)+.16*sin(9.*circle-.26*mm);
float tuck=min(course,80.-course);
float rim=1.-smoothstep(6.6,9.4,tuck);
float gap=min(abs(tuck-8.2),abs(abs(course-50.)-6.82));
float stitch=1.-smoothstep(.31,.72+.33*span.y,gap);
float edging=1.-smoothstep(.23,.57+.32*span.y,abs(gap-.89));
float rib=48.*circle+.26*sin(mm*.354+7.*circle)+.113*sin(mm*1.32);
float valley=pow(saturate(.5+.5*cos(rib)),4.);
float path=course*4.14+.64*sin(16.*circle);
float knot=.5+.5*cos(path+1.32*sin(rib));

// Vary loop height and direction within each rib. Fade the smaller
// structures first so a moving arm does not sparkle across a wide shot.
float loops=144.*circle+.87*sin(path)+.73*sin(13.*circle+mm);
float tuft=cos(loops)*(.61+.39*cos(path+.76*sin(67.*circle)));
float fuzz=sin(297.*circle+.917*sin(161.*circle-mm)+mm*3.18)*sin(8.67*mm+loops*(2./3.));
float relief=(-.032*valley+.018*edging-.021*stitch)*rows;
relief+=(.0086*tuft+.008*knot)*rough+.005*fuzz*detail;
float pile=1.+(.073-.225*valley-.226*stitch+.12*edging)*rows;
pile+=(.099*tuft+.136*(knot-.5))*rough+.13*fuzz*detail;
// Sweat soaks in from the turned edges. Wet loops lie flatter.
float damp=saturate(Moisture)*(.31+.46*rim+.12*sin(3.*circle+course*.087));
return float3(band*relief*(1.-.29*damp),pile*(1.-.19*damp),band);
