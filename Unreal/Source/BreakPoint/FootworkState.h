#pragma once
#include "TennisRig.h"

namespace Harbour
{
// A player has usually shed most of the approach velocity by contact.
// Keep a short memory of the run on each wing, in racket-hand coordinates.
// It affects pose only. The simulation owns speed, braking and reach.
struct FootworkState
{
    float Approach[2]{};
    float Load{},Forward{},Lean{};
    int Surface{};

    void Advance(float across,float forward,int wing,bool follow,int surface,float dt)
    {
        Surface=surface;
        for (int i:{0,1})
        {
            const float speed=i ? across : -across;
            Approach[i]=std::max({0.f,speed,Approach[i]-dt*6.45f});
        }
        if (follow) return;
        const float entering=wing ? Ease(1.87f,4.57f,Approach[wing>0]) : 0.f;
        Load+=std::clamp(entering-Load,-5.8f*dt,12.f*dt);
        Forward=std::max(Ease(.6f,4.6f,forward),Forward-dt*2.5f);
    }

    void Chase(float speed,float ball,float time,bool receiving,float dt)
    {
        // Lean into an actual sprint before the swing. Keep the racket
        // neutral until the player chooses a side. No steering is added.
        const float run=Ease(3.74f,6.43f,std::abs(speed));
        const float wide=Ease(1.18f,2.27f,std::abs(ball));
        const float close=1-Ease(.19f,.493f,time);
        const float goal=receiving && speed*ball>0 ? Sign(speed)*run*wide*close : 0.f;
        Lean+=std::clamp(goal-Lean,-dt*6.35f,dt*6.35f);
    }

    void Blend(const FootworkState& other,float u)
    {
        Load+=u*(other.Load-Load);
        Forward+=u*(other.Forward-Forward);
        Lean+=u*(other.Lean-Lean);
    }
};
}
