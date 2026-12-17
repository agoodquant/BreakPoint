#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Broadcast cameras in court metres. Anticipate the receiver's retreat,
// but keep the near shoes above the front row and the far serve in frame.
struct BaselineLens
{
    Vec Eye,Focus;
    float Fov;

    static BaselineLens Follow(int view,const Player& player,float ballX)
    {
        const float pan=player.X*.58f+ballX*.08f;
        const float lead=std::clamp(-player.VelocityZ*.19f,0.f,.92f);
        const float depth=std::clamp(-player.Z+lead-12.12f,0.f,2.48f);
        if (view==1)
        {
            // Pan and tilt from the aisle. Pulling a low lens back through
            // the next row puts a spectator directly in front of the ball.
            return {{pan,4.76f+.04f*depth,-21.f-.05f*depth},
                    {pan*.56f,.36f,-5.05f-1.62f*depth},71.f};
        }
        if (view==2)
        {
            // The near light bank starts 22.62 m behind the net. Keep
            // the entire rail under its lower edge, including on a lob.
            return {{pan*.3f,9.36f,-22.3f-.94f*depth},
                    {pan*.18f,.30f,-5.48f-.96f*depth},66.4f};
        }
        // The main camera rises over the seats on a deep return. The
        // focal length stays constant across the player's changes of pace.
        return {{pan,7.54f+.436f*depth,-23.6f-.47f*depth},
                {pan*.56f,.30f,-4.48f-1.12f*depth},60.6f};
    }
};
}
