#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Contact belongs to a launch, not to a particular arm pose. In particular,
// completing a swing after a miss must never excite the strings. Keep the
// small event in the recording so even a seek inside a tick is repeatable.
struct StringImpact
{
    int Hitter=-1;
    float Age=1.f,Strength{},Brush{};
    Vec Origin{},Outgoing{},Normal{};
    // Keep the launch values. The arm recovers and the spin changes before
    // a slow display frame or a replay reaches the sound mixer.
    float Preparation=1.f,Timing=1.f,SpinRPM{};

    void Strike(int player,const BallMotion& incoming,const BallMotion& leaving,
                float preparation=1.f,float timing=1.f)
    {
        Hitter=player;
        Age=0;
        Origin={leaving.X,leaving.Y,leaving.Z};
        Outgoing={leaving.Vx,leaving.Vy,leaving.Vz};
        const Vec impulse=Outgoing-Vec{incoming.Vx,incoming.Vy,incoming.Vz};
        const float speed=impulse.Length();
        Normal=impulse.Unit();
        Strength=std::clamp(speed/53.f,.14f,1.f);
        const float forward=player ? -1.f : 1.f;
        Brush=std::clamp((leaving.Wx-incoming.Wx)*forward/(4600.f*BallMotion::Rpm),-1.f,1.f);
        Preparation=std::clamp(preparation,0.f,1.f);
        Timing=std::clamp(timing,0.f,1.f);
        SpinRPM=BallMotion::Length(leaving.Wx,leaving.Wy,leaving.Wz)/BallMotion::Rpm;
    }

    bool Active(int player) const
    {
        return Hitter==player && Age>-.008f && Age<.043f;
    }

    // The rigid-body solver treats contact as instantaneous. The rendering
    // envelope spans roughly five milliseconds around that instant. Higher
    // loads have a slightly shorter dwell and a deeper pocket.
    float Dwell() const { return .00576f-.00109f*Strength; }
    float Span() const { return Dwell()*(Age<0?.421f:.579f); }
    float Depth() const { return .0041f+.0118f*Strength; }
    float Flatten() const { return .102f+.259f*Strength; }

    float Pressure() const
    {
        if (Hitter<0) return 0;
        const float u=std::abs(Age)/Span();
        if (u>=1) return 0;
        // A steeper incoming slope and a longer release. The gradient
        // goes to zero at maximum compression from either direction.
        const float slope=Age<0 ? 2.36f : 1.47f;
        return 1-u*u*((3-slope)-(2-slope)*u);
    }

    static StringImpact Blend(const StringImpact& a,const StringImpact& b,float t,bool launch)
    {
        StringImpact hit=a;
        if (launch && b.Hitter>=0 && b.Age==0)
        {
            hit=b;
            hit.Age=(t-1.f)/120.f;
        }
        else if (a.Hitter==b.Hitter && a.Age<=b.Age)
            hit.Age+=(b.Age-a.Age)*t;
        return hit;
    }
};
}
