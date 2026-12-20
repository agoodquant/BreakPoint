// UV3 travels with the fitted upper arm and forearm. Front blends the
// two sides of the elbow without a seam. Distances to the real cuffs
// are signed and reach this stage before their shadow is filtered.
float u=Anatomy.x;
float x=Anatomy.y;
float z=State.r*2.-1.;
float load=saturate(State.b);
float width=max(fwidth(u),.00015);
float lateral=max(fwidth(x),.0001);
float broad=smoothstep(.33,.446,u)*(1.-smoothstep(1.63,1.79,u));
float detail=broad*(1.-smoothstep(.009,.037,width));
float inside=smoothstep(-.36,.43,z);
float outside=1.-inside;
float clearance=(Edge-.4)*100.;
float softness=clamp(.58*fwidth(clearance),.37,3.2);
float binding=1.-smoothstep(-2.96-softness,3.18+softness,clearance);
float ease=1.-smoothstep(-4.-softness,14.+softness,clearance);
float shade=saturate(.767*State.g);
shade+=(1.-shade)*(.365*binding+.245*ease);

// The flexor mass gathers towards the shoulder. The other bank of
// each groove catches the light under extension. Height in cm.
float upper=smoothstep(.423,.562,u)*(1.-smoothstep(.811,.985,u));
float fold=x-.524+.29*(u-.67)-.09*load;
float split=exp(-fold*fold*44.)*(.37+.63*inside);
float ridge=x+.553-.266*(u-.597);
split+=.85*exp(-ridge*ridge*58.)*(.66+.34*outside);
float slope=upper*split;
float fore=smoothstep(.965,1.18,u)*(1.-smoothstep(1.47,1.784,u));
float across=x-.33+.951*(u-1.24);
float tendons=exp(-across*across*26.)*inside;
float ext=x+.42-.674*(u-1.19);
tendons+=exp(-ext*ext*47.)*outside;
float groove=(.28+.72*load)*(slope+fore*tendons);
float height=-.094*groove;

// Concave crease on the inside of a flexed elbow. The short second
// line loses definition first as the arm straightens on the serve.
float bend=u-.996+.023*x+.014*x*x+.004*load;
float flex=inside*(1.-smoothstep(.317,.975,abs(x)));
float joint=exp(-bend*bend*2907.)+.41*exp(-4351.*(bend-.032)*(bend-.032));
float crease=flex*joint*(.29+.71*load);
height-=.084*crease;
shade+=(1.-shade)*(.13*groove+.28*crease)*detail;

// A small branching vessel crosses the elbow and follows the ridge
// toward the wrist. The skin moves with it. Keep its hue low and
// integrate narrow features when a replay cuts to the wide camera.
float ridges=1.-smoothstep(.043,.179,lateral);
float t=u-1.145;
float vein=x+.163-.334*t+.154*sin(6.3*t+.09)+.033*sin(31.*u)+.017*sin(61.*u);
float fork=vein-(u-1.183)*1.071+.042*sin(u*23.);
float start=smoothstep(.584,.787,u)*(1.-smoothstep(1.39,1.659,u));
float branch=smoothstep(1.14,1.202,u)*(1.-smoothstep(1.36,1.55,u));
float inner=max(exp(-323.*vein*vein)*start,exp(-458.*fork*fork)*branch);
float back=x-.08-.69*t+.098*sin(10.*u)+.027*sin(29.*u);
float vessel=inside*inner+outside*fore*exp(-356.*back*back);
float blood=vessel*ridges*(.276+.724*load);
height+=.041*blood;
return float3(height*detail,shade,blood*detail);
