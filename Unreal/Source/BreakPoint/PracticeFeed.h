#pragma once
#include "Training.h"
#include "TennisRig.h"

namespace Harbour
{
// Feed from a gentle self-toss by the far player. Until the racket meets
// it the ball follows a gravity arc from the free hand to the string bed.
struct PracticeFeed
{
    static constexpr Vec Start{.115f,1.09f,.417f};
    static constexpr Vec End{.782f,1.056f,.418f};
    static constexpr float Release=.183f;

    static bool Toss(Player& partner,BallMotion& ball,float clock)
    {
        const float phase=std::min(1.f,clock/PracticeSession::FeedTime);
        partner.Motion=1;
        partner.MotionTime=phase-1;
        partner.SwingTime=partner.MotionTime*PracticeSession::FeedTime;
        partner.Preparation=.52f;
        partner.Swing=Stroke::Drive;
        partner.HitWidth=End.x*partner.Scale();
        partner.HitDepth=End.z*partner.Scale();
        partner.HitHeight=End.y*partner.Scale();
        const float time=PracticeSession::FeedTime*(1-Release);
        const float u=std::clamp((phase-Release)/(1-Release),0.f,1.f);
        const Vec pos=Mix(Start,End,u)*partner.Scale();
        ball={partner.X-partner.Hand*pos.x,pos.y+.5f*9.81f*time*time*u*(1-u),partner.Z-pos.z};
        return phase>=1;
    }

    static void Send(const PracticeSession& drill,BallMotion& ball,int level)
    {
        const auto plan=drill.Plan(level);
        ball.Launch(plan.X,plan.Z,plan.Time,plan.Floor,-plan.Spin,0);
    }
};
}
