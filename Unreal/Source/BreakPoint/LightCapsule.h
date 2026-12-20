#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Approximate the projected solid angle of a nearby limb over the
// receiving surface. The edge of the disc still covers part of the
// hemisphere as its centre crosses the horizon.
struct LightCapsule
{
    Vec Start,Axis,Projection;
    float Radius,Radius2,Limit2;

    LightCapsule(Vec a,Vec b,float r)
      : Start(a),Axis(b-a),Projection(Axis*(1.f/std::max(1.e-7f,Axis.Dot(Axis)))),
        Radius(r),Radius2(r*r),Limit2(19.f*Radius2) {}

    float Cover(Vec point,Vec normal) const
    {
        const Vec offset=Start-point;
        const Vec gap=offset+Axis*std::clamp(-Projection.Dot(offset),0.f,1.f);
        const float d2=gap.Dot(gap);
        if (d2>=Limit2) return 0;
        const float facing=gap.Dot(normal)+.29f*Radius;
        if (facing<=0) return 0;
        const float distance2=std::max(d2,Radius2);
        const float cosine=std::min(1.f,facing/std::sqrt(distance2));
        return (1-d2/Limit2)*cosine*Radius2/distance2;
    }
};
}
