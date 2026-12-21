#pragma once
#include "PlayerFocus.h"

namespace Harbour
{
// One value per equipped head. The camera may move while a replay
// is paused. The skin changes only if the local shape, light blocking,
// pupil size or expression changes. Exact equality keeps sub-frame
// scrubbing and very small eye movements responsive.
class FaceSample
{
    struct Shape
    {
        Frame Chest,Head;
        Vec Centre,Skull,Collar;
        std::array<Vec,6> Arms;
        PlayerFocus Look;
        bool Night;
        bool operator==(const Shape&) const=default;
    };
    Shape Last{};
    bool Valid=false,Held=false;
public:
    bool Reused() const {return Held;}
    bool Reuse(const Pose& p,Vec collar,const PlayerFocus& f,bool close,bool night)
    {
        Held=false;
        if (!close) {Valid=false;return false;}
        const Shape sample{p.bone[1],p.bone[3],p.joint[1],p.joint[3],collar,
            {p.joint[10],p.joint[11],p.joint[12],p.joint[13],p.joint[14],p.joint[15]},
            f,night};
        Held=Valid && Last==sample;
        if (Held) return true;
        Last=sample;
        Valid=true;
        return false;
    }
};
}
