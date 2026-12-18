#pragma once
#include <cmath>

namespace Harbour
{
// Critical damping in continuous time for a position or a lens setting.
// A cut is an exact placement. A paused camera holds both its position
// and its velocity until the recording moves again.
template<class T>
struct CameraSpring
{
    T Position{},Velocity{};
    void Update(T target,float frequency,float dt,bool cut)
    {
        if (cut) { Position=target;Velocity={};return; }
        if (dt<=0) return;
        const T gap=Position-target;
        const T slope=Velocity+gap*frequency;
        const float fall=std::exp(-frequency*dt);
        Position=target+(gap+slope*dt)*fall;
        Velocity=(Velocity-slope*(frequency*dt))*fall;
    }
};
}
