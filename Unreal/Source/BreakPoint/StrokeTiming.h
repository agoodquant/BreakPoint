#pragma once
#include "NetGame.h"
#include "TennisRig.h"

namespace Harbour
{
// The absolute swing clock is measured in seconds either side of impact.
// The pose clock is normalized to [-1,1]. Early preparation can pause at
// the top of the take-back. A late block omits the pause and travels a
// shorter path, still arriving at phase zero on the actual contact frame.
struct StrokeTiming
{
    static constexpr float Reflex=.080f;
    static constexpr float Hold=.296f;

    static float Phase(float elapsed,float remaining)
    {
        const float full=std::min(.56f,std::max(Reflex,elapsed+remaining));
        const float load=std::min(elapsed,.49f*full);
        const float hit=std::max(0.f,.51f*full-remaining);
        return std::clamp(-1+(load+hit)/full,-1.f,0.f);
    }

    static void Aim(Player& p,float seconds,bool resolved,float dt)
    {
        // A miss in the interception search is a reason to hold the
        // shoulders loaded, not to accelerate toward a stale estimate.
        seconds=resolved ? std::max(0.f,seconds) : std::max(Hold,seconds);
        if (resolved)
        {
            const float available=seconds+p.HeldTime;
            p.Preparation=std::min(p.Preparation,std::clamp(available/(p.Volley?.246f:.44f),.18f,1.f));
        }
        // A contact search replaces the launch estimate roughly a
        // third of a second before impact. Absorb that timing correction
        // while preparing, preserving the true clock through the ball.
        if (seconds>.175f && p.HeldTime>dt && p.SwingTime<0)
        {
            float advance=-p.SwingTime-dt;
            float limited=advance+std::clamp(seconds-advance,-dt,dt);
            seconds+=Ease(.175f,.29f,seconds)*(limited-seconds);
        }
        p.SwingTime=-seconds;
        p.MotionTime=Phase(p.HeldTime,seconds);
    }
};
}
