#pragma once
#include "TennisRig.h"

namespace Harbour
{
// The change in the ball's velocity gives the opposite impulse on
// the strings. Express that direction in the hitter's local space so a
// mirrored player or a change of ends absorbs the same load. The point
// simulation never reads this value.
struct ContactLoad
{
    Vec Push{};
    // Store the launch once, before flight and drag. Both speeds are
    // metres per second. Surface speed measures the ball turning about its
    // centre so a heavily brushed shot can carry a slower forward pace.
    float Speed{},SurfaceSpeed{};

    static ContactLoad From(const BallMotion& before,const BallMotion& after,int player,int hand)
    {
        const float side=player ? -1.f : 1.f;
        const Vec delta{(before.Vx-after.Vx)*side*hand,before.Vy-after.Vy,(before.Vz-after.Vz)*side};
        return {delta*(1.f/std::max(53.f,delta.Length())),
                BallMotion::Length(after.Vx,after.Vy,after.Vz),
                BallMotion::Radius*BallMotion::Length(after.Wx,after.Wy,after.Wz)};
    }

    // The string pocket lasts only a few milliseconds. The head gives
    // next, then the hand. Smoothly return the lost distance to the
    // swing, keeping the exact contact point and the long follow-through.
    static float Give(float seconds,float peak)
    {
        const float u=seconds/peak;
        if (u<=0.f || u>=6.f) return 0;
        const float v=u*std::exp(1.f-u);
        return v*v*(1-Ease(4.f,6.f,u));
    }

    void Deflect(float seconds,bool twoHands,Vec& grip,Vec& shaft) const
    {
        if (seconds<=0 || seconds>=.18f || Push.Dot(Push)==0) return;
        const float firm=twoHands ? .66f : 1.f;
        const float head=.029f*firm*Give(seconds,.018f);
        const float wrist=.0059f*firm*Give(seconds-.003f,.026f);
        shaft=(shaft+Push*(head/RacketGeometry::Centre)).Unit();
        grip=grip+Push*wrist;
    }

    // A short, damped transverse wave arrives at the forearm first.
    // Resolve across the limb to keep the anchored tendons still.
    Vec Ripple(float seconds,Vec axis,bool upper,float share) const
    {
        const float age=seconds-(upper?.019f:.005f);
        if (age<=0 || age>=.15f || share<=0) return {};
        const float wave=std::sin(age*(upper?84.f:124.f))*std::exp(-age*(upper?27.f:36.f));
        const float amplitude=(upper?.0023f:.0031f)*wave*(1-Ease(.093f,.15f,age));
        return (Push-axis*axis.Dot(Push))*(share*amplitude);
    }
};
}
