#pragma once
#include "ReplyStudy.h"

namespace Harbour
{
// Fork only the incoming ball and the two players' match state. The
// player's profile, tournament, replay and random streams remain separate.
// All movement, shot timing, scoring, sound and CPU decisions go through
// Session::Update. No pilot drives the near player after the handoff.
class PlayFinish
{
    using Stage=PointView::Finish;
    std::optional<Session> Attempt;

public:
    ReplyStudy Study;
    void Clear() {Attempt.reset();Study.Reset();}

    void Arm(Session& play,const Rally& incoming)
    {
        auto& view=play.Viewing;
        const bool retry=view.Trying();
        view.Stage=Stage::Ready;
        view.StartHit=incoming.Hits;
        view.FirstSpeed=view.EndTime=0;
        view.Blocked=view.CanCompare=false;
        Study.Reset();
        view.Hidden=false;
        if (!retry) play.Camera=view.Angle<3 ? view.Angle : 0;
        auto& match=Attempt.emplace();
        match.Game=incoming;
        match.History.Record(incoming);
        match.Setup=play.Setup;
        match.MotionRig=play.MotionRig;
        match.Lobby=false;
        play.Game=incoming;
        play.ReplaySeek=true;
    }

    Cues Update(Session& play,const Controls& keys,float dt)
    {
        auto& view=play.Viewing;
        if (!Attempt) return {};
        if (keys.Camera)
        {
            play.Camera=(play.Camera+1)%3;
            play.ReplaySeek=true;
        }
        if (view.Stage==Stage::Ready)
        {
            const bool moving=std::abs(keys.Horizontal)>.1f || std::abs(keys.Forward)>.1f;
            if (!moving && !keys.Any() && !keys.Pause && !keys.Accept) return {};
            view.Stage=Stage::Playing;
            ++view.Attempts;
        }
        else if (view.Stage==Stage::Pause)
        {
            if (keys.Pause || keys.Accept) view.Stage=Stage::Playing;
            return {};
        }
        else if (view.Live() && keys.Pause)
        {
            view.Stage=Stage::Pause;
            view.Hidden=false;
            return {};
        }
        if (view.DisplaySpeed()==0) return {};
        // Only the athlete's controls enter the isolated match. For
        // example, a replay key cannot put the inner session in replay.
        Controls input;
        if (view.Live()) static_cast<ShotButtons&>(input)=static_cast<const ShotButtons&>(keys);
        auto sound=Attempt->Update(input,dt);
        play.Game=Attempt->Game;
        const auto& g=play.Game;
        if (view.Live()) view.CanCompare=Study.Record(Attempt->History) && view.StartHit<int(view.Contacts.size());
        if (view.FirstSpeed==0 && g.Hits>view.StartHit)
        {
            view.FirstSpeed=g.LastSpeed;
            view.Blocked=g.LateReturn;
        }
        if (g.State==Phase::Point || g.State==Phase::Finished)
        {
            if (view.Stage!=Stage::Result)
            {
                view.Hidden=false;
                if (g.LastWinner==0) view.WonMask|=1<<view.Index;
            }
            view.Stage=Stage::Result;
            view.EndTime=g.Clock;
        }
        return play.Muted ? Cues{} : sound;
    }
};
}
