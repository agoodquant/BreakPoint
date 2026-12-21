#pragma once
#include "PlayerMovement.h"

namespace Harbour
{
// When the camera holds the live court between points, let both
// players reach the next service box before handing over the ball.
// The trip consumes no tactical inputs or random numbers.
struct WalkBack
{
    static constexpr float GatherSeconds=.684f;
    struct Route
    {
        float direction{},pace{},turnTime{};
        bool set=false;

        void Advance(Player& p,float dx,float dz,float time,float dt)
        {
            const float distance=std::hypot(dx,dz);
            if (!set)
            {
                const float end=p.Z>0 ? -1.f : 1.f;
                const float angle=std::atan2(dx*end*p.Hand,dz*end);
                // On a short change of side, shuffle or take a cross step.
                // A long walk from the net deserves a full turn.
                direction=angle*Ease(.86f,3.28f,distance);
                turnTime=.49f+.184f*std::abs(direction);
                pace=1.59f+.732f*Ease(2.8f,9.4f,distance);
                set=true;
            }
            const float leaving=Ease(.683f,.683f+turnTime,time);
            p.Walking=true;
            p.WalkHeading=direction;
            const float arriving=Ease(.036f,.272f+1.23f*turnTime*pace,distance);
            p.WalkYaw=direction*leaving*arriving;
            // Slow through a few shorter steps. Do not use the last few
            // centimetres to stop a player still travelling at full speed.
            float speed=pace*Ease(.586f,.87f+.68f*turnTime,time);
            speed=std::min(speed,std::sqrt(std::max(0.f,5.34f*distance)));
            const float amount=std::min(12.f,speed/std::max(distance,.0001f));
            PlayerMovement::Stride(p,dx*amount,dz*amount,dt,false);
            p.Pivot=0;
            if (distance<.001f && std::hypot(p.VelocityX,p.VelocityZ)<.02f)
            {
                p.X+=dx-p.VelocityX*dt;
                p.Z+=dz-p.VelocityZ*dt;
                p.VelocityX=p.VelocityZ=p.Run=0;
            }
        }
    };
    Route Paths[2]{};
    float settled{};
    bool Enabled{},Skip{};
    void Advance(Player& player,int side,float dx,float dz,float time,float dt)
    {
        Paths[side].Advance(player,dx,dz,time,dt);
    }
    bool AtLine(Player (&players)[2],int server,float time,float dt)
    {
        if (Skip) return true;
        if (time<2.09f) return false;
        for (const auto& p:players)
            if (p.Motion>=0 || p.Run>0.f || p.VelocityX!=0 || p.VelocityZ!=0 || p.WalkYaw!=0) return false;
        settled+=dt;
        // Give one foot the weight while the other finds the baseline.
        const float u=std::clamp((settled-.118f)/GatherSeconds,0.f,1.f);
        for (int i=0;i<2;++i)
        {
            players[i].Gather=u;
            players[i].ToServe=i==server;
        }
        return settled>.846f;
    }
};
}
