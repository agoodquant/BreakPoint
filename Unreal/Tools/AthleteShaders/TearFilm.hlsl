// Resolve a narrow highlight on the moist dome with the scene lights.
// The lid margins stay rough. At baseline distance the dome is only
// a few pixels wide, so broaden that highlight to avoid a flashing dot.
float top=(Rim.r-.502)*3.312;
float bottom=(Rim.g-.502)*3.312;
float visible=smoothstep(.018,.152,min(top,bottom));
float dome=1.-smoothstep(.163,.314,length(EyeUV-.5));
float pixel=length(fwidth(EyeUV));
float wet=visible*dome*(1.-smoothstep(.018,.083,pixel));
return lerp(float2(.313,.175),float2(.184,.284),wet);
