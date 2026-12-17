#pragma once
#include "PlayingStyle.h"
#include "Roster.h"

namespace Harbour
{
// A volley redirects pace already on the racket, especially when a
// passing shot arrives low. Taking it higher buys a steeper angle and
// more room to accelerate. All distances and velocities are SI units.
struct NetGame
{
    static float Punch(const Player& p)
    {
        const float high=std::clamp((p.HitHeight-.68f)/.84f,0.f,1.f);
        const float balance=std::clamp(.8f+p.HitDepth,0.f,1.f);
        return high*balance;
    }

    static ShotPhysics Shape(const Player& p,Stroke shot)
    {
        const float high=Punch(p);
        if (p.Overhead)
        {
            if (shot==Stroke::Drop) return {.74f,-1620,180,1.19f};
            if (shot==Stroke::Lob) return ShotPhysics::Select(shot,false);
            if (shot==Stroke::Slice) return {1.06f,320,2240,1.16f};
            return shot==Stroke::Topspin ? ShotPhysics(1.1f,2050,265,1.28f) :
                                           ShotPhysics(1.18f,480,150,1.12f);
        }
        switch (shot)
        {
            case Stroke::Lob: return {.56f,420,0,4.1f};
            case Stroke::Drop: return {.50f,-1980,250,1.15f};
            case Stroke::Slice: return {.73f+.081f*high,-1900,460,1.21f};
            case Stroke::Topspin: return {.79f+.19f*high,1250+960*high,45,1.38f};
            default: return {.81f+.24f*high,-940+605*high,75,1.16f};
        }
    }

    static float Depth(const Player& p,Stroke shot,float target)
    {
        if (shot==Stroke::Lob) return 10.41f;
        if (shot==Stroke::Drop) return 2.16f+std::min(.63f,std::abs(p.Z)*.08f);
        const float angle=std::clamp((std::abs(target-p.X)-1.5f)/3.3f,0.f,1.f);
        if (p.Overhead) return 7.97f-2.2f*angle;
        float spot=shot==Stroke::Slice ? 7.60f : 9.16f;
        return spot-angle*(1.03f+1.82f*Punch(p))+.37f*(p.Net-94)*.11f;
    }

    static float Speed(const Player& p,Stroke shot,float incoming)
    {
        // Absorb a fast incoming ball on a touch volley. Normal volleys
        // use the net rating. A swinging finish gets some groundstroke power.
        const float rebound=std::clamp(incoming-15.f,-6.f,17.f);
        const float force=.17f*(p.Net-91)+.055f*(p.Power-94);
        if (p.Overhead) return 20.7f+.24f*(p.Power-91)+.18f*(p.Serve-90);
        if (shot==Stroke::Drop) return 15.4f+.049f*rebound;
        return 16.38f+force+3.42f*Punch(p)+rebound*.155f;
    }

    static float TakeTime(const Player& p)
    {
        return p.Volley ? .21f-.0021f*(p.Net-93) : PlayingStyle::Of(p).GroundWindow(p);
    }
};
}
