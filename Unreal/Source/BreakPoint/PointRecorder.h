#pragma once
#include "MatchFootage.h"

namespace Harbour
{
// Prepare the following point in small batches. Only a finished recording
// becomes visible. A manual jump can complete a partial recording on demand.
class PointRecorder
{
public:
    struct Frame
    {
        Rally Match;
        Cues Sound;
    };
    static constexpr int MaxTicks=4800;

private:
    std::optional<Session> Writer;
    std::vector<Frame> Frames;
    std::vector<int> Contacts;
    int Index=-1;
    bool Done=false;

    void Start(const Rig* rig,int index,const MatchCut& cut)
    {
        auto& source=Writer.emplace();
        source.MotionRig=rig;
        source.KeepReplay=false;
        MatchPilot::Select(source,cut.Surface,cut.Variation);
        Controls start;
        start.Accept=true;
        source.Update(start,0);
        source.Game.SettleServe();
        Index=index;
        Done=false;
        Contacts.clear();
        Frames.clear();
        // A long point would otherwise copy thousands of full poses twice.
        Frames.reserve(MaxTicks+1);
        Frames.push_back({source.Game,{}});
    }

public:
    bool Ready(int index) const {return Index==index && Done;}

    void Prepare(const Rig* rig,int index,const MatchCut& cut,int budget)
    {
        if (Index!=index) Start(rig,index,cut);
        auto& source=*Writer;
        for (int i=0;i<budget && !Done;++i)
        {
            const auto keys=MatchPilot::Play(source.Game,cut.Variation);
            const auto cues=source.Update(keys,Session::Step);
            const int tick=int(Frames.size());
            Frames.push_back({source.Game,cues});
            if (cues.Contact) Contacts.push_back(tick);
            Done=tick>=MaxTicks || (source.Game.State==Phase::Point && source.Game.Clock>=1.75f);
        }
    }

    void Publish(Session& play,int index,const MatchCut& cut,std::vector<Frame>& tape)
    {
        Prepare(play.MotionRig,index,cut,MaxTicks);
        play.Setup=Writer->Setup;
        play.Viewing.Contacts.swap(Contacts);
        tape.swap(Frames);
        play.Viewing.End=int(tape.size())-1;
        Writer.reset();
        Index=-1;
        Done=false;
    }
};
}
