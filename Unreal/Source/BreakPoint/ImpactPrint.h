#pragma once
#include "Flight.h"
#include "LineReview.h"

namespace Harbour
{
// Estimate the area swept out during contact. The centre slows from the
// incoming velocity to the rebound velocity, including the actual friction
// and spin impulse for this surface. The width rises and falls as the shell
// compresses. The millisecond dwell curve is a game approximation.
struct ImpactPrint
{
    float StartX{},StartZ{},DeltaX{},DeltaZ{};
    float Dwell{},Deflection{};
    struct Disk { float X,Z,Radius; };

    static ImpactPrint From(const BallMotion& before,const BallMotion& after)
    {
        const float speed=std::clamp(-before.Vy,0.f,26.f);
        const float dwell=std::clamp(.0053f-.000111f*speed,.00335f,.00516f);
        // First half-wave of an elastic shell with a lossy rebound. Keep a
        // finite contact spot from the felt even on an almost dead bounce.
        const float depth=std::min(.0195f,.92f*speed*dwell/Pi);
        return {before.Vx*dwell,before.Vz*dwell,(after.Vx-before.Vx)*dwell*.5f,
                (after.Vz-before.Vz)*dwell*.5f,dwell,depth};
    }

    Disk At(float fraction) const
    {
        if (Dwell<=0) return {0,0,LineReview::PrintRadius};
        const float u=std::clamp(fraction,0.f,1.f);
        const float crush=Deflection*std::max(0.f,std::sin(u*Pi));
        const float cap=.46f*crush;
        const float r=.00127f+std::sqrt(cap*(2*BallMotion::Radius-cap));
        return {(StartX+u*DeltaX)*u,(StartZ+u*DeltaZ)*u,r};
    }
    float Flattening() const { return Deflection/(2*BallMotion::Radius); }

    // Only one part of a moving print has to overlap the painted area.
    // Search the whole path then refine near its best contact. Testing
    // signed distance to the real corner keeps diagonal misses out.
    LineReview::Decision Judge(float x,float z,int receiver,bool serving,int side) const
    {
        auto sample=[&](float u)
        {
            const auto disk=At(u);
            return LineReview::Mark(x+disk.X,z+disk.Z,receiver,serving,side,disk.Radius);
        };
        constexpr int intervals=12;
        constexpr float step=1.f/intervals;
        auto best=sample(0);
        int index=0;
        for (int i=1;i<=intervals;++i)
        {
            auto mark=sample(i*step);
            if (mark.Margin>best.Margin)
            {
                best=mark;
                index=i;
            }
        }
        float lo=std::max(0,index-1)*step,hi=std::min(intervals,index+1)*step;
        for (int i=0;i<10;++i)
        {
            float l=(lo*2+hi)/3,r=(lo+hi*2)/3;
            auto a=sample(l),b=sample(r);
            if (a.Margin>best.Margin) best=a;
            if (b.Margin>best.Margin) best=b;
            if (a.Margin<b.Margin) lo=l;
            else hi=r;
        }
        return best;
    }
};
}
