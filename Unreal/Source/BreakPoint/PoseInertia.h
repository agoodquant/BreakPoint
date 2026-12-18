#pragma once
#include "TennisRig.h"

namespace Harbour
{
// State belongs to the 120 Hz pose solve. The repeated real pole produces
// a critically damped response. A value of zero evaluates the authored
// target exactly, including the string centre through impact. No controller,
// contact, foot-plant or ball position passes through this filter.
struct PoseInertia
{
    float Pole{};
    PoseInertia(bool free,bool serving,bool feeding,float time)
    {
        if (feeding) return;
        if (free) Pole=.63f;
        else if (serving) Pole=.57f*Ease(.221f,.453f,time);
        else if (time<0) Pole=.585f*Ease(-.086f,-.26f,time);
        else Pole=.615f*Ease(.108f,.305f,time);
    }

    Vec Follow(Vec from,Vec travel,Vec target,float maximum,float rate=1.f) const
    {
        const float r=Pole*rate;
        if (r<=0) return target;
        const Vec step=travel*(r*r)+(target-from)*((1-r)*(1-r));
        const Vec lag=from+step-target;
        // Taper the maximum travel debt on a rushed change of wing.
        // Never drag a hand through the chest to catch a missed frame.
        const float length=lag.Length();
        const float range=maximum*.28f;
        if (length<=maximum-range) return target+lag;
        const float amount=maximum-range+range*std::tanh((length-maximum+range)/range);
        return target+lag*(amount/length);
    }

    // Work in the tangent plane at the previous shaft direction. Clipping
    // the target *before* damping can strand the head behind the athlete
    // until the motion changes, when the entire delay unwinds at once.
    Vec Turn(Vec from,Vec travel,Vec target) const
    {
        const Vec speed=travel-from*from.Dot(travel);
        Vec tangent=target-from*from.Dot(target);
        const float distance=tangent.Length();
        if (distance<.0001f && from.Dot(target)<0)
            tangent=speed.Dot(speed)>.000001f ? speed : Frame::Along(from).front;
        const Vec delta=tangent.Unit()*std::atan2(distance,from.Dot(target));
        const Vec step=speed*(Pole*Pole)+delta*((1-Pole)*(1-Pole));
        const float arc=step.Length();
        if (arc<.00001f) return (from+step).Unit();
        return (from*std::cos(arc)+step*(std::sin(arc)/arc)).Unit();
    }
};
}
