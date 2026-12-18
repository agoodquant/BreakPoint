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
    bool Bitmap=false,Timing=false;
    // Only the benchmark samples wall time. Match steps stay deterministic
    // and disk writes happen after the final sample.
    TArray<int32> FrameMicros;
    double PreviousTime=0,Duration=0;
    double LastCapture=0;
    bool HeardStroke=false;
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
    static constexpr int32 LastCut=LiveStart+UE_ARRAY_COUNT(Harbour::PressureCuts)-1;
    static constexpr int32 FreezeTicks=48;
    int32 FreezeFrom=-1;
    bool IsStudy() const {return Clip>=MatchCount && Clip<LiveStart;}
    void BeginStudy(Harbour::Session& Match)
    {
        const auto& Cut=Harbour::StudyCuts[Clip-MatchCount];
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
        View.Camera=Cut.Camera;
        View.SpeedIndex=Cut.Rate;
        View.Lens={};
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
        return Clip<MatchCount ? Harbour::FilmCuts[Clip] : Harbour::PressureCuts[Clip-LiveStart];
    }

    Harbour::Cues Advance(Harbour::Session& Match,Harbour::Controls& Keys)
    {
        if (Match.Lobby) Keys.Accept=true;
        else if (!Match.Introducing())
        {
            Keys=Harbour::MatchPilot::Play(Match.Game,Shot().Variation);
            ++SimTick;
        }
        return Match.Update(Keys,Harbour::Session::Step);
    }

    bool Finished() const
    {
        if (IsStudy()) return Frame>=StudyFrames;
        if (Shot().Line) return Frame>=149;
        return Window.Player==INDEX_NONE ? After>=210 : Playback.Finished(Shot(),Window);
    }

    bool Save() const
    {
        if (Timing)
        {
            if (FrameMicros.Num()!=Frame || Duration<=0 || SimTick>=4800) return false;
            FString CSV=TEXT("frame,microseconds\n");
            for (int32 I=0;I<Frame;++I)
                CSV.Appendf(TEXT("%d,%d\n"),I+1,FrameMicros[I]);
            return FFileHelper::SaveStringToFile(CSV,*(Folder/TEXT("FrameTimes.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        }
        if (Window.Player!=INDEX_NONE && !HeardStroke) return false;
        if (!IsStudy() && !Shot().Line && !FFileHelper::SaveStringToFile(Contacts,
            *(Folder/TEXT("Contacts.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
        const int32 Count=(Frame+Stride-1)/Stride;
        const auto Wave=Sound.Wave(Count*Stride*2);
        const auto Bytes=MakeArrayView(Wave.data(),int32(Wave.size()));
        const FString Meta=FString::Printf(TEXT("%d %d %d %d\n"),Count,60/Stride,SimTick,Sound.CuesRecorded());
        return SimTick<4800 && Sound.CuesRecorded()>0 &&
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
    if (R.Timing) R.FrameMicros.Reserve(2400);
    else LoadMatchStands(R.Sound);
    R.Clip=Id;
    R.Through=FMath::Clamp(Through,Id,Last);
    R.Stride=Stride;
    R.Bitmap=FParse::Param(FCommandLine::Get(),TEXT("BPFilmBmp"));
    R.Folder=FPaths::ProjectSavedDir()/TEXT("Film")/FString::Printf(TEXT("%02d-%02d"),Id,60/Stride);
    IFileManager::Get().MakeDirectory(*R.Folder,true);
    if (R.IsStudy())
    {
        R.BeginStudy(Tennis);
        if (!Tennis.Studio.Measured()) { FinishDiagnostics(false,TEXT("FILM")); return; }
        FeaturedPlayer=INDEX_NONE;
        bFeaturedSmash=false;
        bNight=Harbour::StudyCuts[Id-R.MatchCount].Night;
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
        Tennis.Openings=Id==0;
        Tennis.PointerBar=false;
        Tennis.Camera=FParse::Param(FCommandLine::Get(),TEXT("BPTrack")) ?
            Harbour::BaselineLens::Tracking : Shot.Camera;
        Tennis.Setup.Cursor=Harbour::Settings::Style;
        Harbour::MatchPilot::Select(Tennis,Shot.Surface,Shot.Variation);
        Harbour::Controls Accept;
        Accept.Accept=true;
        Tennis.Update(Accept,0);
        Tennis.CourtOnly=FParse::Param(FCommandLine::Get(),TEXT("BPCourtOnly"));
        // The close-up and its parent rally must share the lead-in so
        // the incoming flight, pose and sound match at the cut.
        if (Routine) Tennis.Game.SettleServe();
        while (R.SimTick<R.Window.FirstTick || (Shot.Line && R.After<66))
        {
            Harbour::Controls Keys;
            const auto Event=R.Advance(Tennis,Keys);
            if (Event.Point) R.After=0;
            else if (R.After>=0) ++R.After;
            if (R.SimTick>=4800) { FinishDiagnostics(false,TEXT("FILM")); return; }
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
    if (R.Timing) R.SampleFrame();
    if (R.Finished() || R.SimTick>=4800)
    {
        const bool Passed=R.Save();
        if (Passed && R.Timing)
        {
            MeasuredFPS=R.Frame/R.Duration;
            const int32 Saved=View->WideRows ? View->SavedTriangles : 0;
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
    for (int32 I=0;I<2;++I)
    {
        const int32 Tick=R.Frame*2+I;
        Harbour::Controls Keys;
        Harbour::Cues Events;
        if (R.IsStudy())
        {
            if (R.FreezeFrom>=0)
                Tennis.Studio.Paused=R.Frame>=R.FreezeFrom && R.Frame<R.FreezeFrom+FHarbourReel::FreezeTicks;
            Events=Tennis.Update(Keys,Harbour::Session::Step);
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
        if (!R.Timing)
        {
            R.Sound.Tick(Tick,Tennis,Keys,Events);
            if (Events.Contact) R.NoteStrike(Tick,Tennis.Game);
        }
    }
    if (R.Window.Player!=INDEX_NONE)
    {
        const auto Exposure=R.Playback.Picture(Tennis,R.Shot());
        Present(1.f/(60*Rate),&Exposure);
    }
    else Present(1.f/60);
    if (!R.Timing && R.Frame%R.Stride==0)
    {
        const auto Filename=FString::Printf(TEXT("BP%06d.%s"),R.Frame/R.Stride,R.Bitmap ? TEXT("bmp") : TEXT("png"));
        FScreenshotRequest::RequestScreenshot(R.Folder/Filename,true,false);
    }
    ++R.Frame;
}
