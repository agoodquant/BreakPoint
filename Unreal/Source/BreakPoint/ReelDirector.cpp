#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "AudioTrack.h"
#include "MatchFootage.h"
#include "ShotPlayback.h"
#include "MatchStands.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

// Offscreen footage uses the shipping simulation, including the same input,
// audio cues, scoring and screens. Rendering can lag arbitrarily far behind
// real time without dropping a shot or speeding up the ball.
struct FHarbourReel
{
    int32 Clip=0,Through=0,Stride=1,StudyFrames=0;
    bool Solana=false;
    bool Bitmap=false,Timing=false,NextPoint=false,TransitionOnly=false,JoinedTV=false,ImpactReplay=false;
    int32 SavedTriangles=0;
    int32 MaxTicks() const {return NextPoint ? 12000 : 4800;}
    // Only the benchmark samples wall time. Match steps stay deterministic
    // and disk writes happen after the final sample.
    struct FrameCost
    {
        const TCHAR* View;
        int32 GameThreadUs,Hit,BodyUs,ClothingUs,FaceUs,Step;
    };
    TArray<int32> FrameMicros;
    TArray<FrameCost> FrameCosts;
    double PreviousTime=0,Duration=0;
    double LastCapture=0;
    bool HeardStroke=false,ReplayOnly=false,Hands=false;
    int32 StrokeNumber=0,ZoomSteps=0;
    FString Contacts=TEXT("tick,hit,side,player,wing,stroke,kmh,rpm,height_cm,net_cm,prep_ms,goal_ms,blocked,rise,volley,smash\n");

    void NoteStrike(int32 Tick,const Harbour::Rally& Game)
    {
        const int32 Side=1-Game.Receiver;
        const auto& P=Game.Players[Side];
        const auto& B=Game.ball;
        const float Spin=Harbour::BallMotion::Length(B.Wx,B.Wy,B.Wz)/Harbour::BallMotion::Rpm;
        Contacts.Appendf(TEXT("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n"),
            Tick,Game.Hits,Side,P.Identity,P.Motion,int32(Game.LastStroke),FMath::RoundToInt(Game.LastSpeed),
            FMath::RoundToInt(Spin),FMath::RoundToInt(B.Y*100),FMath::RoundToInt(FMath::Abs(B.Z)*100),
            FMath::RoundToInt(Game.LastLead*1000),P.Motion==0 ? 0 : FMath::RoundToInt(Harbour::NetGame::TakeTime(P)*1000),
            int32(Game.LateReturn),int32(Game.RisingDrive),int32(P.Volley),int32(P.Overhead));
        if (Window.Player!=INDEX_NONE && Game.Hits==Shot().Contact && Sound.LastStrike()==Game.Hits)
            HeardStroke=true;
    }

    void PaceCapture(int32 Limit)
    {
        // A fixed simulation time step can bypass the engine's real-time
        // frame cap. Bound the cost of recording without changing playback.
        if (Timing || Limit<=0) return;
        const double Remaining=LastCapture+1./Limit-FPlatformTime::Seconds();
        if (Remaining>0.) FPlatformProcess::SleepNoStats(float(Remaining));
        LastCapture=FPlatformTime::Seconds();
    }
    void SampleFrame()
    {
        const double Now=FPlatformTime::Seconds();
        if (Frame>0)
        {
            const double Elapsed=Now-PreviousTime;
            FrameMicros.Add(FMath::RoundToInt(Elapsed*1000000.));
            Duration+=Elapsed;
        }
        PreviousTime=Now;
    }
    static constexpr int32 MatchCount=UE_ARRAY_COUNT(Harbour::FilmCuts);
    static constexpr int32 LiveStart=MatchCount+UE_ARRAY_COUNT(Harbour::StudyCuts);
    static constexpr int32 TVCut=LiveStart+UE_ARRAY_COUNT(Harbour::PressureCuts);
    static constexpr int32 PointStart=TVCut+UE_ARRAY_COUNT(Harbour::ImpactCuts)+1;
    static constexpr int32 LastCut=PointStart+UE_ARRAY_COUNT(Harbour::PointCuts)-1;
    bool IsRecorded() const {return Clip>=PointStart;}
    bool IsTV() const {return Clip==TVCut;}
    static constexpr int32 FreezeTicks=48;
    int32 FreezeFrom=-1;
    bool IsStudy() const {return (Clip>=MatchCount && Clip<LiveStart) || Clip>TVCut;}
    const Harbour::TechniqueCut& Study() const
    {
        return Clip>TVCut ? Harbour::ImpactCuts[Clip-TVCut-1] : Harbour::StudyCuts[Clip-MatchCount];
    }
    void MeasureImpact(const Harbour::StrokeStudio& View)
    {
        const double Length=View.ScreenTime(float(View.End()))-View.ScreenTime(0);
        StudyFrames=FMath::CeilToInt((Length/View.Director.Playback()+.13)*60.);
    }
    bool BeginReplay(Harbour::Session& Match,Harbour::WatchPoints& Desk,bool& Night)
    {
        const auto& Cut=Harbour::PointCuts[Clip-PointStart];
        Harbour::Controls Keys;
        Keys.Watch=true;
        if (Match.Viewing.Active()) Desk.Update(Match,Keys,0,Night);
        Match.Studio.Close();
        Match.Partner.Close();
        Match.Lobby=true;
        Desk.Update(Match,Keys,0,Night);
        Keys={};
        Keys.Row=1;
        for (int32 I=0;I<Cut.Point;++I) Desk.Update(Match,Keys,0,Night);
        auto& Source=Match.Viewing;
        if (Cut.Number<1 || Cut.Number>int32(Source.Contacts.size())) return false;
        Source.Position=float(Source.Contacts[Cut.Number-1]);
        Source.Paused=true;
        Desk.Update(Match,{},0,Night);
        Keys={};
        Keys.ImpactCam=true;
        Desk.Update(Match,Keys,0,Night);
        if (!Match.Inspection.Active() || Match.Inspection.Number()!=Cut.Number) return false;
        auto& View=Match.Studio;
        View.Hidden=!Cut.Controls;
        if (Cut.Whole) View.Angle();
        MeasureImpact(View);
        return true;
    }
    void BeginStudy(Harbour::Session& Match)
    {
        const auto& Cut=Study();
        Match.Lobby=true;
        Match.Openings=false;
        Match.PointerBar=false;
        Match.Studio.Close();
        const int32 Second=Cut.Opponent>=0 ? Cut.Opponent : (Cut.Athlete+4)%Harbour::TourSize;
        Match.Setup.Options={Cut.Athlete,Second,Cut.Surface,2,0,0};
        Match.Setup.Cursor=0;
        Match.Load(811);
        Match.Studio.Index=Cut.Stroke;
        Harbour::Controls Open;
        Open.Studio=true;
        Match.Update(Open,0);
        if (Cut.CompareShots || Cut.Opponent>=0)
        {
            Harbour::Controls Compare;
            Compare.SwitchPlayer=Cut.Opponent>=0;
            Compare.CompareShot=Cut.CompareShots;
            Match.Update(Compare,0);
        }
        auto& View=Match.Studio;
        View.Trace=Cut.Trace;
        View.Hidden=!Cut.Trace;
        View.Lens={};
        if (Clip>TVCut)
        {
            Harbour::Controls Keys;
            Keys.ImpactCam=true;
            Match.Update(Keys,0);
            if (Cut.Camera) View.Angle();
            View.Director.Speed=Cut.Rate;
            MeasureImpact(View);
            return;
        }
        View.Camera=Cut.Camera;
        View.SpeedIndex=Cut.Rate;
        StudyFrames=FMath::CeilToInt(View.End()/(2*View.Rate()))+8;
        FreezeFrom=Match.Comparing() ? FMath::RoundToInt(View.Impact/(2*View.Rate())) : -1;
        if (FreezeFrom>=0) StudyFrames+=FreezeTicks;
    }
    int32 Warm=0,Frame=0,SimTick=0,After=INDEX_NONE;
    FString Folder;
    Harbour::AudioTrack Sound;
    Harbour::MatchCut::Range Window;
    Harbour::ShotPlayback Playback;
    const Harbour::MatchCut& Shot() const
    {
        if (IsTV()) return Harbour::TVExample::Cut;
        return Clip<MatchCount ? Harbour::FilmCuts[Clip] : Harbour::PressureCuts[Clip-LiveStart];
    }

    Harbour::Cues Advance(Harbour::Session& Match,Harbour::Controls& Keys)
    {
        if (Match.Lobby) Keys.Accept=true;
        else if (!Match.Introducing())
        {
            if (IsTV())
            {
                Keys=Harbour::TVExample::Input(Match);
                JoinedTV|=Match.TV.Playing() && Match.Game.State==Harbour::Phase::InPlay && Match.Game.Hits>=2;
            }
            else if (!Solana) Keys=Harbour::MatchPilot::Play(Match.Game,Shot().Variation);
            ++SimTick;
        }
        return Match.Update(Keys,Harbour::Session::Step);
    }

    // Use the same replay, contact selection and Q toggle as a viewer.
    // Leave the score and ball at the end of the first actual point.
    bool OpenPlayer(Harbour::Session& Match)
    {
        Harbour::Controls Keys;
        Keys.Review=true;
        Match.Update(Keys,0);
        auto& Tape=Match.History;
        int32 Selected=INDEX_NONE,Num=0;
        for (int32 I=0;I<Tape.Count();++I)
        {
            if (Tape.Recorded(I).Note.Hitter>=0 && ++Num==StrokeNumber) {Selected=I;break;}
        }
        if (Selected<0 || !Tape.SeekFrame(Selected)) return false;
        Keys={};
        Keys.ImpactCam=true;
        Match.Update(Keys,0);
        if (!Match.Inspection.Active() || Match.Inspection.Number()!=StrokeNumber) return false;
        Keys={};
        Keys.PlayerCam=true;
        Match.Update(Keys,0);
        auto& View=Match.Studio;
        if (!View.PlayerCam || !View.Measured()) return false;
        if (Hands)
        {
            Keys={};
            Keys.HandCam=true;
            Match.Update(Keys,0);
            if (!View.Lens.Hands) return false;
        }
        for (int32 I=0;I<FMath::Abs(ZoomSteps);++I)
        {
            Keys={};
            Keys.Zoom=ZoomSteps>0 ? 1.f : -1.f;
            Match.Update(Keys,0);
        }
        if (Match.CourtOnly)
        {
            Keys={};
            Keys.Panels=true;
            Match.Update(Keys,0);
        }
        // Record one pass with the normal speed and end hold.
        StudyFrames=FMath::CeilToInt(View.End()/(2*View.Rate()))+8;
        return true;
    }

    bool Finished(const Harbour::Rally& game) const
    {
        if (StrokeNumber) return Frame>=StudyFrames;
        if (TransitionOnly) return game.State==Harbour::Phase::Ready && game.Clock>=.12f;
        // Retain the score, walk and real service change between points.
        // This clock pauses for a replay. Never end inside the replay.
        const float endTime=Solana && ImpactReplay ? 2.04f : 1.86f;
        if (NextPoint)
            return game.Points[0]+game.Points[1]>=2 && game.State==Harbour::Phase::Point && game.Clock>=endTime;
        if (ImpactReplay) return game.State==Harbour::Phase::Point && game.Clock>=endTime;
        if (IsStudy()) return Frame>=StudyFrames;
        if (Shot().Line) return Frame>=149;
        return Window.Player==INDEX_NONE ? After>=210 : Playback.Finished(Shot(),Window);
    }

    bool Save() const
    {
        if (Timing)
        {
            if (FrameCosts.Num()!=Frame || FrameMicros.Num()!=Frame || Duration<=0 || SimTick>=MaxTicks()) return false;
            FString CSV=TEXT("frame,microseconds,view,update_us,hit,body_us,clothing_us,face_us,step\n");
            for (int32 I=0;I<Frame;++I)
            {
                const auto& Cost=FrameCosts[I];
                CSV.Appendf(TEXT("%d,%d,%s,%d,%d,%d,%d,%d,%d\n"),I+1,FrameMicros[I],Cost.View,Cost.GameThreadUs,
                            Cost.Hit,Cost.BodyUs,Cost.ClothingUs,Cost.FaceUs,Cost.Step);
            }
            return FFileHelper::SaveStringToFile(CSV,*(Folder/TEXT("FrameTimes.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        }
        if ((ReplayOnly || Window.Player!=INDEX_NONE) && !HeardStroke) return false;
        if (!ReplayOnly && !IsStudy() && !Shot().Line && !FFileHelper::SaveStringToFile(Contacts,
            *(Folder/TEXT("Contacts.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
        const int32 Count=(Frame+Stride-1)/Stride;
        const auto Wave=Sound.Wave(Count*Stride*2);
        const auto Bytes=MakeArrayView(Wave.data(),int32(Wave.size()));
        const FString Meta=FString::Printf(TEXT("%d %d %d %d\n"),Count,60/Stride,SimTick,Sound.CuesRecorded());
        return SimTick<MaxTicks() && Sound.CuesRecorded()>0 &&
            FFileHelper::SaveArrayToFile(Bytes,*(Folder/TEXT("Match.wav"))) &&
            FFileHelper::SaveStringToFile(Meta,*(Folder/TEXT("Frames.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
};

void AHarbourGameMode::StartReel()
{
    int32 Id=0,Through=-1,Stride=1;
    if (Reel)
    {
        Id=Reel->Clip+1;
        Through=Reel->Through;
        Stride=Reel->Stride;
    }
    else
    {
        FParse::Value(FCommandLine::Get(),TEXT("BPClip="),Id);
        FParse::Value(FCommandLine::Get(),TEXT("BPThrough="),Through);
        FParse::Value(FCommandLine::Get(),TEXT("BPStride="),Stride);
    }
    constexpr int32 Last=FHarbourReel::LastCut;
    if (Id<0 || Id>Last || Stride<1 || Stride>60 || 60%Stride!=0)
    {
        FinishDiagnostics(false,TEXT("FILM"));
        return;
    }
    Reel=MakeShared<FHarbourReel>();
    auto& R=*Reel;
    R.Timing=FParse::Param(FCommandLine::Get(),TEXT("BPFrameTimes"));
    R.TransitionOnly=R.Timing && FParse::Param(FCommandLine::Get(),TEXT("BPTransition"));
    R.NextPoint=Id==R.TVCut || R.TransitionOnly || FParse::Param(FCommandLine::Get(),TEXT("BPNextPoint"));
    R.ImpactReplay=FParse::Param(FCommandLine::Get(),TEXT("BPImpactReplay"));
    if (R.Timing)
    {
        R.FrameMicros.Reserve(R.MaxTicks()/2);
        R.FrameCosts.Reserve(R.MaxTicks()/2);
    }
    else LoadMatchStands(R.Sound);
    R.Clip=Id;
    R.Through=FMath::Clamp(Through,Id,Last);
    R.Solana=FParse::Param(FCommandLine::Get(),TEXT("BPSolanaFinal"));
    if (R.Solana && (Id!=1 || R.Through!=Id || FParse::Param(FCommandLine::Get(),TEXT("BPRoutine"))))
    {
        FinishDiagnostics(false,TEXT("FILM"));
        return;
    }
    R.ReplayOnly=FParse::Param(FCommandLine::Get(),TEXT("BPReplayOnly"));
    R.Hands=FParse::Param(FCommandLine::Get(),TEXT("BPHands"));
    FParse::Value(FCommandLine::Get(),TEXT("BPStrokeCloseUp="),R.StrokeNumber);
    FParse::Value(FCommandLine::Get(),TEXT("BPZoomSteps="),R.ZoomSteps);
    if ((R.ReplayOnly && (!R.Solana || !R.ImpactReplay || R.NextPoint || R.Timing)) ||
        ((R.Hands || R.ZoomSteps) && !R.StrokeNumber) || R.ZoomSteps< -6 || R.ZoomSteps>9 ||
        (R.StrokeNumber && (!R.ReplayOnly || R.StrokeNumber<1)))
    {
        FinishDiagnostics(false,TEXT("FILM"));
        return;
    }
    R.Stride=Stride;
    if (((R.NextPoint || R.ImpactReplay) && (R.Through!=Id || R.IsStudy() || R.Shot().Line || R.Shot().Contact)) ||
        (R.IsTV() && (R.TransitionOnly || FParse::Param(FCommandLine::Get(),TEXT("BPRoutine")))))
    {
        FinishDiagnostics(false,TEXT("FILM"));
        return;
    }
    R.Bitmap=FParse::Param(FCommandLine::Get(),TEXT("BPFilmBmp"));
    R.Folder=FPaths::ProjectSavedDir()/TEXT("Film")/FString::Printf(TEXT("%02d-%02d"),Id,60/Stride);
    IFileManager::Get().MakeDirectory(*R.Folder,true);
    if (R.IsStudy())
    {
        if (R.IsRecorded())
        {
            if (!R.BeginReplay(Tennis,Exhibition,bNight)) {FinishDiagnostics(false,TEXT("FILM"));return;}
        }
        else
        {
            R.BeginStudy(Tennis);
            bNight=R.Study().Night;
        }
        if (!Tennis.Studio.Measured()) { FinishDiagnostics(false,TEXT("FILM")); return; }
        FeaturedPlayer=INDEX_NONE;
        bFeaturedSmash=false;
        LightArena();
    }
    else
    {
        const auto& Shot=R.Shot();
        const bool Routine=!Shot.Line && FParse::Param(FCommandLine::Get(),TEXT("BPRoutine"));
        if (!Shot.Locate(R.Window,Routine)) { FinishDiagnostics(false,TEXT("FILM")); return; }
        FeaturedPlayer=R.Window.Player;
        bFeaturedSmash=R.Window.Overhead;
        bNight=Shot.Night;
        LightArena();
        Tennis.Lobby=true;
        Tennis.Openings=Id==0 || (R.Solana && !R.Timing);
        Tennis.AutoReplays=R.NextPoint || R.ImpactReplay;
        if (Tennis.AutoReplays) Tennis.Options.Values[Harbour::Preferences::Highlights]=R.ImpactReplay ? 3 : 1;
        Tennis.PointerBar=false;
        Tennis.Camera=FParse::Param(FCommandLine::Get(),TEXT("BPTrack")) ?
            Harbour::BaselineLens::Tracking : Shot.Camera;
        Tennis.Setup.Cursor=Harbour::Settings::Style;
        if (R.IsTV()) Harbour::TVExample::Select(Tennis);
        else if (!R.Solana) Harbour::MatchPilot::Select(Tennis,Shot.Surface,Shot.Variation);
        Harbour::Controls Accept;
        Accept.Broadcast=R.IsTV();
        Accept.Solana=R.Solana;
        Accept.Accept=!R.IsTV() && !R.Solana;
        Tennis.Update(Accept,0);
        if (R.Solana && (!Tennis.InFinal() || !Tennis.TV.Active() || !Tennis.Game.AutoNear))
        {
            FinishDiagnostics(false,TEXT("FILM"));
            return;
        }
        Tennis.CourtOnly=FParse::Param(FCommandLine::Get(),TEXT("BPCourtOnly"));
        // The close-up and its parent rally must share the lead-in so
        // the incoming flight, pose and sound match at the cut.
        if (Routine) Tennis.Game.SettleServe();
        while (R.SimTick<R.Window.FirstTick || (Shot.Line && R.After<66) ||
               (R.TransitionOnly && R.After<0) ||
               (R.ReplayOnly && R.After<60))
        {
            Harbour::Controls Keys;
            const auto Event=R.Advance(Tennis,Keys);
            if (Event.Point) R.After=0;
            else if (R.After>=0) ++R.After;
            if (R.SimTick>=R.MaxTicks()) { FinishDiagnostics(false,TEXT("FILM")); return; }
        }
        // Render from the reaction. The point and its 120 Hz tape are
        // identical to the full broadcast. Audio starts on picture one.
        if (R.ReplayOnly) R.SimTick=0;
        if (R.StrokeNumber && !R.OpenPlayer(Tennis))
        {
            FinishDiagnostics(false,TEXT("FILM"));
            return;
        }
        if (Shot.Line)
        {
            auto& Memory=Tennis.History;
            Memory.Toggle();
            int32 Landing=Memory.Count()-1;
            while (Landing>=0 && !Memory.CallAt(Landing)) --Landing;
            if (Landing<1 || !Memory.SeekFrame(Landing-1) || !Memory.NextLanding())
            {
                FinishDiagnostics(false,TEXT("FILM"));
                return;
            }
            Tennis.ReplaySeek=true;
        }
    }
    View->Time=R.SimTick*Harbour::Session::Step;
    Present(0);
#if WITH_EDITOR
    FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_FILM %d at %d fps"),Id,60/Stride);
}

void AHarbourGameMode::RunReel()
{
    auto& R=*Reel;
    R.PaceCapture(DiagnosticLimit);
    if (R.Warm++<(R.Timing ? 60 : 16)) {Present(0);return;}
    if (R.Timing)
    {
        R.SampleFrame();
        if (!R.FrameMicros.IsEmpty())
            ConfigureGraphics(ViewportSize.X,ViewportSize.Y,R.FrameMicros.Last()*.000001);
        View->PlayerTiming={};
        View->PlayerTiming.Enabled=true;
        if (View->WideRows) R.SavedTriangles=FMath::Max(R.SavedTriangles,View->SavedTriangles);
    }
    if (R.Finished(Tennis.Game) || R.SimTick>=R.MaxTicks())
    {
        const bool Passed=(!R.IsTV() || (R.JoinedTV && Tennis.Game.AutoNear && R.Finished(Tennis.Game))) && R.Save();
        if (Passed && R.Timing)
        {
            MeasuredFPS=R.Frame/R.Duration;
            const int32 Saved=R.SavedTriangles;
            const auto Report=FString::Printf(TEXT("%d %d %d %d %d %d\n"),ViewportSize.X,ViewportSize.Y,
                Tennis.Options[Harbour::Preferences::Quality],Tennis.Options[Harbour::Preferences::Smoothing],
                AppliedLimit,Saved);
            FFileHelper::SaveStringToFile(Report,*(R.Folder/TEXT("Display.txt")));
        }
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_FILM %d %s / %d frames / %d hits / %d cues"),
            R.Clip,Passed ? TEXT("PASS"):TEXT("FAIL"),R.Frame,Tennis.Game.Hits,R.Sound.CuesRecorded());
        if (Passed && R.Clip<R.Through) StartReel();
        else FinishDiagnostics(Passed,TEXT("FILM"));
        return;
    }
    const int32 Rate=R.IsStudy() ? 1 : R.Shot().Slow;
    bool Cut=false;
    for (int32 I=0;I<2;++I)
    {
        const int32 Tick=R.Frame*2+I;
        Harbour::Controls Keys;
        Harbour::Cues Events;
        if (R.IsStudy())
        {
            if (R.FreezeFrom>=0)
                Tennis.Studio.Paused=R.Frame>=R.FreezeFrom && R.Frame<R.FreezeFrom+FHarbourReel::FreezeTicks;
            Events=R.IsRecorded() ? Exhibition.Update(Tennis,Keys,Harbour::Session::Step,bNight) :
                                    Tennis.Update(Keys,Harbour::Session::Step);
            ++R.SimTick;
        }
        else if (R.Shot().Line)
        {
            const float T=FMath::SmoothStep(.04f,.96f,Tick/298.f);
            auto& Optic=Tennis.History.Lens;
            Optic.Orbit=.38f*T;
            Optic.Tilt=.36f*T;
            Optic.Zoom=1.f+.4f*T;
            Tennis.ReplaySeek=false;
        }
        else if (R.Window.Player!=INDEX_NONE)
        {
            Events=R.Playback.Advance(Tennis,R.Shot(),R.Window,R.SimTick,Keys);
        }
        else
        {
            Events=R.Advance(Tennis,Keys);
            if (Events.Point) R.After=0;
            else if (R.After>=0) ++R.After;
        }
        // The first of two ticks can be the first frame of the serve.
        // Preserve that cut just as a single live Update would do.
        Cut|=Tennis.ReplaySeek;
        if (!R.Timing)
        {
            R.Sound.Tick(Tick,Tennis,Keys,Events);
            if (R.ReplayOnly && Events.ReplayHit) R.HeardStroke=true;
            if (Events.Contact) R.NoteStrike(Tick,Tennis.Game);
        }
    }
    if (R.NextPoint || R.ImpactReplay || R.IsStudy()) Tennis.ReplaySeek=Cut;
    if (R.Window.Player!=INDEX_NONE)
    {
        const auto Exposure=R.Playback.Picture(Tennis,R.Shot());
        Present(1.f/(60*Rate),&Exposure);
    }
    else Present(1.f/60);
    if (R.Timing)
    {
        // SampleFrame records the full interval at the next tick.
        // This part covers simulation and presentation on the game
        // thread alone, independent of any wait for the frame cap.
        const auto Us=[](double Seconds){return FMath::RoundToInt32(Seconds*1000000.);};
        const int32 Elapsed=Us(FPlatformTime::Seconds()-R.PreviousTime);
        const TCHAR* Label=Tennis.History.LineView() ? TEXT("Call") :
            Tennis.History.Active() ? TEXT("Replay") :
            Tennis.ReactionSide()>=0 ? TEXT("Reaction") :
            Tennis.Game.State==Harbour::Phase::Point ? TEXT("End") : TEXT("Court");
        const auto& Cost=View->PlayerTiming;
        R.FrameCosts.Add(FHarbourReel::FrameCost{Label,Elapsed,Tennis.Game.Hits,
                         Us(Cost.Body),Us(Cost.Clothing),Us(Cost.Face),AppliedStep});
    }
    if (!R.Timing && R.Frame%R.Stride==0)
    {
        const auto Filename=FString::Printf(TEXT("BP%06d.%s"),R.Frame/R.Stride,R.Bitmap ? TEXT("bmp") : TEXT("png"));
        FScreenshotRequest::RequestScreenshot(R.Folder/Filename,true,false);
    }
    ++R.Frame;
}
