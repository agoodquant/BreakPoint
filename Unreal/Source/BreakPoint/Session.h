#pragma once
#include "CupCheckpoint.h"
#include "PlayerSelection.h"
#include "PointHighlight.h"
#include "PointInspection.h"
#include "PointView.h"
#include "ReplayStroke.h"
#include "Preferences.h"
#include "BodyPose.h"
#include "ImpactTransfer.h"
#include "Footfall.h"
#include "MatchClock.h"
#include "MatchTV.h"
#include <array>
#include <vector>
#include <optional>

namespace Harbour
{
struct ShotButtons
{
    float Horizontal{},Forward{};
    bool Flat{},Spin{},Drop{},Lob{},Slice{};
    bool Any() const {return Flat || Spin || Drop || Lob || Slice;}
    bool Serving(const Rally& game,int who=0) const
    {
        return !game.FromPartner() && game.Server==who && (game.State==Phase::Ready || game.State==Phase::Toss);
    }
    bool Held(const Rally& game,int who=0) const { return Flat || Spin || Slice || (!Serving(game,who) && (Drop || Lob)); }
    Stroke Select(const Rally& game,int who=0) const
    {
        const bool serve=Serving(game,who);
        // Near keyboard uses J + I. Player two keeps 2 + 4.
        if (serve && Spin && (who==0 ? Slice : Lob)) return Stroke::KickSlice;
        if (Spin) return Stroke::Topspin;
        if (Slice) return Stroke::Slice;
        if (Lob && !serve) return Stroke::Lob;
        if (Drop && !serve) return Stroke::Drop;
        return Stroke::Drive;
    }
};

struct Controls : ShotButtons
{
    ShotButtons Second;
    int Row{},Adjust{};
    bool Lighting{},Fullscreen{},Quit{},Stats{},Restart{};
    bool Accept{},Pause{},Review{},NextHit{},Camera{},Back{},Help{},Sound{},Track{};
    bool PlaybackRate{},NextBounce{},ResetLens{},PlayerCam{},Framing{},HandCam{};
    float Scrub=-1.f,Orbit{},Tilt{},Zoom{};
    int FrameStep{};
    bool Configure{},Defaults{},Preset30{},Draw{},ResumeCup{},ShotMap{};
    int OptionIndex=-1,Tile=-1,Slot=-1;
    bool Roster{},SwitchPlayer{},CompareShot{},Studio{},Trace{},Panels{},Watch{},Broadcast{},Solana{},ImpactCam{};
};

struct Cues
{
    bool Contact{}, Rebound{}, Point{}, Squeak{}, Net{}, Fault{};
    bool ReplayHit{}, ReplayBounce{};
    float Speed{},BounceForce{},BounceX{},BounceZ{};
    bool CaughtNet{},StepOn[2]{},Slide[2]{},Sweep[2]{},Split[2]{};
    float Surprise{};
    bool ImpactPulse{};
    int ReplayFrame=-1;

    // Only live play can drive a pad. Sound and vibration have separate
    // controls, even when the master audio switch is off.
    Cues LiveOutput(bool muted) const
    {
        Cues result=muted ? Cues{} : *this;
        result.ImpactPulse=Contact;
        return result;
    }
};

enum class CupPage { Hidden, New, Resume, Overview };

class Session
{
    MatchClock clock;
    std::optional<Moment> previousMoment;
    Footfall shoes[2]{};
    float lastSweep[2]{};
    // Keep the two sets of shot buttons independent on a shared keyboard.
    std::array<bool,2> waitForRelease{};
    int seed=391;
    struct LobbyState
    {
        Settings Setup;
        int Camera,Seed;
    };
    std::optional<LobbyState> beforeFinal;
    void StartSolana()
    {
        beforeFinal=LobbyState{Setup,Camera,seed};
        // The draw repeats on entry. The finalists choose their own
        // shots and use the normal ball and movement simulation.
        Setup.Options={0,7,1,3,2,int(Event::Exhibition)};
        Camera=0;
        seed=13541;
    }
    void RestoreLobby()
    {
        if (!beforeFinal) return;
        Setup=beforeFinal->Setup;
        Camera=beforeFinal->Camera;
        seed=beforeFinal->Seed;
        beforeFinal.reset();
    }
    void Reset(bool advance=false,bool watch=false)
    {
        if (!advance) Cup.Enter(Setup.Options[Settings::Style],Setup.Options[Settings::Rival],seed);
        Setup.Apply(Game,Setup.IsCup()?Cup.Opponent():-1,seed);
        Game.ClayFinal=InFinal();
        TV.Begin(Game,watch && CanBroadcast());
        Intro=-1;
        Bracket=CupPage::Hidden;
        ReplaceCup=false;
        Stats=false;
        CourtOnly=false;
        Mapping=false;
        Filter=ShotFilter::All;
        ConfirmExit=false;
        clock.Reset();
        previousMoment.reset();
        shoes[0]=shoes[1]={};
        lastSweep[0]=lastSweep[1]=0;
        History.Clear();
        PlayerCam=false;
        Analysis.Close();
        Highlight={};
        Paused=false;
        Help=false;
        waitForRelease={};
    }
public:
    // The optional rig is owned by the court. Headless rules simulations
    // need no visual data. Replays carry the resulting directions by value.
    const Rig* MotionRig=nullptr;
    static constexpr float Step=MatchClock::Step;
    static constexpr float VenueSeconds=2.34f,PlayerSeconds=1.42f;
    static constexpr float IntroSeconds=VenueSeconds+2*PlayerSeconds;
    float Intro=-1;
    bool Openings=false;
    bool Introducing() const {return Intro>=0;}
    int IntroShot() const
    {
        return Intro<0 ? -1 : Intro<VenueSeconds ? 0 : Intro<VenueSeconds+PlayerSeconds ? 1 : 2;
    }
    Settings Setup;
    MatchTV TV;
    bool InFinal() const {return beforeFinal.has_value();}
    const Settings& SavedSetup() const {return InFinal()?beforeFinal->Setup:Setup;}
    int SavedCamera() const {return InFinal()?beforeFinal->Camera:Camera;}
    bool MainFeed() const
    {
        return TV.Active() && !TV.Playing() && Game.Surface==1 && Camera==0 &&
               !Paused && !History.Active() && Game.State!=Phase::Finished;
    }
    bool CanBroadcast() const {return Setup.ModeSelected()==Event::Exhibition;}
    bool Walking() const {return Game.ReturnWalk.Enabled && Game.BetweenServes() && !History.Active();}
    PlayerSelection Selection;
    StrokeStudio Studio,Partner;
    PointInspection Inspection;
    PointView Viewing;
    enum class Comparison { Solo, Players, Shots };
    bool Comparing() const {return Studio.Active() && Partner.Active();}
    Comparison Mode() const
    {
        if (!Comparing()) return Comparison::Solo;
        return Studio.Index==Partner.Index ? Comparison::Players : Comparison::Shots;
    }
    Preferences Options;
    bool PointerBar=true;
    bool CourtOnly=false;
    bool Unobstructed() const
    {
        return CourtOnly && !Lobby && !Paused && !Help && !Stats && !ConfirmExit &&
            !Options.Shown && !ShowingDraw() && !Introducing() && !History.Active() &&
            !Viewing.Active() && !Highlight.Active() && Game.State!=Phase::Finished;
    }
    bool QuietFinal() const
    {
        return InFinal() && !PointerBar && Options[Preferences::Details]!=1;
    }
    bool PlayBar() const
    {
        return Options[Preferences::Details]==1 || (Options[Preferences::Details]==0 &&
               (PointerBar || (!MainFeed() && Game.State!=Phase::InPlay)));
    }
    HarbourCup Cup;
    CupPage Bracket=CupPage::Hidden;
    CupCheckpoint SavedCup;
    bool ReplaceCup=false,SaveError=false;
    int CupRevision=0;
    bool ShowingDraw() const { return Bracket!=CupPage::Hidden; }
    bool HasSavedCup() const { return SavedCup.Available; }
    bool Resuming() const { return Bracket==CupPage::Resume; }
    const HarbourCup& ShownCup() const { return Resuming() ? SavedCup.Draw : Cup; }
    void WriteCheckpoint()
    {
        SavedCup.Capture(Setup,Cup,Game,seed);
        ++CupRevision;
        ++Revision;
    }
    void BeginRound(bool resume)
    {
        if (resume)
        {
            Setup=SavedCup.Setup;
            Cup=SavedCup.Draw;
            seed=SavedCup.Seed;
            Reset(true);
            SavedCup.Restore(Game);
        }
        else
        {
            Reset();
            WriteCheckpoint();
        }
        Lobby=false;
        waitForRelease.fill(true);
        if (Openings && Options[Preferences::Introductions] && !Game.Points[0] && !Game.Points[1]) Intro=0;
    }
    void ViewDraw(const Controls& keys)
    {
        if (keys.Back || keys.Draw)
        {
            if (ReplaceCup) ReplaceCup=false;
            else Bracket=CupPage::Hidden;
            return;
        }
        if (!keys.Accept && !keys.ResumeCup) return;
        if (Bracket==CupPage::New)
        {
            if (SavedCup.Available && !ReplaceCup) { ReplaceCup=true; return; }
            BeginRound(false);
        }
        else if (Bracket==CupPage::Resume || (NextRound() && !Paused))
            BeginRound(true);
        else
        {
            Bracket=CupPage::Hidden;
            if (Paused) Paused=false;
        }
    }
    bool Stats{},ConfirmExit{},ExitRequested{},Mapping{};
    ShotFilter Filter=ShotFilter::All;
    int Matches{},Wins{},Titles{},BestRally{};
    std::array<int,PracticeSession::Count> BestDrills{};
    int Revision{};
    void Load(int value) {seed=std::clamp(value,1,100000000); Setup.Validate(); Reset();}
    bool NextRound() const {return Setup.IsCup() && Game.State==Phase::Finished && Game.LastWinner==0 && Cup.Round<3;}
    void RecordFinish()
    {
        if (TV.Active()) return;
        if (Game.InPractice())
        {
            auto& best=BestDrills[Setup.Options[Settings::Format]];
            best=std::max(best,Game.Goals);
        }
        else
        {
            if (!Game.Local)
            {
                ++Matches;
                if (Game.LastWinner==0) ++Wins;
                BestRally=std::max(BestRally,Game.Best);
            }
            if (Setup.IsCup())
            {
                ++CupRevision;
                Cup.MatchCompleted(Game,seed);
                if (NextRound())
                {
                    Rally next;
                    const int following=HarbourCup::NextSeed(seed);
                    Setup.Apply(next,Cup.Opponent(),following);
                    SavedCup.Capture(Setup,Cup,next,following);
                }
                else SavedCup={};
                if (Cup.Champion()==Game.Players[0].Identity) ++Titles;
            }
        }
        ++Revision;
    }
    Rally Game;
    ReviewBuffer History;
    // A point recorder already keeps the entire rally, including audio.
    // Do not build a second manual replay inside that simulation.
    bool KeepReplay=true;
    ReplayStroke Analysis;
    bool AutoReplays=false;
    PointHighlight Highlight;
    // Keep the live ball on screen through the call. On the main
    // broadcast, use the walk back to the line for a short reaction.
    // A scheduled replay gets the whole lead-in, never a flash of a face.
    int ReactionSide() const
    {
        if (!AutoReplays || !HasCourtside || Camera!=0 || !Options[Preferences::Highlights] ||
            Lobby || Viewing.Active() || Studio.Active() || History.Active() || Highlight.Pending() ||
            Game.State!=Phase::Point || Game.InPractice()) return -1;
        if (Game.Clock<(Game.Fault ? .92f : .69f)) return -1;
        if (Walking() && Game.Clock>=2.1f) return -1;
        return Game.Fault ? 1-Game.LastWinner : Game.LastWinner;
    }
    bool PlayerCam=false;
    bool AtPlayer() const
    {
        return History.Active() && !History.LineView() && !Studio.Active() &&
            (Highlight.Active() ? Highlight.AtPlayer() : PlayerCam);
    }
    int PlayerContact() const
    {
        return Highlight.Active() ? Highlight.ContactTick() : History.NearestStroke();
    }
    int CameraPlayer() const
    {
        if (Inspection.Active()) return Studio.Subject;
        if (Viewing.Active()) return Viewing.Subject();
        if (History.LineView()) return -1;
        if (Highlight.Active()) return Highlight.Subject;
        if (AtPlayer())
        {
            const int contact=PlayerContact();
            if (contact>=0) return History.Recorded(contact).Note.Hitter;
        }
        if (History.Active() && Analysis.Active() && Courtside) return Analysis.Hitter;
        if (const int side=ReactionSide();side>=0) return side;
        return Courtside ? History.CameraPlayer() : -1;
    }
    float DisplaySpeed() const
    {
        if (Studio.Active()) return Studio.Paused ? 0.f : Studio.Rate();
        if (Viewing.Active()) return Viewing.DisplaySpeed();
        if (History.Frozen()) return 0;
        if (Highlight.Active()) return Highlight.Rate();
        return History.Active()?History.Rate():1.f;
    }
    bool Lobby=true, Paused=false, Help=false, Muted=false;
    bool HasCourtside=false, Courtside=true, ReplaySeek=false;
    int Camera=0;
    void SwitchMount(const Controls& keys)
    {
        Camera=keys.Track ? (Camera==BaselineLens::Tracking ? 0 : BaselineLens::Tracking)
                          : (Camera+1)%BaselineLens::Count;
        ReplaySeek=true;
    }
    Moment Picture() const
    {
        if (Studio.Active()) return Studio.Picture();
        if (History.Active()) return History.Read(Game);
        const Moment now(Game);
        if (Viewing.Active() || !previousMoment || Lobby || Introducing() || clock.Blend()>=1) return now;
        return Moment::Blend(*previousMoment,now,clock.Blend());
    }

    // Keep the draft roster intact, including which side of the
    // matchup was being inspected when the viewer opened.
    void LoadStroke(int index,Comparison mode=Comparison::Solo)
    {
        const int active=Selection.Open()?Selection.Slot:int(Setup.Cursor==Settings::Rival);
        const int first=Game.Players[active].Identity,second=Game.Players[1-active].Identity;
        const bool variants=mode==Comparison::Shots;
        const int companion=mode==Comparison::Solo ? -1 : variants ?
            StrokeStudio::Alternative(index) : StrokeStudio::Wrap(index);
        Studio.Prepare(first,second,Game.Surface,index,MotionRig,companion);
        if (companion>=0)
        {
            Partner.Prepare(variants?first:second,variants?second:first,Game.Surface,companion,MotionRig,Studio.Index);
            Studio.Align(Partner);
        }
        else Partner.Close();
        ReplaySeek=true;
    }

    Cues ViewStroke(const Controls& keys,float delta)
    {
        if (!Studio.Active())
        {
            LoadStroke(Studio.Index);
            return {};
        }
        if (keys.Panels || (keys.Back && Studio.Hidden))
        {
            Studio.Hidden=!Studio.Hidden;
            return {};
        }
        if (keys.Back || keys.Studio || keys.Quit)
        {
            Studio.Close();
            Partner.Close();
            ReplaySeek=true;
            return {};
        }
        if (keys.Sound) Muted=!Muted;
        if (keys.SwitchPlayer || keys.CompareShot)
        {
            // Stay at the same moment relative to contact even if the two
            // players begin their toss at different times.
            const float offset=Studio.Position()-Studio.Impact;
            const bool stopped=Studio.Paused;
            const auto target=keys.CompareShot ? Comparison::Shots : Comparison::Players;
            LoadStroke(Studio.Index,Mode()==target ? Comparison::Solo : target);
            Studio.Clock=std::clamp(Studio.Impact+offset,0.f,float(Studio.End()));
            Partner.Clock=Studio.Clock;
            Studio.Paused=stopped;
            return {};
        }
        if (keys.Row)
        {
            const StrokeStudio::PlayerCut cut(Studio);
            LoadStroke(Studio.Index+keys.Row,Mode());
            cut.Apply(Studio);
            return {};
        }
        if (keys.ImpactCam && !Comparing())
        {
            Studio.ToggleDirector();
            ReplaySeek=true;
            return {};
        }
        if (keys.PlayerCam && !Comparing() && Studio.Measured())
        {
            Studio.TogglePlayer();
            ReplaySeek=true;
            return {};
        }
        if (keys.Trace)
        {
            if (Studio.PlayerCam) {Studio.TogglePlayer();ReplaySeek=true;}
            Studio.Trace=!Studio.Trace;
        }
        if (keys.Camera) {Studio.Angle();ReplaySeek=true;}
        if (keys.ResetLens) {Studio.Lens={};ReplaySeek=true;}
        else if (keys.HandCam && Studio.PlayerCam) {Studio.Lens.SwitchHands();ReplaySeek=true;}
        else if (keys.Framing && Studio.PlayerCam) {Studio.Lens.SwitchFraming();ReplaySeek=true;}
        Studio.Lens.Move(keys.Orbit,keys.Tilt,keys.Zoom);
        if (keys.PlaybackRate)
        {
            int& speed=Studio.Director.Enabled ? Studio.Director.Speed : Studio.SpeedIndex;
            speed=(speed+1)%4;
        }
        if (keys.Accept || keys.Pause) Studio.Paused=!Studio.Paused;
        if (keys.NextHit || keys.FrameStep || keys.Adjust || keys.Scrub>=0)
        {
            if (keys.NextHit) Studio.Contact();
            else if (keys.Scrub>=0) Studio.Scrub(keys.Scrub);
            else Studio.StepBy(keys.FrameStep ? keys.FrameStep : keys.Adjust);
            Partner.Clock=Studio.Clock;
            ReplaySeek=true;
            return {};
        }
        const float before=Studio.Clock;
        const int angle=Studio.Director.Cut(Studio.Seconds());
        const bool restarted=Studio.Advance(delta);
        Partner.Clock=Studio.Clock;
        ReplaySeek|=restarted || angle!=Studio.Director.Cut(Studio.Seconds());
        Cues cues;
        if (!restarted)
        {
            cues.ReplayHit=before<Studio.Impact && Studio.Clock>=Studio.Impact;
            cues.ReplayBounce=before<Studio.Bounce && Studio.Clock>=Studio.Bounce;
            // Play the pass of the racket once on the approach. Use
            // screen seconds on a ramped shot so it leads the impact
            // at every playback speed. Seeking stays silent.
            const auto& p=Studio.Reply().Players[Studio.Subject];
            if (!p.Volley && p.Swing!=Stroke::Drop)
            {
                const float sweep=Studio.Director.Enabled ?
                    Studio.AtScreenTime(-.161*Studio.Director.Playback()) :
                    Studio.Impact-.142f*Studio.Hz*Studio.Rate();
                cues.Sweep[Studio.Subject]=before<sweep && Studio.Clock>=sweep;
            }
        }
        return cues;
    }

    template<class Read>
    Cues InspectStroke(Controls keys,float delta,int end,Read read)
    {
        if (keys.ImpactCam || keys.Review || keys.Studio || keys.Quit || (keys.Back && !Studio.Hidden))
        {
            Inspection.Close(Studio);
            ReplaySeek=true;
            return {};
        }
        if (keys.Row)
        {
            Inspection.Choose(Studio,*MotionRig,Inspection.Number()-1+keys.Row,end,read);
            ReplaySeek=true;
            return {};
        }
        keys.CompareShot=keys.SwitchPlayer=false;
        return ViewStroke(keys,delta);
    }

    Cues Update(const Controls& keys,float delta)
    {
        Cues cues;
        ReplaySeek=false;
        if (History.Active() && !Help && (Inspection.Active() || keys.ImpactCam))
        {
            const auto read=[this](int i)->const Moment& {return History.Recorded(i);};
            const int end=History.Count()-1;
            if (Inspection.Active()) return InspectStroke(keys,delta,end,read);
            std::vector<int> hits;
            for (int i=0;i<=end;++i) if (read(i).Note.Hitter>=0) hits.push_back(i);
            const int tick=PlayerContact();
            ReplaySeek=Inspection.Open(Studio,MotionRig,std::move(hits),tick,end,read);
            return cues;
        }
        if (!History.Active() && Analysis.Active()) Analysis.Close();
        if (ConfirmExit)
        {
            if (keys.Accept) ExitRequested=true;
            else if (keys.Back || keys.Quit) ConfirmExit=false;
            return cues;
        }
        if (ShowingDraw()) { ViewDraw(keys); return cues; }
        if (Options.Shown)
        {
            if (keys.Back || keys.Configure || keys.Accept) Options.Shown=false;
            else if (keys.Defaults) Options.Reset();
            else if (keys.Preset30) Options.Toggle30FPS();
            else Options.Change(keys.Row,keys.Adjust,keys.OptionIndex);
            if (keys.Sound) Muted=!Muted;
            return cues;
        }
        if (Lobby && !Help && (Studio.Active() || keys.Studio)) return ViewStroke(keys,delta);
        if (Lobby && !Help && (Selection.Open() || keys.Roster))
        {
            if (!Selection.Open()) Selection.Begin(Setup,keys.Slot);
            else if (keys.Back || keys.Roster || keys.Accept)
            {
                if (keys.Accept && !keys.Back) Selection.Commit(Setup);
                Selection.Slot=-1;
                Reset();
                return cues;
            }
            else Selection.Move(keys.Adjust,keys.Row,keys.Tile,
                keys.SwitchPlayer ? 1-Selection.Slot : keys.Slot);
            Selection.Preview(Game);
            return cues;
        }
        if (keys.Configure && !Help && !Stats && !Introducing() && !History.Active())
        {
            Options.Shown=true;
            return cues;
        }
        if (keys.Quit || (Lobby && keys.Back && !Help))
        {
            ConfirmExit=true;
            return cues;
        }
        if (Stats)
        {
            if (keys.Back || keys.Stats || keys.Accept) Stats=Mapping=false;
            else if (keys.ShotMap) Mapping=!Mapping;
            else if (Mapping && keys.Adjust)
            {
                const int count=int(ShotFilter::Count);
                Filter=ShotFilter((int(Filter)+count+keys.Adjust%count)%count);
            }
            return cues;
        }
        if (!Help && !History.Active() && !Introducing())
        {
            if (keys.ResumeCup && Lobby && HasSavedCup())
            {
                Bracket=CupPage::Resume;
                return cues;
            }
            if (keys.Draw && Setup.IsCup() && (Lobby || Paused || Game.State==Phase::Finished))
            {
                if (Lobby) Reset();
                Bracket=Lobby ? CupPage::New : CupPage::Overview;
                return cues;
            }
        }
        if ((keys.Stats || keys.ShotMap) && !Lobby && !Help && !Introducing() && !History.Active())
        {
            Stats=true;
            Mapping=keys.ShotMap;
            return cues;
        }
        if (keys.Sound) Muted=!Muted;
        if (Highlight.Active() && !Help)
        {
            if (keys.Accept || keys.Back || keys.Pause)
            {
                Highlight.End(History);
                ReplaySeek=true;
                return cues;
            }
            if (keys.Review || (keys.PlayerCam && HasCourtside && !History.LineView()))
            {
                PlayerCam=keys.PlayerCam || Highlight.AtPlayer();
                Highlight.Inspect(History);
                Courtside=true;
                ReplaySeek=true;
                return cues;
            }
            if (!keys.Help)
            {
                // A TV viewer may reserve the next point during the
                // broadcast replay. Leave the parked match clock alone.
                if (keys.Broadcast) TV.Switch(Game);
                const auto cue=Highlight.Advance(delta,History);
                cues.ReplayHit=cue.Impact;
                cues.ReplayBounce=cue.Bounce;
                cues.Sweep[Highlight.Subject]=cue.Sweep;
                ReplaySeek=cue.Cut;
                return Muted ? Cues{} : cues;
            }
        }
        if (keys.Camera && !Help)
        {
            if (HasCourtside && History.Active())
            {
                if (PlayerCam) PlayerCam=false;
                else if (!History.LineView()) Courtside=!Courtside;
                History.ResetView();
                ReplaySeek=true;
            }
            else SwitchMount(keys);
        }
        if (keys.Help) Help=!Help;
        if (keys.Back && Help) { Help=false; return cues; }
        if (Help) return cues;
        if (Introducing())
        {
            // A shot or a movement key goes straight to play. Menu input
            // skips without accidentally tossing a ball.
            const bool serve=keys.Any() || keys.Second.Any() || keys.Horizontal!=0 || keys.Forward!=0;
            if (serve || keys.Pause || keys.Back || keys.Accept)
            {
                Intro=-1;
                if (!serve) return cues;
            }
            else
            {
                Intro+=std::clamp(delta,0.f,.125f);
                if (Intro>=IntroSeconds) Intro=-1;
                return cues;
            }
        }
        if (History.Active())
        {
            if (HasCourtside)
            {
                if (keys.PlayerCam && !History.LineView() && History.NearestStroke()>=0)
                {
                    PlayerCam=!PlayerCam;
                    Analysis.Close();
                    Courtside=true;
                    History.ResetView();
                    ReplaySeek=true;
                    return cues;
                }
                if (keys.ResetLens) { History.ResetView(); ReplaySeek=true; }
                else if (keys.HandCam && AtPlayer()) { History.Lens.SwitchHands(); ReplaySeek=true; }
                else if (keys.Framing && AtPlayer()) { History.Lens.SwitchFraming(); ReplaySeek=true; }
                if (keys.PlaybackRate) History.ChangeRate();
                if (Courtside || History.LineView())
                    History.Lens.Move(keys.Orbit,keys.Tilt,keys.Zoom);
            }
            if (keys.Review || keys.Back || keys.Accept)
            {
                History.Toggle();
                ReplaySeek=true;
            }
            else if (HasCourtside && keys.Trace)
            {
                if (PlayerCam && History.Lens.Hands) History.Lens.SwitchHands();
                PlayerCam=false;
                if (Analysis.Active()) Analysis.Close();
                else if (Analysis.Open(History,MotionRig)) Courtside=true;
                ReplaySeek=true;
            }
            else if (HasCourtside && keys.NextHit) ReplaySeek=History.NextContact(Analysis.Active());
            else if (HasCourtside && keys.NextBounce) ReplaySeek=History.NextLanding();
            else if (HasCourtside && keys.Scrub>=0) ReplaySeek=History.Seek(keys.Scrub);
            else if (HasCourtside && keys.FrameStep) ReplaySeek=History.Step(keys.FrameStep);
            else if (HasCourtside && keys.Pause)
            {
                ReplaySeek=History.LineView();
                History.ToggleHold();
            }
            else
            {
                cues.ReplayFrame=History.Play(delta);
                cues.ReplayHit=!Muted && cues.ReplayFrame>=0;
            }
            if (!History.Active() || History.LineView()) PlayerCam=false;
            if (Analysis.Active())
            {
                if (!History.Active() || History.LineView()) Analysis.Close();
                else ReplaySeek|=Analysis.Refresh(History,MotionRig);
            }
            waitForRelease.fill(true);
            return cues;
        }
        if (Lobby)
        {
            if (keys.Row || keys.Adjust)
            {
                Setup.Navigate(keys.Row,keys.Adjust);
                Reset();
            }
            if (keys.Solana) StartSolana();
            const bool watching=keys.Solana || (keys.Broadcast && CanBroadcast());
            if (!keys.Accept && !keys.Held(Game) && !watching) return cues;
            Reset(false,watching);
            if (Setup.IsCup()) { Bracket=CupPage::New; return cues; }
            Lobby=false;
            if (Openings && Options[Preferences::Introductions] && !Game.InPractice() && !keys.Any())
            {
                Intro=0;
                return cues;
            }
        }
        else if (keys.Review && History.Available())
        {
            Highlight.Dismiss();
            PlayerCam=false;
            History.Toggle();
            ReplaySeek=true;
            return cues;
        }
        else if (keys.Back && (Paused || Game.State==Phase::Finished))
        {
            RestoreLobby();
            Reset();
            Lobby=true;
            waitForRelease.fill(true);
            return cues;
        }
        else if (Game.State==Phase::Finished && keys.Accept)
        {
            if (NextRound()) Bracket=CupPage::Overview;
            else
            {
                seed=HarbourCup::NextSeed(seed);
                Reset(false,TV.Active());
                if (Setup.IsCup()) { Lobby=true; Bracket=CupPage::New; }
            }
            return cues;
        }
        else if (Paused && keys.Restart)
        {
            Reset(Setup.IsCup(),TV.Active());
            if (Setup.IsCup()) WriteCheckpoint();
            return cues;
        }
        else if ((keys.Pause || keys.Back) && Game.State!=Phase::Finished) Paused=!Paused;
        else if (keys.Broadcast && !Paused && TV.CanSwitch(Game))
        {
            TV.Switch(Game);
            waitForRelease.fill(true);
        }
        if (Paused) return cues;
        if (keys.Accept && Walking())
        {
            Game.ReturnWalk.Skip=true;
            Highlight.Dismiss();
        }
        if (keys.Panels && Game.State!=Phase::Finished) CourtOnly=!CourtOnly;
        if (!keys.Any()) waitForRelease[0]=false;
        if (!keys.Second.Any()) waitForRelease[1]=false;
        if (keys.NextBounce && !Game.Computer(Game.Server) && !keys.Any() && !keys.Second.Any())
            Game.SettleServe();
        clock.Advance(delta);
        while (clock.TakeStep())
        {
            previousMoment.emplace(Game);
            Phase previous=Game.State;
            int hits=Game.Hits,bounces=Game.bounces;
            const auto pace=[](const Player& p)
            {
                return std::sqrt(p.VelocityX*p.VelocityX+p.VelocityZ*p.VelocityZ);
            };
            const float approach[2]={pace(Game.Players[0]),pace(Game.Players[1])};
            const float before[2]={Game.Players[0].SwingTime,Game.Players[1].SwingTime};
            const float falling=std::max(0.f,-Game.ball.Vy);
            if (Game.Local)
            {
                Game.SecondX=keys.Second.Horizontal;
                Game.SecondZ=keys.Second.Forward;
                Game.SecondShot=keys.Second.Select(Game,1);
                Game.SecondPressed=keys.Second.Held(Game,1) && !waitForRelease[1];
            }
            const bool cord=Game.Cord;
            const bool walking=Game.BetweenServes() && Game.ReturnWalk.Enabled;
            const bool continuous=walking && !Game.ReturnWalk.Skip;
            Game.Step(Step,keys.Horizontal,keys.Forward,keys.Held(Game) && !waitForRelease[0],keys.Select(Game));
            if (Game.ClayFinal && previous!=Phase::Finished) Game.Afternoon.Advance();
            TV.Step(Game,previous);
            // Decide once at the call. Changing a preference during a
            // walk or replay must never stop a player mid-stride.
            if (previous!=Game.State && Game.BetweenServes())
                Game.ReturnWalk.Enabled=!Game.InPractice() && (TV.Active() || Options[Preferences::Pace]);
            // A held shot at the end of a walk cannot start the next
            // toss. The serving player still chooses when to go.
            if (walking && Game.State==Phase::Ready)
                waitForRelease={keys.Any(),keys.Second.Any()};
            // A skip still needs a cut to the new service position.
            if (!continuous && Game.State==Phase::Ready && (previous==Phase::Point || previous==Phase::Retry))
                ReplaySeek=true;
            if (MotionRig)
            {
                for (auto& player:Game.Players) BodyPose::Record(*MotionRig,player);
                const auto& strike=Game.Response.Strings;
                if (Game.Hits>hits && strike.Hitter>=0 && strike.Age==0)
                {
                    auto& p=Game.Players[strike.Hitter];
                    p.FollowPace=ImpactTransfer::Release(*MotionRig,p,Game.ball,strike.Hitter);
                }
            }
            if (!cord && Game.Cord) cues.Net=true;
            if (previous==Phase::InPlay && Game.NetTouch==BallMotion::NetImpact::Stopped)
                cues.CaughtNet=true;
            if (previous!=Phase::Finished && Game.State==Phase::Finished) RecordFinish();
            if (Setup.IsCup() && previous!=Phase::Point && Game.State==Phase::Point) WriteCheckpoint();
            if (previous==Phase::Ready && Game.State==Phase::Toss) History.Clear();
            if (previous==Phase::Ready && Game.Players[Game.Server].Routine.Impact>0)
            {
                cues.Rebound=true;
                cues.BounceForce=Game.Players[Game.Server].Routine.Impact;
                cues.BounceX=Game.ball.X;
                cues.BounceZ=Game.ball.Z;
            }
            if (Game.Hits>hits)
            {
                cues.Contact=true;
                cues.Speed=Game.LastSpeed;
                cues.Surprise=Game.Pulse.Surprise;
            }
            if (Game.bounces>bounces && falling>.38f && (previous==Phase::InPlay ||
                previous==Phase::Retry || previous==Phase::Point || previous==Phase::Finished))
            {
                cues.Rebound=true;
                cues.BounceForce=falling;
                cues.BounceX=Game.ball.X;
                cues.BounceZ=Game.ball.Z;
            }
            if (previous==Phase::InPlay && Game.State!=previous)
            {
                if (Game.State==Phase::Retry) cues.Fault=true;
                else cues.Point=true;
            }
            for (int side=0;side<2;++side)
            {
                const auto& p=Game.Players[side];
                const float speed=pace(p);
                // The leading edge of the frame displaces air before the
                // pop of impact. Cue it from the physical swing clock even
                // when the player misses. Compact volleys travel too little.
                lastSweep[side]-=Step;
                if (lastSweep[side]<=0 && p.Motion>=0 && !p.Feeding && !p.Volley &&
                    before[side]<-.1f && before[side]>-1.5f && p.SwingTime>=-.1f && p.SwingTime<-.036f)
                {
                    cues.Sweep[side]=true;
                    lastSweep[side]=.31f;
                }
                // A split step gets a separate, lighter sound.
                const bool waiting=p.Motion<0 && p.Alert>.55f && !p.ServingStance;
                if (waiting && p.SplitClock>=.083f && p.SplitClock<.083f+Step)
                    cues.Split[side]=true;
                const bool light=waiting && p.SplitClock>-.068f && p.SplitClock<.092f;
                auto& feet=shoes[side];
                if (Game.State==Phase::Ready && previous!=Phase::Ready) feet={};
                const auto impact=feet.Update(p,previousMoment->Players[side],approach[side],
                                              speed,Step,MotionRig!=nullptr,light);
                if (Game.State==Phase::InPlay && !impact.Slide)
                    feet.Track(Game.Response.Shoes[side],p);
                if (impact.Step) cues.StepOn[side]=true;
                if (impact.Slide)
                {
                    cues.Slide[side]=true;
                    if (Game.State==Phase::InPlay && Game.Surface>0)
                        feet.Print(Game.Response.Shoes[side],impact,p);
                    cues.Squeak=true;
                }
            }
            if (KeepReplay && (Game.State==Phase::InPlay || Game.State==Phase::Toss ||
                ((Game.State==Phase::Point || Game.State==Phase::Retry || Game.State==Phase::Finished) && Game.Clock<.48f)))
                History.Record(Game);
            if (AutoReplays)
            {
                if (previous==Phase::InPlay && (Game.State==Phase::Point || Game.State==Phase::Finished))
                    Highlight.Schedule(Game,History,Options[Preferences::Highlights]);
                if (!Options[Preferences::Highlights]) Highlight.Dismiss();
            }
        }
        // A cut may start between two ticks in the same refresh. Complete
        // that refresh and park the clock at exactly the displayed time.
        if (AutoReplays && Highlight.Pending() && Highlight.Begin(Game,History))
            ReplaySeek=true;
        return cues.LiveOutput(Muted);
    }
};
}
