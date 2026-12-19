#pragma once
#include "MatchClock.h"

namespace Harbour
{
// The key moves over the course of an afternoon set. Record the clock
// with the ball so a pause holds the roof shadow and seeking a replay
// restores the light seen by both players at the time of the shot.
struct SolanaSun
{
    static constexpr int Minutes=45;
    static constexpr int Limit=Minutes*60*MatchClock::Rate;
    int Ticks{};

    void Advance() { if (Ticks<Limit) ++Ticks; }
    int Second() const {return Ticks/MatchClock::Rate;}
    double Travel() const {return double(Second())/(Minutes*60);}
    double Altitude() const {return 41.84-3.83*Travel();}
    double Heading() const {return 80.6+5.07*Travel();}
    float Intensity() const {return float(4.19-.235*Travel());}
};
}
