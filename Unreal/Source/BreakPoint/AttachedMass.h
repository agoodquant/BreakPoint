#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Damped mass in the athlete's local frame with a moving anchor.
// Stride is root displacement over one 120 Hz tick.
struct AttachedMass
{
    Vec Anchor{},Offset{},Velocity{};

    // Implicit Euler for a mass attached to a moving support. The
    // damper follows the support, drag acts in world space.
    void Step(Vec next,Vec stride,float omega,float drag,float limit,bool cold)
    {
        constexpr float dt=1.f/120;
        const Vec move=next-Anchor+stride;
        Anchor=next;
        if (cold || move.Dot(move)>.16f)
        {
            Offset={};
            Velocity=stride*(1.f/dt);
            return;
        }
        const float c=1.05f*omega;
        const float k=omega*omega;
        const Vec start=Offset-move;
        Velocity=(Velocity+move*c-start*(dt*k))*(1.f/(1+dt*(c+drag+dt*k)));
        Offset=start+Velocity*dt;
        // Tension limits the last few millimetres of stretch. Remove
        // only the outward component at the stop to retain the swing.
        const float d=Offset.Length();
        const float room=limit*.29f;
        if (d<limit-room) return;
        const float force=std::tanh((d-limit+room)/room);
        const Vec dir=Offset*(1.f/d);
        Offset=dir*(limit-room+room*force);
        const float out=std::max(0.f,dir.Dot(Velocity-move*(1.f/dt)));
        Velocity=Velocity-dir*(out*force*force);
    }

    static AttachedMass Blend(const AttachedMass& a,const AttachedMass& b,float u)
    {
        return {Mix(a.Anchor,b.Anchor,u),Mix(a.Offset,b.Offset,u),Mix(a.Velocity,b.Velocity,u)};
    }
};
}
