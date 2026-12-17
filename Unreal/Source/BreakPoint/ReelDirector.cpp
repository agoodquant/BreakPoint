#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "AudioTrack.h"
#include "MatchFootage.h"
#include "MatchStands.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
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
    static constexpr int32 MatchCount=UE_ARRAY_COUNT(Harbour::FilmCuts);
    static constexpr int32 LastCut=MatchCount+UE_ARRAY_COUNT(Harbour::StudyCuts)-1;
    static constexpr int32 FreezeTicks=48;
    int32 FreezeFrom=-1;
    bool IsStudy() const {return Clip>=MatchCount;}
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
    const Harbour::MatchCut& Shot() const {return Harbour::FilmCuts[Clip];}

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
        return Window.Player==INDEX_NONE ? After>=210 : SimTick>=Window.LastTick;
    }

    bool Save() const
    {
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
    LoadMatchStands(R.Sound);
    R.Clip=Id;
    R.Through=FMath::Clamp(Through,Id,Last);
    R.Stride=Stride;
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
        if (!Shot.Locate(R.Window)) { FinishDiagnostics(false,TEXT("FILM")); return; }
        FeaturedPlayer=R.Window.Player;
        bFeaturedSmash=R.Window.Overhead;
        bNight=Shot.Night;
        LightArena();
        Tennis.Lobby=true;
        Tennis.Openings=Id==0;
        Tennis.PointerBar=false;
        Tennis.Camera=Shot.Camera;
        Tennis.Setup.Cursor=Harbour::Settings::Style;
        Harbour::MatchPilot::Select(Tennis,Shot.Surface,Shot.Variation);
        Harbour::Controls Accept;
        Accept.Accept=true;
        Tennis.Update(Accept,0);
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
    if (R.Warm++<16) {Present(0);return;}
    if (R.Finished() || R.SimTick>=4800)
    {
        const bool Passed=R.Save();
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
        else if (Tick%Rate==0)
        {
            Events=R.Advance(Tennis,Keys);
            if (Events.Point) R.After=0;
            else if (R.After>=0) ++R.After;
        }
        R.Sound.Tick(Tick,Tennis,Keys,Events);
    }
    Present(1.f/(60*Rate));
    if (R.Frame%R.Stride==0)
    {
        const auto Filename=FString::Printf(TEXT("BP%06d.png"),R.Frame/R.Stride);
        FScreenshotRequest::RequestScreenshot(R.Folder/Filename,true,false);
    }
    ++R.Frame;
}
