#pragma once
#include "TennisRig.h"

namespace Harbour
{
// Logical units match MenuLayout. Leave the corner free whenever
// a deep, wide recovery would bring the near shoe behind the score.
struct SolanaScore
{
    static constexpr float X=35,YFromBottom=91,Row=30,Strap=25;
    float Name,Width;

    SolanaScore(bool sets,bool games)
        : Name(sets ? 116.f : 138.f),
          Width(Name+(sets?32.f:0.f)+(games?34.f:0.f)+44.f) {}

    float Opacity(float left,float aboveBottom) const
    {
        // Keep the score steady through a routine crosscourt exchange.
        // Only a shoe within the last 28 logical pixels needs a fade.
        const float side=Ease(X+Width+1,X+Width+28,left);
        const float top=Ease(YFromBottom+Strap+1,YFromBottom+Strap+28,aboveBottom);
        return 1-(1-side)*(1-top);
    }
};
}
