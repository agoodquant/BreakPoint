#pragma once
#include "TennisRig.h"
#include "ClayBrake.h"

namespace Harbour
{
// A player has usually shed most of the approach velocity by contact.
// Keep a short memory of the run on each wing, in racket-hand coordinates.
// It affects pose only. The simulation owns speed, braking and reach.
struct FootworkState
{
    ClayBrake Brake;
    float Approach[2]{};
    float Load{},Forward{},Lean{},Spring{};
    float Tempo{},Gather{};
    float Receive{},SideBias{};
    int Surface{};
    Vec BeforeStep{};
    bool HasStep=false;
    // Previous shoe angles belong to the physics tick. A replay or camera
    // cut must not advance the forefoot pivot a second time.
    struct Turn
    {
        float Yaw{},Pitch{};
        Vec Travel{};
        float Gap=1.f;
        void Blend(Turn next,float u)
        {
            Yaw+=u*std::remainder(next.Yaw-Yaw,2*Pi);
            Pitch+=u*(next.Pitch-Pitch);
            Travel=Mix(Travel,next.Travel,u);
            Gap+=u*(next.Gap-Gap);
        }
    };
    Turn Shoe[2]{};

    void Advance(float across,float forward,int wing,bool follow,int surface,float dt)
    {
        if (surface==1 && Surface==1 && HasStep) Brake.Step(BeforeStep,{across,0,forward},dt);
        else Brake={};
        Surface=surface;
        BeforeStep={across,0,forward};
        HasStep=true;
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
        // Lean into an actual sprint before the swing.
        const float run=Ease(3.74f,6.43f,std::abs(speed));
        const float wide=Ease(1.18f,2.27f,std::abs(ball));
        const float close=1-Ease(.19f,.493f,time);
        const float goal=receiving && speed*ball>0 ? Sign(speed)*run*wide*close : 0.f;
        Lean+=std::clamp(goal-Lean,-dt*6.35f,dt*6.35f);

        // With time to set, lower the hips and bring the strings up
        // in front. The hands can shade towards the flight without a
        // backswing. No turn, step or preparation credit until input.
        const float set=receiving ? (1-Ease(.162f,.689f,time))*
            (1-Ease(1.83f,4.53f,std::abs(speed))) : 0.f;
        const float side=set*std::clamp(ball/.635f,-1.f,1.f);
        Receive+=std::clamp(set-Receive,-dt*5.4f,dt*4.6f);
        SideBias+=std::clamp(side-SideBias,-dt*5.48f,dt*5.48f);
    }

    void Blend(const FootworkState& other,float u)
    {
        Brake.Blend(other.Brake,u);
        BeforeStep=Mix(BeforeStep,other.BeforeStep,u);
        Load+=u*(other.Load-Load);
        Forward+=u*(other.Forward-Forward);
        Spring+=u*(other.Spring-Spring);
        Lean+=u*(other.Lean-Lean);
        Tempo+=u*(other.Tempo-Tempo);
        Gather+=u*(other.Gather-Gather);
        Receive+=u*(other.Receive-Receive);
        SideBias+=u*(other.SideBias-SideBias);
        for(int i:{0,1}) Shoe[i].Blend(other.Shoe[i],u);
    }
};
}
