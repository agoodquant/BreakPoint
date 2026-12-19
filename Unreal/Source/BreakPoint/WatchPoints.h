#pragma once
#include "PointRecorder.h"
#include "PlayFinish.h"

namespace Harbour
{
// A self-contained exhibition. Record a point on demand with the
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
        {"Trading volleys",{1,88,false},4,"Cover the volley on your right."},
        {"Go the distance",FilmCuts[1],22,"Move right. Change the pace."}
    };
    struct LobbyState
    {
        Rally Game;
        Settings Setup;
        int Camera;
        bool Night;
    };
    std::optional<LobbyState> Lobby;
    std::vector<PointRecorder::Frame> Tape;
    PointRecorder Recorder;
    PlayFinish Finish;

    void TakeOver(Session& play)
    {
        auto& view=play.Viewing;
        view.ReturnToPoint();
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
        std::vector<PointRecorder::Frame>().swap(Tape);
        Recorder={};
    }

    void Present(Session& play) const
    {
        const auto& view=play.Viewing;
        const int tick=int(view.Position);
        play.Game=Tape[tick].Match;
        play.Camera=view.Mount();
        if (tick>=view.End || tick==view.Position) return;
        const auto sample=Moment::Blend(Moment(play.Game),Moment(Tape[tick+1].Match),view.Position-tick);
        PointView::Display(play.Game,sample);
    }

    void Load(Session& play,bool& night,int choice)
    {
        if (!Lobby) Lobby.emplace(LobbyState{play.Game,play.Setup,play.Camera,night});
        auto& view=play.Viewing;
        view.ReturnToPoint();
        Finish.Clear();
        view.Stage=PointView::Finish::Watch;
        view.Index=(choice+Count)%Count;
        view.Count=Count;
        view.Position=0;
        view.Paused=false;
        const auto& feature=Points[view.Index];
        view.Name=feature.Name;
        const auto& cut=feature.Cut;
        Recorder.Publish(play,view.Index,cut,Tape);
        play.Lobby=false;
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
    bool Buffered(int index) const {return Recorder.Ready(index);}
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
        if (play.Inspection.Active() && keys.Watch)
            play.Inspection.Close(play.Studio);
        if (play.Inspection.Active() || (keys.ImpactCam && !view.Trying() && !view.Contacts.empty()))
        {
            const auto read=[this](int i)
            {
                const auto& game=Tape[i].Match;
                Moment sample(game);
                if (Tape[i].Sound.Contact)
                    sample.Note={1-game.Receiver,game.LastLead,game.Release.Offset,game.Release.Feedback,
                                 game.LateReturn,game.RisingDrive};
                return sample;
            };
            if (play.Inspection.Active()) return play.InspectStroke(keys,dt,view.End,read);
            const int hit=view.Focus.Active() ? view.Focus.Number-1 : view.FeaturedHit();
            play.ReplaySeek=play.Inspection.Open(play.Studio,play.MotionRig,view.Contacts,view.Contacts[hit],view.End,read);
            return {};
        }
        if (keys.Back && view.Focus.Active() && !keys.Watch)
        {
            view.ReturnToPoint();
            play.ReplaySeek=true;
            Present(play);
            return {};
        }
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
        if (keys.Review || (view.Focus.Active() && keys.NextHit))
        {
            if (view.Focus.Active() && keys.Review) view.ReturnToPoint();
            else if (!view.Contacts.empty())
            {
                const int hit=view.Focus.Active() ? view.Focus.Number%int(view.Contacts.size()) : view.FeaturedHit();
                view.Follow(hit,Tape[view.Contacts[hit]].Match);
            }
            play.ReplaySeek=true;
            Present(play);
            return {};
        }
        if (keys.Camera)
        {
            view.Angle=keys.Track ? (view.Angle==PointView::Rail ? 0 : PointView::Rail)
                                  : (view.Angle+1)%PointView::Angles;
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
                keys.Scrub>=0 ? view.At(keys.Scrub) : std::round(view.Position)+keys.FrameStep;
            view.Position=std::clamp(target,float(view.BeginTick()),float(view.EndTick()));
        }
        else if (!view.Paused)
        {
            if (view.Focus.Active() && view.Position>=view.EndTick())
            {
                view.ReturnToPoint();
                play.ReplaySeek=true;
                Present(play);
                return {};
            }
            if (view.Position>=view.End)
            {
                Load(play,night,view.Index+1);
                return {};
            }
            // At normal playback even the longest recording fits inside the
            // shortest rally. No preparation runs while playing a finish.
            const int next=(view.Index+1)%Count;
            if (dt>0 && !Buffered(next))
            {
                const int ticks=std::clamp(int(std::ceil(std::min(dt,.125f)*8/Session::Step)),1,120);
                Recorder.Prepare(play.MotionRig,next,Points[next].Cut,ticks);
            }
            const int first=int(view.Position)+1;
            const float ticks=std::clamp(dt,0.f,.125f)*view.Rate()/Session::Step;
            view.Position=std::min(float(view.EndTick()),view.Focus.Advance(view.Position,ticks));
            for (int i=first;i<=int(view.Position);++i) Collect(out,Tape[i].Sound);
        }
        Present(play);
        return play.Muted ? Cues{} : out;
    }
};
}
