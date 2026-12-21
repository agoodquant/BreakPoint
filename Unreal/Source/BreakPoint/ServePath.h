#pragma once
#include "Flight.h"

namespace Harbour
{
// The release tick is latched for both the flight solver and the HUD.
// A longer toss opens a slightly wider window in real milliseconds.
struct ServeTiming
{
    enum class Result { Waiting, Early, Clean, Late, Held };
    static constexpr float Tolerance=20.f/343.f;
    float Phase=-1,Offset{},Quality=.68f;
    Result Feedback=Result::Waiting;
    bool Locked() const { return Feedback!=Result::Waiting; }

    // Open the face for an early release and close it for a late one.
    // Once past the green band a held key builds the same error as a
    // release on the current tick. It never snaps to a new pose at impact.
    float FaceBias(float now,float ideal) const
    {
        const float delta=Locked() ? Phase-ideal : std::max(0.f,now-ideal);
        const float outside=std::abs(delta)-Tolerance;
        if (outside<=0.f) return 0.f;
        return -std::copysign(std::min(1.f,outside/(.29f-Tolerance)),delta);
    }

    void Register(float phase,float ideal,float duration,bool down)
    {
        if (Locked() || (down && phase<1)) return;
        Phase=phase;
        Offset=(phase-ideal)*duration;
        if (down) { Feedback=Result::Held; return; }
        const float distance=std::abs(phase-ideal);
        Quality=std::clamp(1-distance,.4f,1.f);
        Feedback=distance<=Tolerance ? Result::Clean : Offset<0 ? Result::Early : Result::Late;
    }
};

// Hand, release and impact share one local coordinate system. Once free the
// ball travels under gravity. Choosing a longer toss raises the apex without
// pulling the ball toward the racket on the way down.
struct ServePath
{
    struct Sample { float x,y,z,vx,vy,vz; };
    static constexpr float StartHeight=1.10f, ReleaseHeight=1.76f, HitHeight=2.64f;
    static constexpr float Release=.235f;
    static constexpr float PalmDepth=.049f;
    static float Duration(int style)
    {
        return style==0 ? .774f : style==1 ? 1.103f : .946f;
    }

    static Sample At(int style,float phase,float scale=1.f)
    {
        const float duration=Duration(style);
        const float lift=Release*duration;
        const float airborne=duration-lift;
        const float vx=(.17f+.193f)*scale/airborne;
        const float vy=(HitHeight-ReleaseHeight)*scale/airborne+.5f*BallMotion::Gravity*airborne;
        const float vz=(.255f-.391f)*scale/airborne;
        if (phase<Release)
        {
            const float t=std::clamp(phase/Release,0.f,1.f);
            const float shape=t*t*(3-2*t),slope=t*t*(t-1)*lift;
            const float ds=6*t*(1-t)/lift,dm=t*(3*t-2);
            // Start beside the racket throat, then let the hands part.
            // The Hermite end tangent is the exact free-flight velocity.
            constexpr float startX=.038f,startZ=.436f;
            constexpr float dx=-.193f-startX,dz=.391f-startZ;
            return {(startX+dx*shape)*scale+vx*slope, (StartHeight+(ReleaseHeight-StartHeight)*shape)*scale+vy*slope,
                    (startZ+dz*shape)*scale+vz*slope, dx*ds*scale+vx*dm,
                    (ReleaseHeight-StartHeight)*ds*scale+vy*dm, dz*ds*scale+vz*dm};
        }
        const float t=(phase-Release)*duration;
        const float g=BallMotion::Gravity;
        return {-.193f*scale+t*vx,ReleaseHeight*scale+t*(vy-.5f*g*t),.391f*scale+t*vz,vx,vy-g*t,vz};
    }
};
}
