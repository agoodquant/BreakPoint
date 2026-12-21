#pragma once
#include "TennisRig.h"

namespace Harbour
{
// The last cloth row lies perpendicular to the thigh. Distances
// are measured down the leg from the hip, including the side vent.
struct ShortHem
{
    static constexpr float Slide=.96f,Drift=.33f,Front=.003f;
    static float Depth(float outside,float front,int id)
    {
        return .303f-.012f*Ease(.871f,1.f,outside)+.007f*front-.008f*(id%3);
    }
};
}
