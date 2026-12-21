#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Hand coordinates run out along the fingers (+x), towards the thumb
// (+y) and into the grasp (+z). The authored poses are the two ends of
// a curl. Travelling along the chord between them shortens the fingers.
struct FingerArc
{
    float Amount{},Arch{},Skew{};

    explicit FingerArc(float amount=0.f)
    {
        Amount=std::clamp(amount,0.f,1.f);
        Arch=4*Amount*(1-Amount);
        Skew=.21f+.09f*(2*Amount-1);
    }

    Vec Point(Vec open,Vec delta,float reach) const
    {
        // The fingertips sweep a wider radius than the heel. Start
        // with flexion, then fold back towards the palm at the end.
        const float lift=Arch*(.10f+.15f*reach);
        return open+delta*Amount+Vec{lift*(delta.z+Skew*delta.x),
            -.14f*Arch*reach*delta.y,lift*(-delta.x+.125f*delta.z)};
    }

    Vec Point(Vec open,Vec fist) const
    {
        const Vec delta=fist-open;
        return Point(open,delta,Ease(.010f,.094f,-delta.x));
    }

    void Sample(Vec open,Vec fist,Vec outward,Vec inward,Vec& position,Vec& normal) const
    {
        if (Amount==1.f) { position=fist; normal=inward; return; }
        if (Amount==0.f) { position=open; normal=outward; return; }
        const Vec delta=fist-open;
        const float reach=Ease(.010f,.094f,-delta.x);
        position=Point(open,delta,reach);
        // Turn the pads through the same plane. A straight blend
        // between opposite normals loses the highlight at mid-curl.
        const Vec turn=inward-outward;
        const float angle=Arch*(.17f+.27f*reach);
        normal=(outward+turn*Amount+Vec{angle*turn.z,0,-angle*turn.x}).Unit();
    }
};
}
