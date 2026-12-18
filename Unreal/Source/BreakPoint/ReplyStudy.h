#pragma once
#include "Session.h"

namespace Harbour
{
// Retain only the first exchange, even when the player keeps fighting
// beyond the match replay buffer. The replay clock is relative to each
// racket contact, so a player hitting on the rise stays in sync with a
// defender who waited for the ball.
class ReplyStudy
{
    static constexpr int Lead=90,Follow=72;
    std::vector<Moment> Samples;
    int Hit=-1;
    StrokeStudio Main,Other;
    bool Open=false;

    void Exchange(Session& play)
    {
        std::swap(Main,play.Studio);
        std::swap(Other,play.Partner);
        Open=!Open;
        play.ReplaySeek=true;
    }

public:
    void Reset()
    {
        Samples.clear();
        Hit=-1;
    }
    void Close(Session& play)
    {
        if (!Open) return;
        Exchange(play);
        Main.Close();
        Other.Close();
    }

    bool Record(const ReviewBuffer& tape)
    {
        // All featured incoming balls arrive within two seconds. An attempt
        // which misses completely never creates a comparison.
        while (int(Samples.size())<std::min(tape.Count(),Hit<0 ? 240 : Hit+Follow+1))
        {
            const int tick=int(Samples.size());
            const auto& now=tape.Recorded(tick);
            if (Hit<0 && now.Note.Hitter==0) Hit=tick;
            Samples.push_back(now);
        }
        return Hit>0 && int(Samples.size())>Hit+1;
    }

    template<class Read>
    void Show(Session& play,Read reference)
    {
        const auto& view=play.Viewing;
        if (Open || !view.CanCompare || Hit<=0 || view.StartHit>=int(view.Contacts.size())) return;
        const int original=view.Contacts[view.StartHit];
        const int before=std::min({Lead,Hit,original-view.Contacts[view.StartHit-1]});
        const int after=std::min({Follow,int(Samples.size())-1-Hit,view.End-original});
        if (before<=0 || after<=0) return;
        std::vector<Moment> mine(Samples.begin()+Hit-before,Samples.begin()+Hit+after+1);
        std::vector<Moment> theirs;
        theirs.reserve(mine.size());
        for (int i=original-before;i<=original+after;++i)
        {
            const auto& g=reference(i);
            auto& frame=theirs.emplace_back(g);
            if (i==original) frame.Note={0,g.LastLead,g.Release.Offset,g.Release.Feedback,g.LateReturn,g.RisingDrive};
        }
        // Re-centre the pair together. Differences in reach, court
        // position and weight transfer survive the change of camera.
        const auto& a=mine[before].Players[0];
        const auto& b=theirs[before].Players[0];
        const float z=(a.Z+b.Z)*.5f;
        const Vec offset{-(a.X+b.X)*.5f,0,std::clamp(z,-11.6f,-4.8f)-z};
        Main.LoadReply(std::move(mine),before,offset,play.MotionRig);
        Other.LoadReply(std::move(theirs),before,offset,play.MotionRig);
        Main.Align(Other);
        Exchange(play);
    }

    Cues Update(Session& play,Controls keys,float dt)
    {
        // Reuse the viewer's orbital camera, traces, scrubbing and cues.
        // Changing drills or lineups here would replace the recordings.
        keys.Row=0;
        keys.SwitchPlayer=keys.CompareShot=keys.Studio=keys.Quit=false;
        return play.ViewStroke(keys,dt);
    }
};
}
