#pragma once
#include <cmath>
#include <algorithm>

namespace Harbour
{
// Map signed physical seconds around contact to seconds on screen. The
// derivative is continuous through zero. There is no freeze frame and no
// simulation step or audio cue gets duplicated during the speed ramp.
struct ImpactClock
{
    bool Enabled{},WholeSwing{};
    int Speed=1;
    static constexpr double Shots[]={.5,1.,2.,4.};
    double Playback() const {return Shots[Speed];}

    double Screen(double t) const
    {
        if (WholeSwing) return t/.68+.239*std::asinh(t/.017);
        return t/.68+.275*std::asinh(t/.0048)+.32*std::atan(t/.0017);
    }
    float Rate(double t) const
    {
        const double w=WholeSwing ? .017 : .0048;
        double slope=1/.68+(WholeSwing?.239:.275)/std::sqrt(t*t+w*w);
        if (!WholeSwing) slope+=.32*.0017/(t*t+.0017*.0017);
        return float(Playback()/slope);
    }

    // Bisection of a strictly increasing function makes a seek, a
    // backwards frame step and playback land on the same sub-tick.
    double Court(double screen) const
    {
        if (screen==0) return 0;
        const double goal=std::abs(screen);
        double lo=0,hi=.68*goal;
        for (int i=0;i<32;++i)
        {
            const double middle=(lo+hi)*.5;
            if (Screen(middle)<goal) lo=middle;
            else hi=middle;
        }
        return std::copysign((lo+hi)*.5,screen);
    }
    int Cut(float t) const
    {
        if (!Enabled || WholeSwing) return 0;
        return t<-.018f ? -1 : t>.021f ? 1 : 0;
    }
};
}
