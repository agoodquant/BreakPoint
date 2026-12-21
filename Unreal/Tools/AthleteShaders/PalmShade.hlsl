// Local surface and fitted pads are in centimetres in the same world
// axes. Neither the spinning seam nor a mirrored serve moves the shadow.
if (Held < .5) return Wool;
float3 p = World - Centre;
float3 n = p * rsqrt(max(.01, dot(p, p)));
float3 pads[12] = { Pad0, Pad1, Pad2, Pad3, Pad4, Pad5,
                    Pad6, Pad7, Pad8, Pad9, Pad10, Pad11 };
float light = 1.;
[unroll]
for (int i=0; i<12; ++i)
{
    // The two thenar and palm samples cover broader surfaces. Each
    // remaining pair follows a finger from its base to the pad.
    float radius = i<2 ? 1.49 : (i<4 ? 1.04 : .88);
    float3 v = pads[i] - p;
    float d2 = max(dot(v,v), radius*radius);
    float facing = saturate((dot(v,n)+.24*radius)*rsqrt(d2));
    float cover = facing * radius*radius / d2;
    // Fade the support as the ball springs clear of the open hand.
    float nearHand = 1.-smoothstep(5.85,8.02,length(pads[i])-radius);
    light *= 1.-.833*cover*nearHand;
}
return Wool * lerp(float3(.112,.132,.071),1.,light);
