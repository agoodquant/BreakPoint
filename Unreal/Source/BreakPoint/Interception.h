#pragma once
#include "StrokeTiming.h"
#include "Flight.h"

namespace Harbour
{
// This is the same physical window used to commit a hit and to preview
// the last part of the stroke. The preview only moves copies.
struct Interception
{
    int Direction,Surface,Level;
    bool Human,Serve,WaitForBounce;
    bool Overhead(const BallMotion& b,int bounces) const
    {
        return !Serve && !bounces && b.Y>1.89f;
    }
    bool Reach(const Player& p,const BallMotion& b,int bounces) const
    {
        float z=(b.Z-p.Z)*Direction;
        const bool single=p.Motion==2 && !p.Backhand && !p.Slice && bounces;
        const bool volley=!Serve && !bounces && !Overhead(b,bounces);
        if (p.HeldTime<StrokeTiming::Reflex || (WaitForBounce && !bounces) || z<-.77f || z>(single?.62f:volley?.576f:.47f) || b.Y<.25f || b.Y>2.56f)
            return false;
        float radius=(Human?1.47f:1.07f+Level*.055f)+(p.Footwork==1?.072f:0)
                    +(!p.Backhand && p.Motion==2?.098f:0);
        float x=b.X-p.X,behind=std::min(0.f,z);
        // A reflex near the body needs less time than reaching down
        // behind a hip or changing direction from a lateral sprint.
        // Knee flexion, dropping the hand and reaching sideways overlap.
        // Do not charge them serially, especially on a low grass skid
        // where the ball can move 14 cm during one simulation step.
        const float across=std::max(0.f,std::abs(x)-.68f)*.06f;
        const float down=std::max(0.f,.70f-b.Y)*.069f;
        const float back=behind*.032f;
        const float late=std::sqrt(across*across+down*down+back*back);
        if (p.HeldTime<StrokeTiming::Reflex+late) return false;
        return x*x+behind*behind<=radius*radius;
    }

    struct Contact
    {
        float Time,Width,Height,Depth;
        bool High,Volley=false;
    };

    // Resolve the contact nearest to the athlete frame by frame, including
    // an intervening bounce. An estimate from the initial launch can be off
    // by more than a metre on a running volley or a low skidding slice.
    template<class Move>
    bool Find(Player p,BallMotion path,int bounces,float dt,Contact& contact,Move advance) const
    {
        constexpr float horizon=.33f;
        for (int i=0;i<=40 && i*dt<=horizon;++i)
        {
            if (Reach(p,path,bounces))
            {
                contact={i*dt,(path.X-p.X)*Direction*p.Hand,path.Y,(path.Z-p.Z)*Direction,Overhead(path,bounces),
                         !bounces && !Serve && !Overhead(path,bounces)};
                return true;
            }
            if ((path.Z-p.Z)*Direction<-.79f || path.Rolling || bounces>=2) return false;
            if ((path.Z-p.Z)*Direction>1.5f+(horizon-i*dt)*(std::abs(path.Vz)+10)) return false;
            p.HeldTime+=dt;
            advance(p);
            float x,z;
            if (path.Advance(dt,Surface,x,z) && ++bounces>=2) return false;
        }
        return false;
    }
};
}
