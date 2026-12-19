#pragma once
#include "StrokePose.h"
#include "Flight.h"

namespace Harbour
{
// Derive the finish from the ball that was actually struck. A hard
// drive keeps its full extension. A checked overhead or a short reply
// gives at the wrist so the frame cannot run through the departing ball.
// This is visual state only and does not feed back into the point.
struct ImpactTransfer
{
    static float Release(const Rig& rig,const Player& hitter,const BallMotion& ball,int side)
    {
        if (hitter.Motion<=0 || hitter.Feeding) return 1.f;
        const float end=side ? -1.f : 1.f;
        const Vec relative{(ball.Vx-hitter.VelocityX)*end*hitter.Hand,ball.Vy,
                           (ball.Vz-hitter.VelocityZ)*end};
        // Estimate the normal speed of this particular player's stroke
        // in their own moving frame. The ball also needs space to regain
        // its round shape as the hoop springs back.
        constexpr float dt=.009f;
        Player sample=hitter;
        sample.SwingTime=dt;
        sample.MotionTime=dt/sample.FollowTime();
        sample.FollowPace=1.f;
        sample.Impact={}; // estimate the unobstructed swing
        Pose natural;
        natural.Sample(rig,sample,true);
        const Vec travel=(natural.StringCentre()-StrikeZone::Center(hitter))*(hitter.Scale()/dt);
        const Vec normal=natural.bone[16].front;
        const float pace=travel.Dot(normal);
        const float exit=relative.Dot(normal);
        return pace>1.f ? std::clamp((exit-3.72f)/pace,.045f,1.f) : 1.f;
    }
};
}
