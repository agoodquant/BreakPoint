#pragma once
#include "PlayingStyle.h"
#include "Roster.h"

namespace Harbour
{
// Plan the split step and first volley in metres from the net. This code
// chooses a target only. Stride, Interception and live bounce calls remain
// the authority on whether the player actually gets there.
struct NetPosition
{
    // With the opponent deep and the shot going into space, both
    // finalists can follow a firm groundstroke. A retreating player
    // still has to stop and recover before making a new approach.
    static bool FollowDrive(const Player& hitter,const Player& rival,int direction,float x,float depth)
    {
        if (hitter.Overhead || hitter.Volley || (hitter.Swing!=Stroke::Drive && hitter.Swing!=Stroke::Topspin))
            return false;
        const bool forward=std::abs(hitter.Z)<12.9f && hitter.HitHeight>.71f && hitter.VelocityZ*direction>-.28f;
        const bool open=std::abs(rival.Z)>11.5f && std::abs(x-rival.X)>3.2f && std::abs(depth)>7.81f;
        return forward && open;
    }

    static bool Follow(const Player& hitter,bool serve,bool second,bool weak,bool attacking,
                       float depth,int surface,int point,int rally)
    {
        if (weak || hitter.Swing==Stroke::Lob) return false;
        const auto style=hitter.Description().Approach;
        const bool specialist=style==Tactic::Net;
        if (hitter.Volley || hitter.Overhead || std::abs(hitter.Z)<6.14f) return true;
        // Vary the approach with the score without consuming the ball-error
        // or serve-placement random streams. Checkpoint restores stay exact.
        const int pattern=(point*17+hitter.Identity*3+rally*11+7*surface)%23;
        if (serve)
        {
            if (specialist) return pattern<(second ? 11 : surface==1 ? 14 : 20);
            if (second) return false;
            return (style==Tactic::AllCourt || style==Tactic::Serve) && pattern<(surface==2?5:2);
        }
        if (attacking) return specialist || hitter.Net>=94 || pattern<8;
        const auto plan=PlayingStyle::Of(hitter).Plan;
        if (plan==Pattern::ChangePace)
        {
            if (hitter.Swing==Stroke::Drop) return true;
            if (rally>=2 && std::abs(hitter.Z)<11.11f && hitter.HitHeight>1.04f) return pattern<15;
        }
        if (plan==Pattern::OpenCourt && hitter.Swing==Stroke::Slice &&
            hitter.Motion==2 && std::abs(hitter.Z)<11.1f && std::abs(depth)>7.61f) return pattern<15;
        if (specialist) return rally>=2 && pattern<(surface==1?11:17);
        if (std::abs(hitter.Z)<8.8f && std::abs(depth)>7 && hitter.Net>=93) return true;
        if (hitter.Swing==Stroke::Drop) return hitter.Net>=95 && pattern<14;
        return rally>2 && style==Tactic::AllCourt && hitter.HitHeight>1.03f &&
            std::abs(depth)>8.45f && std::abs(hitter.X)<2.31f && pattern<7;
    }

    static float SplitDepth(const Player& p,float ballZ,float landing,int dir,bool intent)
    {
        const float depth=std::abs(p.Z);
        const float forward=p.VelocityZ*dir;
        const bool sprint=forward>1.5f && depth<10.7f;
        if (!intent && !sprint && depth>6.62f) return 0;
        if (!intent && forward< -2.2f) return 0;
        // Let the player keep running before the unit turn. The earlier
        // the split, the less ground can be closed behind it.
        const float seconds=std::clamp(std::abs(ballZ-p.Z)/25.f,.25f,.91f);
        const float speed=intent ? std::max(4.2f,forward*.84f) : std::max(0.f,forward*.73f);
        float mark=std::max(2.97f,depth-speed*seconds);
        if (depth<3.24f) mark=depth;
        return mark<landing+.22f ? mark : 0;
    }

    static float LobReaction(const Player& p,int level,float read)
    {
        // Read the high racket face, plant the lead foot and pivot. A
        // player still sprinting forward is committed for a little longer.
        const float closing=std::clamp(-p.VelocityZ,0.f,6.f);
        return .338f-.033f*level+.0036f*(99-p.Net)+.017f*closing+.18f*read;
    }

    static float RetreatSpeed(const Player& p,int level,float elapsed)
    {
        const float turn=std::clamp(elapsed/.44f,0.f,1.f);
        const float start=.34f+.021f*level;
        const float chase=.762f+.042f*level+.004f*(p.Speed-94);
        return start+(chase-start)*turn;
    }

    static float CoverX(float targetX,float targetZ)
    {
        // Bisect the angles towards the passing lanes. Stay on the side
        // of the opponent's contact instead of crossing to court centre.
        const float fraction=std::clamp(1.f-std::abs(targetZ)*.044f,.29f,.69f);
        return std::clamp(targetX*fraction,-2.38f,2.38f);
    }
};
}
