#pragma once
#include "MatchFootage.h"
#include "PlayFinish.h"

namespace Harbour
{
// A self-contained exhibition. Record a short point on demand with the
// ordinary controller, at the same 120 Hz as a match. Only the displayed
// game and camera are swapped in. No audience input enters a live match.
class WatchPoints
{
    struct Feature
    {
        const char* Name;
        MatchCut Cut;
        int Handoff;
        const char* Hint;
    };
    static constexpr Feature Points[]={
        {"Chase and counter",PressureCuts[0],8,"Run right before you coil."},
        {"Closing the net",PressureCuts[7],4,"Close diagonally to your left."},
        {"Clay court angles",PressureCuts[4],4,"Move right to cut off the slice."},
        {"Backhand on the run",{2,130,false},4,"Sprint left for the low ball."},
        {"From volley to smash",FilmCuts[0],6,"Chase left. Pass the net player."},
        {"Trading volleys",{1,88,false},4,"Cover the volley on your right."}
    };
    struct Frame
    {
        Rally Match;
        Cues Sound;
    };
    struct LobbyState
    {
        Rally Game;
        Settings Setup;
        int Camera;
        bool Night;
    };
    std::optional<LobbyState> Lobby;
    std::vector<Frame> Tape;
    PlayFinish Finish;

    void TakeOver(Session& play)
    {
        auto& view=play.Viewing;
        const auto& feature=Points[view.Index];
        const int n=feature.Handoff;
        if (n<=0 || n>int(view.Contacts.size())) return;
        const auto& situation=Tape[view.Contacts[n-1]].Match;
        if (situation.State!=Phase::InPlay || situation.Receiver!=0) return;
        view.Hint=feature.Hint;
        Finish.Arm(play,situation);
    }

    void Leave(Session& play,bool& night)
    {
        if (!Lobby) return;
        play.Game=Lobby->Game;
        play.Setup=Lobby->Setup;
        play.Camera=Lobby->Camera;
        night=Lobby->Night;
        play.Viewing={};
        play.ReplaySeek=true;
        play.Lobby=true;
        Finish.Clear();
        Lobby.reset();
        std::vector<Frame>().swap(Tape);
    }

    void Present(Session& play) const
    {
        const auto& view=play.Viewing;
        const int tick=int(view.Position);
        play.Game=Tape[tick].Match;
        play.Camera=view.Angle%3;
        if (tick>=view.End || tick==view.Position || Tape[tick+1].Sound.Contact) return;
        const auto sample=Moment::Blend(Moment(play.Game),Moment(Tape[tick+1].Match),view.Position-tick);
        for (int i:{0,1}) play.Game.Players[i]=sample.Players[i];
        play.Game.Response=sample.Response;
        play.Game.ball=sample.Ball;
        play.Game.Pulse.Attention=sample.Attention;
    }

    void Load(Session& play,bool& night,int choice)
    {
        if (!Lobby) Lobby.emplace(LobbyState{play.Game,play.Setup,play.Camera,night});
        auto& view=play.Viewing;
        Finish.Clear();
        view.Stage=PointView::Finish::Watch;
        view.Index=(choice+Count)%Count;
        view.Count=Count;
        view.Position=0;
        view.Paused=false;
        view.Contacts.clear();
        const auto& feature=Points[view.Index];
        view.Name=feature.Name;
        const auto& cut=feature.Cut;
        Session source;
        source.MotionRig=play.MotionRig;
        MatchPilot::Select(source,cut.Surface,cut.Variation);
        Controls start;
        start.Accept=true;
        source.Update(start,0);
        Tape.clear();
        Tape.reserve(2000);
        Tape.push_back({source.Game,{}});
        for (int i=1;i<=4800;++i)
        {
            const auto keys=MatchPilot::Play(source.Game,cut.Variation);
            const auto cues=source.Update(keys,Session::Step);
            Tape.push_back({source.Game,cues});
            if (cues.Contact) view.Contacts.push_back(i);
            if (source.Game.State==Phase::Point && source.Game.Clock>=1.75f) break;
        }
        view.End=int(Tape.size())-1;
        play.Lobby=false;
        play.Setup=source.Setup;
        night=cut.Night;
        play.ReplaySeek=true;
        Present(play);
    }

    // At low frame rates a landing and an impact can share a render
    // frame. Keep both cues while never emitting events on a seek.
    static void Collect(Cues& to,const Cues& from)
    {
        to.Point|=from.Point;
        to.Fault|=from.Fault;
        to.Net|=from.Net;
        to.CaughtNet|=from.CaughtNet;
        if (from.Contact)
        {
            to.Contact=true;
            to.Speed=from.Speed;
            to.Surprise=from.Surprise;
        }
        if (from.Rebound)
        {
            to.Rebound=true;
            to.BounceX=from.BounceX;
            to.BounceZ=from.BounceZ;
            to.BounceForce=from.BounceForce;
        }
        for (int i:{0,1})
        {
            to.StepOn[i]|=from.StepOn[i];
            to.Split[i]|=from.Split[i];
            to.Slide[i]|=from.Slide[i];
            to.Sweep[i]|=from.Sweep[i];
        }
    }

public:
    static constexpr int Count=int(sizeof(Points)/sizeof(Points[0]));
    static bool Handles(const Session& play,const Controls& keys)
    {
        if (play.Viewing.Active()) return true;
        return keys.Watch && play.Lobby && !play.Options.Shown && !play.Help && !play.Selection.Open() &&
               !play.Studio.Active() && !play.ShowingDraw() && !play.ConfirmExit;
    }

    Cues Update(Session& play,const Controls& keys,float dt,bool& night)
    {
        auto& view=play.Viewing;
        if (!view.Active())
        {
            Load(play,night,0);
            return {};
        }
        play.ReplaySeek=false;
        if (keys.Watch || (keys.Back && !view.Trying()))
        {
            Finish.Study.Close(play);
            Leave(play,night);
            return {};
        }
        if (play.Studio.Active())
        {
            if (keys.Back || keys.CompareShot || keys.Review || keys.Restart)
            {
                Finish.Study.Close(play);
                if (keys.Review || keys.Restart) TakeOver(play);
                return {};
            }
            return Finish.Study.Update(play,keys,dt);
        }
        if (view.Stage==PointView::Finish::Result && keys.CompareShot && view.CanCompare)
        {
            view.Hidden=false;
            Finish.Study.Show(play,[this](int tick)->const Rally& {return Tape[tick].Match;});
            return {};
        }
        if (keys.Sound) play.Muted=!play.Muted;
        if (keys.Panels) view.Hidden=!view.Hidden;
        if (view.Trying())
        {
            if (keys.Back)
            {
                Finish.Clear();
                view.Stage=PointView::Finish::Watch;
                view.Paused=true;
                view.Hidden=false;
                play.ReplaySeek=true;
                Present(play);
                return {};
            }
            if (keys.NextHit && (view.Stage==PointView::Finish::Result || view.Stage==PointView::Finish::Pause))
            {
                Load(play,night,view.NextFinish());
                TakeOver(play);
                return {};
            }
            if (keys.Restart || keys.Review || (keys.Accept && view.Stage==PointView::Finish::Result))
            {
                TakeOver(play);
                return {};
            }
            return Finish.Update(play,keys,dt);
        }
        if (keys.Accept)
        {
            TakeOver(play);
            return {};
        }
        if (keys.Row)
        {
            Load(play,night,view.Index+(keys.Row>0 ? 1 : -1));
            return {};
        }
        if (keys.Camera)
        {
            view.Angle=(view.Angle+1)%5;
            view.Lens={};
            play.ReplaySeek=true;
        }
        if (keys.ResetLens) {view.Lens={};play.ReplaySeek=true;}
        if (view.Subject()>=0) view.Lens.Move(keys.Orbit,keys.Tilt,keys.Zoom);
        if (keys.PlaybackRate) view.Speed=(view.Speed+1)%4;
        if (keys.Pause) view.Paused=!view.Paused;
        Cues out;
        if (keys.NextHit || keys.Scrub>=0 || keys.FrameStep)
        {
            view.Paused=true;
            play.ReplaySeek=true;
            const float target=keys.NextHit ? float(view.Next()) :
                keys.Scrub>=0 ? keys.Scrub*view.End : std::round(view.Position)+keys.FrameStep;
            view.Position=std::clamp(target,0.f,float(view.End));
        }
        else if (!view.Paused)
        {
            if (view.Position>=view.End)
            {
                Load(play,night,view.Index+1);
                return {};
            }
            const int first=int(view.Position)+1;
            view.Position=std::min(float(view.End),view.Position+std::clamp(dt,0.f,.125f)*view.Rate()/Session::Step);
            for (int i=first;i<=int(view.Position);++i) Collect(out,Tape[i].Sound);
        }
        Present(play);
        return play.Muted ? Cues{} : out;
    }
};
}
