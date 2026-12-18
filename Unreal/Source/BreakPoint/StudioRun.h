#pragma once
#include "Roster.h"

namespace Harbour
{
// The same player and contact solver as live play, with a reproducible
// route to the ball. Integrate a smooth change of speed so that feet and
// court travel agree even when the viewer skips or reverses frames.
enum class Route { Set, Wide, Close, Receive };

struct StudioRun
{
    static float Ramp(float t,float start,float finish)
    {
        const float u=std::clamp((t-start)/(finish-start),0.f,1.f);
        return std::max(0.f,t-finish)+(finish-start)*u*u*u*(1-.5f*u);
    }

    static float Position(Route path,float t)
    {
        if (path==Route::Close)
            return 3.81f*t-2.68f*Ramp(t,-.13f,.174f)-1.13f*Ramp(t,.147f,.352f);
        if (path==Route::Receive)
            return 3.58f*(Ramp(t,-.414f,-.22f)-Ramp(t,-.146f,.073f));
        return 5.29f*(Ramp(t,-.504f,-.269f)-Ramp(t,-.242f,.058f))-
               3.91f*(Ramp(t,.114f,.314f)-Ramp(t,.336f,.573f));
    }

    static void Move(Player& p,Route path,int surface,float t,float z,float dt)
    {
        if (path==Route::Set) return;
        const float x=Position(path,t);
        const float offset=x-Position(path,0);
        const float speed=(x-Position(path,t-dt))/dt;
        const int wing=p.Motion==1 ? 1 : -1;
        const float side=path==Route::Close ? .282f : 1.f;
        const float ahead=path==Route::Close ? .953f : path==Route::Receive ? .286f : .075f;
        p.X=offset*p.Hand*wing*side;
        p.Z=z+offset*ahead;
        p.VelocityX=speed*p.Hand*wing*side;
        p.VelocityZ=speed*ahead;
        p.StartStride(p.VelocityX,p.VelocityZ);
        const float pace=std::hypot(p.VelocityX,p.VelocityZ);
        p.Run=std::min(1.f,pace*.2f);
        p.Stride=std::fmod(p.Stride+pace*dt/p.StrideLength(pace),1.f);
        p.Steps.Advance(speed*wing*side,p.VelocityZ,wing,t>0,surface,dt);
        if (path==Route::Receive)
        {
            p.Alert=1.f;
            p.SplitClock=std::min(.5f,t+.458f);
            p.ReturnLoad=.864f;
            p.Preparation=.51f;
            if (t<0) p.MotionTime=std::max(-1.f,t/.241f);
        }
    }
};
}
