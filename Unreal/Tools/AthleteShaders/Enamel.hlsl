// The second dental atlas separates the deep recesses, translucent
// cutting edges and gingival margin. Exposure comes from the moving lips.
float through=saturate(Exposure.x);
float open=saturate(Gap);
float recess=saturate(AnatomyMask.r*1.08);
float edge=saturate(AnatomyMask.g);
float gum=saturate(AnatomyMask.b);
float tooth=smoothstep(.065,.318,Pigment.b-.12*Pigment.r)*(1.-.63*gum);
float direct=through*(.198+.207*open);
float bounce=.006+.026*open;
float visibility=(bounce+direct)*recess*(.54+.46*recess);
// Allow some of the warm diffuse light from the inside of the mouth
// through the gum line, and cool the thin, translucent incisal edges.
float3 dye=lerp(float3(1.03,.89,.88),float3(.935,1.026,1.234),tooth);
dye*=1.+edge*float3(-.153,-.09,-.006)+gum*float3(.018,-.07,-.049);
float wet=saturate((.12+through*1.27)*recess*(1.-.27*tooth+.14*edge));
return float4(Pigment.rgb*dye*visibility,wet);
