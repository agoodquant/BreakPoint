#pragma once
#include "ServePath.h"
#include "TennisRig.h"
#include "CourtMotion.h"

namespace Harbour
{
// Optional ball routine before the toss. Only the hand paths are authored.
// Between the push and the catch the ordinary court and ball solver runs.
struct ServeBounce
{
    static constexpr float Push=.15f,Catch=.65f,End=.825f;
    static constexpr float DropHeight=.916f,ReceiveHeight=.907f;
    float Clock{},Down{},Up{},Impact{};
    bool Active() const {return Down>0;}
    bool Flying() const {return Active() && Clock>=Push && Clock<Catch;}

    void Begin(float scale,int surface)
    {
        *this={};
        // Solve the downward push for the rubber, grass or clay under
        // this athlete's hand. Higher rebound requires less force.
        float lo=1.5f,hi=6.6f;
        for (int i=0;i<16;++i)
        {
            Down=.5f*(lo+hi);
            BallMotion sample{0,DropHeight*scale,0,0,-Down,0};
            float x,z;
            for (int tick=0;tick<60;++tick)
                sample.Advance((Catch-Push)/60,surface,x,z);
            if (sample.Y<ReceiveHeight*scale) lo=Down;
            else hi=Down;
            Up=sample.Vy;
        }
    }

    // Cubic segments join the physical flight at the measured velocity.
    struct Vertical {float Height,Speed;};
    Vertical Contact(float scale) const
    {
        const bool first=Clock<=Push;
        const float t=first ? Clock/Push : (Clock-Catch)/(End-Catch);
        const float duration=first ? Push : End-Catch;
        const float a=(first ? ServePath::StartHeight : ReceiveHeight)*scale;
        const float b=(first ? DropHeight : ServePath::StartHeight)*scale;
        const float u=first ? 0.f : Up,v=first ? -Down : 0.f;
        const float height=a+(b-a)*t*t*(3-2*t)+duration*t*(1-t)*((1-t)*u-t*v);
        const float speed=(b-a)*6*t*(1-t)/duration+(1-t)*(1-3*t)*u+t*(3*t-2)*v;
        return {height,speed};
    }

    void Advance(BallMotion& ball,CourtMotion& motion,float dt,float scale,int surface)
    {
        const float before=Clock;
        Clock=std::min(End,Clock+dt);
        Impact=0;
        const auto start=motion.Rotation;
        motion.Tick(ball,dt);
        if (before<Push && Clock>=Push)
        {
            ball.Y=DropHeight*scale;
            ball.Vy=-Down;
        }
        const float travel=std::min(Clock,Catch)-std::max(before,Push);
        if (travel>0)
        {
            float x,z,instant;
            BallMotion incident;
            if (ball.Advance(travel,surface,x,z,&incident,&instant))
            {
                Impact=-incident.Vy;
                motion.Rebound(incident,ball,start,instant,travel);
            }
        }
        if (!Flying())
        {
            const Vertical held=Contact(scale);
            ball.Y=held.Height;
            ball.Vy=held.Speed;
        }
        if (Clock>=End) *this={};
    }

    float Load() const {return Active() ? Ease(0,.26f,Clock)*(1-Ease(.472f,End,Clock)) : 0;}
    Vec Palm(Vec held,float scale) const
    {
        const float turn=Ease(0.f,Push,Clock)*(1-Ease(.52f,Catch,Clock));
        // The fingers turn over to push the ball. The hand stays above
        // the rebound, opening again beside the ascending ball.
        float y;
        if (Flying())
        {
            const float below=Ease(Push,Push+.126f,Clock)*(1-Ease(.503f,Catch,Clock));
            y=DropHeight+(ReceiveHeight-DropHeight)*(Clock-Push)/(Catch-Push)-.069f*below;
        }
        else y=Contact(scale).Height/scale;
        return {held.x-.066f*turn,y-.049f+.076f*turn,held.z-.036f*turn};
    }
};
}
