#pragma once
#include "TennisRig.h"
#include <array>

namespace Harbour
{
// Secondary motion is sampled once per 120 Hz match tick. A handful of
// mass points carry inertia through the swing, including the motion of the
// root in court space. Rendering only reads the resulting displacements.
struct ClothMotion
{
    struct Spring
    {
        Vec Anchor{},Offset{},Velocity{};

        // Implicit Euler for a mass attached to a moving support. The
        // damper follows the support, air resistance acts in world space.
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
            // The seam checks the last few millimetres of stretch. Remove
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
    };
    enum Panel { LeftHem,RightHem,LeftSleeve,RightSleeve,LeftShort,RightShort,Back,Count };
    std::array<Spring,Count> Bands{};
    float Clock{};
    bool Warm=false;

    Vec Offset(int band) const {return Bands[band].Offset;}

    void Advance(const Vec (&j)[18],const Frame (&bone)[17],Vec stride,float effort)
    {
        for (int i:{0,1})
        {
            const int arm=i?13:10,leg=i?7:4;
            const auto belt=j[0]+bone[0].Apply({i?.166f:-.166f,.036f,-.034f});
            Bands[LeftHem+i].Step(belt,stride,31.f,1.48f,.029f,!Warm);
            Bands[LeftSleeve+i].Step(Mix(j[arm],j[arm+1],.43f),stride,56.f,.63f,.012f,!Warm);
            Bands[LeftShort+i].Step(Mix(j[leg],j[leg+1],.58f),stride,42.f,1.08f,.015f,!Warm);
        }
        const Vec yoke=j[1]+bone[1].Apply({0,.082f,-.131f});
        Bands[Back].Step(yoke,stride,37.f,1.22f,.021f,!Warm);
        Clock+=(1.f+.38f*effort)/120.f;
        Warm=true;
    }

    static ClothMotion Blend(const ClothMotion& a,const ClothMotion& b,float u)
    {
        if (!a.Warm || !b.Warm) return a;
        ClothMotion m=a;
        m.Clock+=u*(b.Clock-a.Clock);
        for (int i=0;i<Count;++i)
        {
            const auto& next=b.Bands[i];
            auto& v=m.Bands[i];
            v.Offset=Mix(v.Offset,next.Offset,u);
            v.Velocity=Mix(v.Velocity,next.Velocity,u);
            v.Anchor=Mix(v.Anchor,next.Anchor,u);
        }
        return m;
    }
};
}
