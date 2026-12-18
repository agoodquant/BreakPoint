#pragma once
#include "Review.h"

namespace Harbour
{
// A temporary close-up inside a recorded point. The full tape stays
// available, and the bookmark survives stepping between different shots.
struct ShotFocus
{
    float Position{};
    int Angle{},Speed{};
    bool Paused{};
    ReplayLens Lens{};
    int Number{},First{},Impact{},Last{};
    int Hitter{};
    float BallSpeed{};

    bool Active() const {return Number>0;}

    void Frame(const std::vector<int>& hits,int end,int index)
    {
        Number=index+1;
        Impact=hits[index];
        // Allow the full toss on a serve. A quick volley can follow the
        // previous stroke almost immediately. Include just one impact.
        const int before=index ? hits[index-1]+1 : 0;
        const int after=Number<int(hits.size()) ? hits[Number]-1 : end;
        First=std::max(before,Impact-(index ? 94 : 148));
        Last=std::min(after,Impact+79);
    }

    // Near impact, playing speed follows sqrt(low^2 + (slope*x)^2).
    // Its integral in time is a sinh curve. Outside the transition the
    // tape runs in real time. Mapping both ways keeps step, scrub and
    // resume on the same curve at any rendering frequency.
    static constexpr double Low=.17,Radius=36.;
    static double Slope() {return std::sqrt(1.-Low*Low)/Radius;}
    static double Span() {return std::asinh(Slope()*Radius/Low)/Slope();}

    float Rate(float position) const
    {
        if (!Active()) return 1.f;
        const double x=(position-Impact)*Slope();
        return float(std::min(1.,std::sqrt(Low*Low+x*x)));
    }

    float Advance(float position,float ticks) const
    {
        if (ticks<=0) return position;
        if (!Active()) return position+ticks;
        const double delta=double(position)-Impact;
        const double k=Slope();
        const double elapsed=std::asinh(k*std::min(std::abs(delta),Radius)/Low)/k+
                             std::max(0.,std::abs(delta)-Radius);
        const double time=std::copysign(elapsed,delta)+ticks;
        const double result=Low*std::sinh(k*std::min(std::abs(time),Span()))/k+
                            std::max(0.,std::abs(time)-Span());
        return float(Impact+std::copysign(result,time));
    }
};
}
