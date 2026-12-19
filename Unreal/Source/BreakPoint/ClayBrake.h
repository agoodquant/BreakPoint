#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Sample in the same racket-side coordinates as FootworkState. This state
// lives on the 120 Hz clock and survives replay cuts. No change to the
// movement integrator, interception targets or time available to swing.
struct ClayBrake
{
    float Side{},Entry{},Age=1.f,Duration{},Intensity{},Along{};
    void Step(Vec last,Vec velocity,float dt)
    {
        if (dt<=0) return;
        Age+=dt;
        if (Age>=.094f && Age<Duration+.112f) return;
        const float speed=std::abs(last.x);
        if (speed<3.55f) return;
        // A cross-court sprint can turn into a run up the court. Reject
        // a change of heading when the athlete is still accelerating.
        const float braking=(last.Length()-velocity.Length())/dt;
        const float sign=last.x>0 ? 1.f : -1.f;
        const float across=(speed-sign*velocity.x)/dt;
        const float force=Ease(3.55f,6.61f,speed)*Ease(4.45f,13.8f,std::min(across,braking))
                         *(1-Ease(.49f,1.22f,std::abs(last.z)/speed));
        if (Age<.094f)
        {
            // A key release can straddle a tick. Let the first footfall
            // capture full braking pressure without restarting the slide.
            if (Side==sign) Intensity=std::max(Intensity,force);
            return;
        }
        if (force<.21f) return;
        Side=sign;
        Entry=speed;
        Intensity=force;
        Along=std::clamp(last.z/speed,-.64f,.64f);
        Duration=std::clamp(speed/std::max(15.7f,across),.197f,.437f);
        Age=0;
    }

    void Blend(const ClayBrake& next,float u)
    {
        if (Side==next.Side && next.Age>=Age) Age+=u*(next.Age-Age);
    }
};
}
