#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "MatchFootage.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

// This check drives real rallies into the automatic director. The manual
// replay and the score check after the cut use the exact same live session.
void AHarbourGameMode::RunBroadcastTest()
{
    constexpr int32 Cuts[]={0,1,2,9};
    constexpr int32 Period=133;
    constexpr float Step=1.f/48;
    const int32 Clip=BroadcastFrame/Period;
    const int32 Frame=BroadcastFrame%Period;
    if (Clip>=int32(UE_ARRAY_COUNT(Cuts)))
    {
        const bool Good=ReplayContacts==UE_ARRAY_COUNT(Cuts) && bCheckedLine;
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_BROADCAST %s"),Good?TEXT("PASS"):TEXT("FAIL"));
        FinishDiagnostics(Good,TEXT("BROADCAST"));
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
        const auto Events=Tennis.Update({},Step);
        Present(Step);
        if (Frame==22) Capture(TEXT("Turn"));
        if (Events.ReplayHit)
        {
            ++ReplayContacts;
            Capture(TEXT("Impact"));
        }
        if (Frame==90) Capture(TEXT("Finish"));
        if (Events.ReplayBounce && Scene.Line) bCheckedLine=true;
        if (Frame==Period-3 && Tennis.History.LineView()) Capture(TEXT("Call"));
        if (Frame==Period-1)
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
    }
    ++BroadcastFrame;
}
