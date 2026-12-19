#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "MatchFootage.h"
#include "Menu.h"
#include "FinishControls.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

// Exercise the menu entry, every rally, both courtside cameras and
// both sizes of overlay. Contact selection goes through the same clock
// and timeline controls available during an interactive session.
void AHarbourGameMode::RunWatchTest(int32 Frame)
{
    constexpr int32 Hold=9,Views=10;
    constexpr int32 Shots[]={7,7,4,4,7,7,23};
    static_assert(UE_ARRAY_COUNT(Shots)==Harbour::WatchPoints::Count);
    const int32 Point=Frame/(Hold*Views),StepIndex=(Frame/Hold)%Views;
    // Insert tracking and a single-shot replay before handoff.
    constexpr int32 Sequence[Views]={0,1,2,8,9,3,4,5,6,7};
    const int32 Angle=Sequence[StepIndex];
    const bool Prior=bNight;
    const auto Step=[&](Harbour::Controls Keys)
    {
        Exhibition.Update(Tennis,Keys,0,bNight);
    };
    if (Point>=Harbour::WatchPoints::Count)
    {
        const int32 Extra=Frame-Hold*Views*Harbour::WatchPoints::Count;
        if (!Extra)
        {
            Harbour::Controls Exit;
            Exit.Watch=true;
            Step(Exit);
            if (!Tennis.Lobby || Tennis.Viewing.Active() || Tennis.Game.Hits)
            {
                FinishDiagnostics(false,TEXT("BROADCAST"));
                return;
            }
        }
        RunTVTest(Extra);
        return;
    }
    if (Angle==9 && Frame%Hold==0)
    {
        const auto& Screen=Tennis.Viewing;
        Harbour::Controls Follow;
        Follow.Review=true;
        Step(Follow);
        if (!Screen.Focus.Active() || Screen.Focus.Number!=Shots[Point] ||
            Tennis.CameraPlayer()!=Screen.Focus.Hitter)
        {
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
        Harbour::Controls Seek;
        Seek.Scrub=Screen.Fraction(float(Screen.Focus.Impact));
        Step(Seek);
        if (!Screen.Paused || FMath::Abs(Screen.Position-Screen.Focus.Impact)>.01f)
        {
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
    }
    else if (Angle>=3 && Angle<8 && Frame%Hold==0)
    {
        using Stage=Harbour::PointView::Finish;
        const auto& Screen=Tennis.Viewing;
        bool Valid=false;
        if (Angle==3)
        {
            Harbour::Controls Play;
            Play.Accept=true;
            Step(Play);
            Valid=Screen.Stage==Stage::Ready && Tennis.Game.Receiver==0 && Tennis.Camera==Harbour::BaselineLens::Tracking;
        }
        else if (Angle==4)
        {
            // Queue real keyboard input, including the change from
            // running to aiming. The winner is decided by the live game.
            for (int32 I=0;I<225 && Screen.FirstSpeed==0;++I)
            {
                const auto Input=Harbour::FinishControls::At(Point,I);
                Exhibition.Update(Tennis,Input,Harbour::Session::Step,bNight);
            }
            Valid=Screen.FirstSpeed>0 && Tennis.Game.Hits==Screen.StartHit+1;
        }
        else if (Angle==5)
        {
            for (int32 I=0;I<900 && (Screen.Live() || Screen.EndTime<.9f);++I)
                Exhibition.Update(Tennis,{},Harbour::Session::Step,bNight);
            Valid=Screen.Stage==Stage::Result && Screen.CanCompare && Screen.Complete(Point) && Screen.Wins()==Point+1;
        }
        else
        {
            Harbour::Controls See;
            if (Angle==6) See.CompareShot=true;
            else
            {
                See.Trace=true;
                See.Camera=true;
                See.FrameStep=-18;
            }
            Step(See);
            const auto& Lab=Tennis.Studio;
            Valid=Tennis.Comparing() && Lab.Measured() && Tennis.Partner.Measured() &&
                Lab.Seconds()==Tennis.Partner.Seconds() && Lab.Trace==(Angle==7) &&
                Lab.Clock==Lab.Impact+(Angle==7 ? -18 : 0) && FMath::Abs(Lab.Speed-Screen.FirstSpeed)<.1f;
        }
        if (!Valid)
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_BROADCAST play finish %d failed at %d"),Point,Angle);
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
        Tennis.PointerBar=Angle!=4;
        Tennis.ReplaySeek=true;
    }
    else if (Frame%Hold==0)
    {
        if (Angle==0)
        {
            Harbour::Controls Choose;
            if (Point==0)
            {
                Tennis.Lobby=true;
                Tennis.Load(391);
                Choose.Watch=true;
            }
            else
            {
                Harbour::Controls Return;
                Return.Back=true;
                if (Tennis.Studio.Active()) Step(Return);
                Step(Return);
                Choose.Row=1;
            }
            Step(Choose);
        }
        if (bNight!=Prior) LightArena();
        const auto& Screen=Tennis.Viewing;
        const int32 Subject=Angle==0 ? Point%3 : Angle==8 ? Harbour::PointView::Rail : Angle+2;
        for (int32 Spin=0;Spin<Harbour::PointView::Angles && Screen.Angle!=Subject;++Spin)
        {
            Harbour::Controls Camera;
            Camera.Camera=true;
            Step(Camera);
        }
        if (Angle==0)
        {
            Harbour::Controls Hit;
            Hit.NextHit=true;
            for (int i=0;i<Shots[Point];++i) Step(Hit);
        }
        Harbour::Controls Mark;
        Mark.Panels=Screen.Hidden!=(Angle==2);
        if (Angle==2) Mark.FrameStep=10;
        Step(Mark);
        Tennis.PointerBar=Angle!=2;
        Tennis.ReplaySeek=true;
        if (!Screen.Active() || Screen.Angle!=Subject || !Screen.Paused || Screen.Index!=Point ||
            Tennis.Game.Hits!=Shots[Point])
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_BROADCAST point %d has %d hits"),Point,Tennis.Game.Hits);
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
    }
    else Tennis.ReplaySeek=false;
    Present(1.f/60);
    if (Frame%Hold==Hold-3)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Watch%02d_%d.png"),Point,Angle),true,false);
    ++BroadcastFrame;
}

// Score two live points through the same buttons and shot controls as
// the player. Keep each screenshot steady while the renderer catches up.
void AHarbourGameMode::RunTVTest(int32 Frame)
{
    using Harbour::Phase;
    using Example=Harbour::TVExample;
    constexpr int32 Hold=9;
    const int32 Stage=Frame/Hold;
    const auto& Game=Tennis.Game;
    const auto& Viewer=Tennis.TV;
    const auto Click=[&](Harbour::MenuAction Which=Harbour::MenuAction::Broadcast)
    {
        const Harbour::MenuLayout UI(Tennis,1280,720);
        const auto Rect=UI[Which];
        if (Rect.W<=0) return false;
        const auto Hit=UI.HitTest((Rect.X+Rect.W*.5f)*UI.Scale,(Rect.Y+Rect.H*.5f)*UI.Scale);
        Harbour::Controls Keys;
        Hit.Apply(Keys,Tennis.Setup,true);
        if (Hit.Action!=Which || (!Keys.Broadcast && !Keys.Accept)) return false;
        Tennis.Update(Keys,0);
        return true;
    };
    const auto Advance=[&](auto Reached)
    {
        for (int Tick=0;Tick<6000 && !Reached();++Tick)
            Tennis.Update(Example::Input(Tennis),Harbour::Session::Step);
        return Reached();
    };
    if (Frame%Hold==0)
    {
        bool Good=false;
        switch (Stage)
        {
        case 0:
            Example::Select(Tennis);
            Tennis.Camera=0;
            Tennis.Options.Values[Harbour::Preferences::Counter]=0;
            Tennis.Options.Values[Harbour::Preferences::Pace]=0;
            bNight=Example::Cut.Night;
            LightArena();
            Good=Tennis.Lobby && !Viewer.Active();
            break;
        case 1:
            Good=Click() && Viewer.Active() && Game.AutoNear && Advance([&] {return Game.Clock>.30f;}) && Viewer.AtLine(Game);
            break;
        case 2:
            Good=Advance([&] {return Example::CanJoin(Tennis);}) && Game.AutoNear;
            break;
        case 3:
            Good=Click() && Viewer.Queued() && Advance([&] {return Game.Hits>=3;}) && Game.AutoNear;
            break;
        case 4:
            Good=Advance([&] {return Tennis.Walking() && Game.Clock>2.24f;}) &&
                Viewer.Queued() && Game.Players[0].Walking;
            break;
        case 5:
            Good=Advance([&] {return Game.Players[0].Gather>.62f;}) && Tennis.Walking();
            break;
        case 6:
            Good=Advance([&] {return Viewer.Playing();}) && Viewer.AtLine(Game) && Game.Server==1 &&
                !Game.AutoNear && !Tennis.ReplaySeek;
            break;
        case 7:
            Good=Advance([&] {return Game.State==Phase::InPlay && Game.Hits>=2;}) && Viewer.Playing();
            break;
        case 8:
            Good=Advance([&] {return Game.State==Phase::Point && Game.Clock>.30f;}) &&
                Game.Points[0]+Game.Points[1]==2 && Game.AutoNear && !Viewer.Queued() && !Viewer.Playing();
            break;
        case 9:
            Good=Click() && Viewer.Queued() && Click(Harbour::MenuAction::Accept) &&
                Advance([&] {return Viewer.Playing();}) && Tennis.ReplaySeek && Viewer.AtLine(Game);
            break;
        case 10:
            Tennis.AutoReplays=true;
            Tennis.Options.Values[Harbour::Preferences::Highlights]=2;
            Good=Click() && Game.AutoNear && Advance([&] {return Tennis.Highlight.Active();}) &&
                Click() && Viewer.Queued() && Tennis.Highlight.Active();
            break;
        case 11:
        {
            Harbour::Controls Exit;
            Exit.Back=true;
            if (Tennis.Highlight.Active()) Tennis.Update(Exit,0);
            Tennis.Update(Exit,0);
            Tennis.Update(Exit,0);
            Good=Tennis.Lobby && !Viewer.Active() && !Game.AutoNear;
            // Choose continuous play on the same screen used by a player.
            Harbour::Controls Options,Change;
            Options.Configure=true;
            Tennis.Update(Options,0);
            const Harbour::MenuLayout UI(Tennis,1280,720);
            const auto Rows=UI[Harbour::MenuAction::PreferencesList];
            using Pref=Harbour::Preferences;
            const int32 Vibration=Tennis.Options[Pref::Vibration];
            const float PaceY=Rows.Y+(int32(Pref::Pace)+.5f)*UI.PreferenceHeight;
            const auto Hit=UI.HitTest((Rows.X+775)*UI.Scale,PaceY*UI.Scale);
            Hit.Apply(Change,Tennis.Setup,true);
            Tennis.Update(Change,0);
            Good=Good && Hit.Action==Harbour::MenuAction::PreferencesList && Hit.Row==Pref::Pace &&
                Tennis.Options.Shown && Tennis.Options[Pref::Pace]==1 && Tennis.Options[Pref::Vibration]==Vibration;
            break;
        }
        case 12:
        {
            Harbour::Controls Close;
            Close.Configure=true;
            Tennis.Update(Close,0);
            Tennis.AutoReplays=false;
            Good=Click(Harbour::MenuAction::Accept) && !Tennis.Lobby && !Viewer.Active();
            for (int Tick=0;Good && Tick<6000 && !(Tennis.Walking() && Game.Clock>2.23f);++Tick)
                Tennis.Update(Harbour::MatchPilot::Play(Game,7),Harbour::Session::Step);
            Good=Good && Tennis.Walking() && Game.Players[0].Walking && !Game.AutoNear;
            break;
        }
        default:
            Good=Click(Harbour::MenuAction::Accept);
            Tennis.Update({},Harbour::Session::Step);
            Good=Good && Tennis.ReplaySeek && Game.State==Phase::Ready && !Tennis.Walking() && !Game.AutoNear;
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_BROADCAST %s"),Good?TEXT("PASS"):TEXT("FAIL"));
            FinishDiagnostics(Good,TEXT("BROADCAST"));
            return;
        }
        if (!Good)
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_BROADCAST TV stage %d hits %d"),Stage,Game.Hits);
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
        Tennis.PointerBar=true;
    }
    Tennis.ReplaySeek=Frame%Hold==0;
    Present(1.f/60);
    if (Frame%Hold==Hold-3)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("BroadcastTV%02d.png"),Stage),true,false);
    ++BroadcastFrame;
}

// This check drives real rallies into the automatic director. The manual
// replay and the score check after the cut use the exact same live session.
void AHarbourGameMode::RunBroadcastTest()
{
    constexpr int32 Cuts[]={0,1,2,9};
    constexpr int32 ReplayFrames=133,Period=ReplayFrames+44;
    constexpr float Step=1.f/48;
    const int32 Clip=BroadcastFrame/Period;
    const int32 Frame=BroadcastFrame%Period;
    if (Clip>=int32(UE_ARRAY_COUNT(Cuts)))
    {
        if (ReplayContacts!=UE_ARRAY_COUNT(Cuts) || !bCheckedLine)
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_BROADCAST %d contacts, line %d"),ReplayContacts,int(bCheckedLine));
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
        RunWatchTest(BroadcastFrame-Period*int32(UE_ARRAY_COUNT(Cuts)));
        return;
    }
    const auto& Scene=Harbour::FilmCuts[Cuts[Clip]];
    auto Capture=[&](const TCHAR* Key)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Broadcast%02d_%s.png"),Clip,Key),true,false);
    };
    if (!Frame)
    {
        bNight=Scene.Night;
        LightArena();
        Tennis.Lobby=true;
        Tennis.Openings=false;
        Tennis.AutoReplays=true;
        Tennis.Camera=0;
        Tennis.Options.Values[Harbour::Preferences::Highlights]=2;
        Tennis.PointerBar=false;
        Harbour::MatchPilot::Select(Tennis,Scene.Surface,Scene.Variation);
        Harbour::Controls Enter;
        Enter.Accept=true;
        Tennis.Update(Enter,0);
        int32 Tick=0;
        while (!Tennis.Highlight.Active() && Tick<4800)
        {
            Tennis.Update(Harbour::MatchPilot::Play(Tennis.Game,Scene.Variation),Harbour::Session::Step);
            ++Tick;
            if (Tennis.Game.State==Harbour::Phase::Point && Tennis.Game.Clock>1.82f) break;
        }
        if (!Tennis.Highlight.Active() || Tennis.Game.Points[0]+Tennis.Game.Points[1]!=1)
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_BROADCAST failed to start %d hits=%d fault=%d"),
                Clip,Tennis.Game.Hits,int32(Tennis.Game.Fault));
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
        View->Time=Tick*Harbour::Session::Step;
        Present(0);
#if WITH_EDITOR
        FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    }
    else
    {
        // A line call lasts longer than a winner. Park the shorter
        // replays on exit so every court samples the same walk and serve.
        const bool Hold=Frame<ReplayFrames && !Tennis.Highlight.Active();
        const auto Prior=Tennis.Game.State;
        const auto Events=Tennis.Update({},Hold ? 0.f : Step);
        if (Prior==Harbour::Phase::Point && Tennis.Game.State==Harbour::Phase::Ready && !Tennis.ReplaySeek)
        {
            FinishDiagnostics(false,TEXT("BROADCAST"));
            return;
        }
        Present(Hold ? 0.f : Step);
        if (Frame==22) Capture(TEXT("Turn"));
        if (Events.ReplayHit)
        {
            ++ReplayContacts;
            Capture(TEXT("Impact"));
        }
        if (Frame==90) Capture(TEXT("Finish"));
        if (Events.ReplayBounce && Scene.Line) bCheckedLine=true;
        if (Frame==ReplayFrames-3 && Tennis.History.LineView()) Capture(TEXT("Call"));
        if (Frame==ReplayFrames-1)
        {
            // End with a real skip or allow the replay to return by itself.
            Harbour::Controls Skip;
            Skip.Accept=true;
            const bool Locked=Tennis.Game.Points[0]+Tennis.Game.Points[1]==1;
            if (Tennis.Highlight.Active()) Tennis.Update(Skip,Step);
            if (!Locked || Tennis.History.Active() || Tennis.Highlight.Active() || Tennis.Lobby)
            {
                FinishDiagnostics(false,TEXT("BROADCAST"));
                return;
            }
        }
        if (Frame==ReplayFrames+7 || Frame==Period-4)
        {
            const bool Walk=Frame==ReplayFrames+7;
            if (Walk ? Tennis.ReactionSide()<0 :
                Tennis.CameraPlayer()!=INDEX_NONE || Tennis.Game.State!=Harbour::Phase::Ready)
            {
                FinishDiagnostics(false,TEXT("BROADCAST"));
                return;
            }
            Capture(Walk ? TEXT("Reaction") : TEXT("Service"));
        }
    }
    ++BroadcastFrame;
}
