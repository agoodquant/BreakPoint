#pragma once
#include <algorithm>
#include <cmath>

namespace Harbour
{
// Signed distance in ticks from the last solved pose to the display time.
// Solve through the requested time so interpolation has both endpoints
// even across a contact or a landing.
class MatchClock
{
    double pending=0;

public:
    static constexpr int Rate=120;
    static constexpr float Step=1.f/Rate;
    void Reset() { pending=0; }

    void Advance(float seconds)
    {
        // Subtracting a rounded float step from a double accumulator can
        // move the controller one tick ahead under fast floating-point
        // optimizations. Subtract whole ticks and snap only within 84 ns
        // of an exact boundary. Keep the rest across refreshes and replays.
        pending+=double(std::clamp(seconds,0.f,.125f))*Rate;
        const double whole=std::round(pending);
        if (std::abs(pending-whole)<1.e-5) pending=whole;
    }

    bool TakeStep()
    {
        if (pending<=0) return false;
        pending-=1;
        return true;
    }

    // Read after taking all steps. At a boundary show the latest picture.
    float Blend() const {return float(1.+pending);}
};
}
