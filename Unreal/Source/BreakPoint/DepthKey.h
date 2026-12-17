#pragma once
#include <algorithm>
#include <cmath>

namespace Harbour
{
// A held W or S has no analogue pressure. Give it the same stopping
// distance as a series of shorter steps. The player keeps full control
// of the travel direction. Tapping again at the mark releases the brake.
struct DepthKey
{
    int Axis{};
    bool Closing{};

    float Apply(float demand,float gap)
    {
        const int requested=(demand>.05f)-(demand<-.05f);
        const float room=gap*requested;
        if (requested!=Axis)
        {
            Axis=requested;
            Closing=Axis!=0 && room>.287f;
        }
        if (!Closing) return demand;
        if (room<=.032f) return 0.f;
        // Leave some of the acceleration budget for a diagonal run.
        // Match the derivative to the stopping distance near the mark.
        const float speed=std::min(8.8f*room,std::sqrt(25.4f*room));
        return std::clamp(demand,-speed,speed);
    }
};
}
