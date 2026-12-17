#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "PlayerRecords.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

namespace
{
Harbour::Controls DrillInput(const Harbour::Rally& G)
{
    using Drill=Harbour::Exercise;
    using Phase=Harbour::Phase;
    Harbour::Controls K;
    if (G.Practice==Drill::Rise && (G.State==Phase::Ready || G.State==Phase::Toss) &&
        G.CompletedFeeds%2) K.Forward=1;
    if (K.Serving(G))
    {
        K.Flat=G.State==Harbour::Phase::Ready || G.Toss()<G.IdealRelease();
        if (G.State==Phase::Toss)
            K.Horizontal=float(Harbour::Sign(std::round((G.GoalX()+G.side*2.1f)/1.65f)));
    }
    else if (G.State==Harbour::Phase::InPlay && G.Receiver==0)
    {
        const auto& P=G.Players[0];
        if (!P.StrokeSide && G.Incoming.Time-G.age>.516f)
        {
            if (G.Incoming.Short || G.drop) K.Forward=1;
            if (std::abs(G.Incoming.X-P.X)>.91f) K.Horizontal=float(Harbour::Sign(G.Incoming.X-P.X));
            return K;
        }
        if (!G.FromPartner()) K.Spin=true;
        else if (G.Practice==Drill::Touch) K.Drop=true;
        else K.Flat=true;
        if (G.TargetVisible()) K.Horizontal=float(Harbour::Sign(G.GoalX()));
    }
    return K;
}
}

// Complete every drill using only input. Freeze at recurring points in the
// exercise so the same script verifies the HUD and camera after cooking.
void AHarbourGameMode::RunPracticeTest()
{
    constexpr int32 Steps=8,Interval=11,Count=Harbour::PracticeSession::Count;
    const int32 Id=PracticeFrame/(Steps*Interval),Step=PracticeFrame/Interval%Steps;
    const int32 Frame=PracticeFrame%Interval;
    const TCHAR* Label[]={TEXT("Menu"),TEXT("Ready"),TEXT("Cue"),TEXT("Turn"),
        TEXT("Play"),TEXT("Grade"),TEXT("Finish"),TEXT("Stats")};
    using Phase=Harbour::Phase;
    using Records=Harbour::PlayerRecords;
    constexpr float Dt=Harbour::Session::Step;
    if (Id>=Count)
    {
        const auto Data=Records::Encode(Tennis,bNight);
        Harbour::Session Restored;
        bool Light=false;
        const bool Ok=Records::Decode(Restored,Light,Data) && Restored.BestDrills==Tennis.BestDrills &&
            Restored.Setup.Options==Tennis.Setup.Options && Tennis.Matches==0 && Restored.Titles==0 &&
            PracticePassed==Count;
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_PRACTICE %s %d/%d"),Ok?TEXT("PASS"):TEXT("FAIL"),PracticePassed,Count);
        FinishDiagnostics(Ok,TEXT("PRACTICE"));
        return;
    }
    auto& G=Tennis.Game;
    if (!Frame)
    {
        Harbour::Controls K;
        if (Step==0)
        {
            Tennis.Lobby=true;
            Tennis.Setup.Options={3,4,Id%3,1,Id,int(Harbour::Event::Practice)};
            Tennis.Setup.Cursor=Harbour::Settings::Format;
            Tennis.Load(9182+Id);
        }
        else if (Step==1)
        {
            K.Accept=true;
            Tennis.Update(K,Dt);
        }
        else if (Step>=2 && Step<=6)
        {
            for (int Tick=0;Tick<42000 && G.State!=Phase::Finished;++Tick)
            {
                if (Step==2 || Step==3)
                {
                    if (G.Practice==Harbour::Exercise::Serve)
                    {
                        if (G.State==Phase::Toss && G.Toss()>(Step==2?.414f:.86f)) break;
                    }
                    else if (G.State==Phase::InPlay && G.Receiver==0 &&
                        (Step==2 ? G.Incoming.Time-G.age<=G.TurnWindow()-.04f : G.Players[0].HeldTime>.181f)) break;
                }
                if (Step==4 && G.State==Phase::InPlay && G.Hits>=1 &&
                    (G.Practice==Harbour::Exercise::Serve || G.Hits>=2)) break;
                if (Step<=5 && G.State==Phase::Point) break;
                const int Prior=G.CompletedFeeds;
                const auto Cues=Tennis.Update(DrillInput(G),Dt);
                if (Cues.Contact && G.FromPartner() && G.Hits==1 && G.bounces)
                {
                    UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_DRILL %d stale bounce on new feed"),Id);
                    FinishDiagnostics(false,TEXT("PRACTICE"));
                    return;
                }
                if (Prior!=G.CompletedFeeds && G.LastWinner)
                    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_FEED drill=%d ball=%d result=%d hits=%d volley=%d overhead=%d rise=%d error=%.2f"),
                        Id,G.CompletedFeeds,int32(G.Grade),G.Hits,int32(G.LastVolley),int32(G.LastSmash),int32(G.RisingDrive),G.Error);
            }
            if (Step==6)
            {
                UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_DRILL %d score %d/%d best %d streak %d"),
                    Id,G.Goals,G.CompletedFeeds,Tennis.BestDrills[Id],G.BestStreak);
                if (G.State==Phase::Finished && G.Goals>=7 && G.CompletedFeeds==G.Balls &&
                    Tennis.BestDrills[Id]==G.Goals && G.BestStreak>=1) ++PracticePassed;
            }
        }
        else
        {
            K.Stats=true;
            Tennis.Update(K,Dt);
        }
    }
    Present(1.f/60.f);
#if WITH_EDITOR
    if (!Frame && !Step) FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    if (Frame==Interval-3)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("HarbourPractice%d%s.png"),Id,Label[Step]),true,false);
    ++PracticeFrame;
}
