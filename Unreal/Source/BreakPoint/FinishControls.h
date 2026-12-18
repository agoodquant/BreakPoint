#pragma once
#include "WatchPoints.h"

namespace Harbour
{
// Repeatable inputs for the two diagnostic runners. The same fixture is
// used at 120 Hz in the renderer and 60 Hz in the native simulation test.
// No input from this sequence is used in an interactive attempt.
struct FinishControls
{
    int X,Z,Delay,Aim;
    bool Drop;
    static Controls At(int index,int tick)
    {
        constexpr FinishControls plan[]={
            {1,0,60,-1,true},{-1,1,36,1,false},{1,0,36,1,false},
            {-1,0,78,-1,false},{-1,0,66,1,false},{1,0,30,-1,false},
            {1,0,90,-1,true}
        };
        static_assert(sizeof(plan)/sizeof(plan[0])==WatchPoints::Count);
        const auto& move=plan[index];
        Controls keys;
        keys.Horizontal=float(tick<move.Delay ? move.X : move.Aim);
        keys.Forward=float(move.Z);
        keys.Flat=tick>=move.Delay && !move.Drop;
        keys.Drop=tick>=move.Delay && move.Drop;
        return keys;
    }
};
}
