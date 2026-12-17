#pragma once
#include "PlayingStyle.h"
#include "Roster.h"

namespace Harbour
{
// The player's target is an interception time on the actual rebound.
// Shortening every approach to a fixed 1.7 m after the bounce put even
// high-arching topspin balls below the knee.
struct ReceivingPosition
{
    static constexpr float RearLimit=14.55f;
    static float Home(const Player& p,int surface)
    {
        const Tactic tactic=p.Description().Approach;
        const float cushion=surface==1?.36f:surface==2?-.22f:0.f;
        const float adjustment=8.2f*PlayingStyle::Of(p).Timing;
        return 12.35f+adjustment+cushion+(tactic==Tactic::Counter || tactic==Tactic::Spin?.38f:
                               tactic==Tactic::Attack || tactic==Tactic::Net?-.28f:0.f);
    }

    static float Bounce(const Player& p,const BallMotion& rebound,float z,Stroke stroke,int surface)
    {
        const Tactic tactic=p.Description().Approach;
        // Players who like taking time away meet the rising ball in front.
        // Defenders trade territory for height, subject to the back fence.
        const float style=PlayingStyle::Of(p).Timing+(tactic==Tactic::Counter || tactic==Tactic::Spin?.024f:
                          tactic==Tactic::Attack || tactic==Tactic::Net?-.023f:0.f);
        const float pace=std::abs(rebound.Vz);
        const float lift=std::max(0.f,rebound.Vy);
        const float preference=.273f+style+(surface==1?.018f:0.f);
        float seconds=std::min(preference,lift*.081f);
        if (stroke==Stroke::Slice) seconds=std::min(.319f+style,lift*.083f);
        float space=std::clamp(pace*seconds*.956f+.49f,2.02f,4.91f);
        return std::min(RearLimit-.12f,std::abs(z)+space);
    }

    static float Depth(const Player& striker,Stroke stroke,float target,bool drill)
    {
        if (stroke==Stroke::Drop) return 2.9f;
        if (stroke==Stroke::Slice) return 8.1f;
        if (drill || stroke==Stroke::Lob) return 10.24f;
        // A sharp cross-court angle uses more of the width of the box.
        // Less depth lets a ball leave the court at the sideline.
        const float across=std::abs(striker.X-target);
        const float angle=std::clamp((across-2.3f)*.24f,0.f,1.f);
        const float shape=stroke==Stroke::Topspin ? .39f : 0.f;
        return 9.87f-shape-.92f*angle+.31f*std::clamp(striker.HitHeight-.85f,-.56f,.8f);
    }
};
}
