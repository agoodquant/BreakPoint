#pragma once
#include "ImpactPrint.h"
#include "NetPosition.h"
#include "PlayerMovement.h"

namespace Harbour
{
// A prediction never changes the live ball, either player or the score.
// Its coordinates use the same court space as Flight. Time is measured
// in seconds from the last contact, including any earlier bounce.
struct ReturnPlan
{
    struct Context
    {
        int Receiver,Surface,ServeSide;
        float Depth;
        Stroke Kind;
        bool Serve,Drop,Practice,NetDrill,Closing;
    };

    float X{},Y{},Z{},Time{};
    float GuideX{},GuideZ{},AttackZ{},ReceiveZ{};
    bool FirstBounceKnown{},ProjectedIn=true;
    bool Short{},TakeVolley{},RunBack{};

    float StandAt(const Player& runner,int receiver,float depth,bool drop,bool serve) const
    {
        if (Short) return AttackZ;
        if (ReceiveZ!=0) return ReceiveZ;
        if (TakeVolley) return runner.Z;
        const int end=receiver==0 ? -1 : 1;
        return end*std::fmin(12.75f,std::abs(depth)+(drop?1.2f:serve?4.9f:1.7f));
    }

    static ReturnPlan Trace(BallMotion path,const Player& runner,const Context& read)
    {
        ReturnPlan result;
        const int dir=read.Receiver==0 ? 1 : -1;
        const float mark=read.Serve || read.Drop || read.Practice ? 0.f :
            NetPosition::SplitDepth(runner,path.Z,std::abs(read.Depth),dir,read.Closing);
        result.TakeVolley=mark>0 || (read.Practice && read.NetDrill && read.Receiver==0);
        if (result.TakeVolley) result.ReceiveZ=-dir*(mark>0 ? mark : std::abs(runner.Z));

        bool readBounce=!result.TakeVolley && !read.Drop && !read.Serve &&
                        std::abs(read.Depth)<LineReview::Baseline+.38f;
        float intercept=result.StandAt(runner,read.Receiver,read.Depth,read.Drop,read.Serve)+dir*.46f;
        constexpr float tick=1.f/120;
        int contacts=0;
        float peak=0;
        for (int i=1; i<=480; ++i)
        {
            float x,z;
            if (!contacts) peak=std::fmax(peak,path.Y);
            BallMotion incoming;
            if (path.Advance(tick,read.Surface,x,z,&incoming) && ++contacts==1)
            {
                result.FirstBounceKnown=true;
                result.GuideX=x;
                result.GuideZ=z;
                result.ProjectedIn=ImpactPrint::From(incoming,path).Judge(
                    x,z,read.Receiver,read.Serve,read.ServeSide).Margin>=0;
                if (readBounce)
                {
                    result.ReceiveZ=-dir*ReceivingPosition::Bounce(runner,path,z,read.Kind,read.Surface);
                    intercept=result.ReceiveZ+dir*.46f;
                    readBounce=false;
                }
                // Step through a high, short ball on the rising side.
                if (!read.Serve && std::abs(z)<8.25f && peak>2.05f &&
                    std::abs(path.Vz)<10.5f && path.Vy>3.8f)
                {
                    result.Short=true;
                    intercept=z+path.Vz*std::fmin(.265f,path.Vy*.04f);
                    result.AttackZ=intercept-dir*.48f;
                }
            }
            result.Time=tick*i;
            if (!contacts && result.TakeVolley && !read.Practice &&
                result.AdjustForLob(path,runner,dir,intercept,readBounce)) continue;
            if ((!readBounce && dir*(path.Z-intercept)<=0) || contacts==2 || path.Rolling) break;
        }
        result.X=path.X;
        result.Y=path.Y;
        result.Z=path.Z;
        return result;
    }

private:
    // Continue tracing a lob until the ball drops within overhead reach.
    // A runner unable to reach it in time must play the bounce instead.
    bool AdjustForLob(const BallMotion& path,const Player& runner,int dir,
                      float& intercept,bool& readBounce)
    {
        if (dir*(path.Z-intercept)<=0 && path.Y>2.41f)
        {
            RunBack=true;
            if (path.Vy>=0 || path.Y>2.49f) return true;
        }
        if (RunBack && path.Vy<0 && path.Y<=2.49f)
        {
            intercept=path.Z;
            ReceiveZ=-dir*std::min(ReceivingPosition::RearLimit,std::abs(path.Z)+.41f);
        }
        if (RunBack && dir*(path.Z-intercept)<=0)
        {
            const float needX=std::max(0.f,std::abs(path.X-runner.X)-.9f);
            const float needZ=std::max(0.f,std::abs(ReceiveZ-runner.Z)-.55f);
            const float available=PlayerMovement::RunSpeed(runner,1.05f)*std::max(0.f,Time-.145f);
            if (std::hypot(needX,needZ)>available)
            {
                TakeVolley=false;
                readBounce=true;
                ReceiveZ=0;
            }
        }
        return false;
    }
};
}
