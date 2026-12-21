#pragma once
#include "Roster.h"

namespace Harbour
{
// The same local-to-court transform as the player mesh. Yaw is in
// the player's own frame, before handedness and the far-end turn.
struct PlayerSpace
{
    Vec Root;
    float Scale,Across,Along,C,S;

    PlayerSpace(const Player& p,int end)
        : Root{p.X,0,p.Z},Scale(p.Scale()),Across(end ? -float(p.Hand) : float(p.Hand)),
          Along(end ? -1.f : 1.f),C(std::cos(p.WalkYaw)),S(std::sin(p.WalkYaw)) {}

    Vec Direction(Vec v) const
    {
        return {Across*(C*v.x+S*v.z),v.y,Along*(C*v.z-S*v.x)};
    }
    Vec Point(Vec v) const {return Root+Direction(v)*Scale;}
};
}
