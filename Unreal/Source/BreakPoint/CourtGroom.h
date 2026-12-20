#pragma once
#include <algorithm>

namespace Harbour
{
// Guide coordinates are local to the head and in centimetres. Sample
// the same falloff on roots and fibres, including the low-detail layer.
struct CourtGroom
{
    static float Ramp(float value,float a,float b)
    {
        const float t=std::clamp((value-a)/(b-a),0.f,1.f);
        return t*t*(3.f-2.f*t);
    }

    static float Taper(float forward,float side,float up,bool curl)
    {
        const float lateral=Ramp(side,4.36f,6.88f);
        const float crest=Ramp(up-.12f*forward,-.34f,curl ? 5.52f : 4.21f);
        const float temple=Ramp(forward,-3.1f,2.6f);
        return (1.f-crest)*(.19f+.81f*lateral)*(.56f+.44f*temple);
    }

    static float Density(float coverage,float fade)
    {
        return coverage*(1.f-.51f*fade)*(.74f+.26f*Ramp(coverage,.29f,.91f));
    }

    static float Radius(float fade,bool curl,bool far)
    {
        const float full=far ? .138f : curl ? .056f : .045f;
        return full*(1.f-(far ? .43f : .68f)*fade);
    }

    // Keep extra samples for a tight curl even if the tip doubles back
    // near the root. Straight, clipped guides seldom need more than two.
    static int Steps(float length,float span,bool far)
    {
        const float bend=std::max(0.f,length-span);
        const float detail=length+2.15f*bend;
        if (far) return detail<1.22f ? 2 : 3;
        return detail<.74f ? 2 : detail<1.19f ? 3 : detail<1.74f ? 4 :
               detail<2.38f ? 5 : detail<3.27f ? 6 : 7;
    }
};
}
