#pragma once
#include <algorithm>

namespace Harbour
{
struct MatchStats
{
    int Points[2]{},Aces[2]{},Winners[2]{},Errors[2]{},Doubles[2]{};
    int FirstAttempts[2]{},FirstIn[2]{},SecondIn[2]{},ServePointsWon[2]{};
    int BreakOpportunities[2]{},Breaks[2]{},NetApproaches[2]{},NetPoints[2]{};
    int Best{};
    float FastestServe[2]{};
};

// Tennis scoring lives independently of trajectories, replays and input.
// Numbering the server relative to the start of each set also handles the
// receiver starting the next set after a 7-6 tiebreak.
struct Scoreboard : MatchStats
{
    int Score[2]{}, Games[2]{}, Sets[2]{}, Completed[3][2]{};
    int Target=7, SetsNeeded=1, FirstServer=0;
    bool ShortSet=false, StandardSet=false;
    bool SetPlay() const { return ShortSet || StandardSet; }
    bool Breaker() const
    {
        const int at=ShortSet ? 2 : 6;
        return SetPlay() && Games[0]==at && Games[1]==at;
    }
    bool RegularGame() const { return SetPlay() && !Breaker(); }
    int ServerForPoint() const
    {
        return FirstServer^(RegularGame() ? (Games[0]+Games[1])&1 : ((Score[0]+Score[1]+1)/2)&1);
    }
    bool GamePoint(int i) const
    {
        return Score[i]+1>=(RegularGame()?4:Target) && Score[i]>Score[1-i];
    }
    bool SetPoint(int i) const
    {
        return GamePoint(i) && (!SetPlay() || Breaker() || (ShortSet ? Games[i]==2 :
            Games[i]>=5 && Games[i]>Games[1-i]));
    }
    bool MatchPoint(int i) const { return SetPoint(i) && Sets[i]+1>=SetsNeeded; }

    bool Award(int winner)
    {
        const bool game=GamePoint(winner),set=SetPoint(winner);
        const int nextStarter=FirstServer^((Games[0]+Games[1]+1)&1);
        ++Points[winner];
        ++Score[winner];
        if (!game) return false;
        if (!SetPlay()) return true;
        ++Games[winner];
        if (set)
        {
            const int stage=Sets[0]+Sets[1];
            for (int i=0;i<2;++i) Completed[stage][i]=Games[i];
            if (++Sets[winner]>=SetsNeeded) return true;
            Games[0]=Games[1]=0;
            FirstServer=nextStarter;
        }
        Score[0]=Score[1]=0;
        return false;
    }
};
}
