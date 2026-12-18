#pragma once
#include "MatchFootage.h"

namespace Harbour
{
// Keep slow motion on an integer clock. Solve each tick exactly once,
// sample between its two poses and emit the sound when the picture
// reaches the physical event. The live input clock stays untouched.
class ShotPlayback
{
    int Elapsed=0;
    std::optional<Moment> Previous;
    Controls Held;
    Cues Pending;

public:
    Moment Picture(const Session& play,const MatchCut& cut) const
    {
        const int phase=Elapsed%cut.Slow;
        const Moment now(play.Game);
        if (!Previous || !phase) return now;
        return Moment::Blend(*Previous,now,float(phase)/cut.Slow);
    }

    bool Finished(const MatchCut& cut,const MatchCut::Range& window) const
    {
        return Elapsed>=(window.LastTick-window.FirstTick)*cut.Slow;
    }

    Cues Advance(Session& play,const MatchCut& cut,const MatchCut::Range& window,
                 int& solved,Controls& keys)
    {
        if (Finished(cut,window)) return {};
        if (Elapsed%cut.Slow==0)
        {
            Previous.emplace(play.Game);
            Held=MatchPilot::Play(play.Game,cut.Variation);
            Pending=play.Update(Held,Session::Step);
            ++solved;
        }
        ++Elapsed;
        if (Elapsed%cut.Slow!=0) return {};
        keys=Held;
        return Pending;
    }
};
}
