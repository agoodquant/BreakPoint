#pragma once
#include "CoreMinimal.h"
#include "Scoreboard.h"

namespace Harbour
{
inline FString PointLabel(const Scoreboard& Board,int32 Side)
{
    if (Board.SetPlay() && (Board.Sets[0]==Board.SetsNeeded || Board.Sets[1]==Board.SetsNeeded))
        return TEXT("");
    if (!Board.RegularGame()) return FString::FromInt(Board.Score[Side]);
    if (Board.Score[Side]>3 && Board.Score[Side]>Board.Score[1-Side]) return TEXT("AD");
    static const TCHAR* const Values[]={TEXT("0"),TEXT("15"),TEXT("30"),TEXT("40")};
    return Values[FMath::Min(Board.Score[Side],3)];
}
}
