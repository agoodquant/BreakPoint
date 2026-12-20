#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Exercise the lobby hit target, both introductions and a TV handover
// through the packaged game. The shots at the rail use the same scene
// state so the path of the afternoon shadow is easy to check.
void AHarbourGameMode::RunSolanaTest()
{
    using Harbour::Controls;
    using Harbour::MenuAction;
    using Harbour::Phase;
    constexpr int32 Hold=12;
    const int32 Stage=SolanaFrame/Hold,Frame=SolanaFrame%Hold;
    auto& Game=Tennis.Game;
    auto* PC=GetWorld()->GetFirstPlayerController();
    int32 Width=0,Height=0;
    PC->GetViewportSize(Width,Height);
    const auto Action=[&](const Controls& Keys)
    {
        const bool WasFinal=Tennis.InFinal();
        Tennis.Update(Keys,0);
        SyncFinalLighting(WasFinal);
    };
    const auto Advance=[&](auto Reached)
    {
        for (int Index=0;Index<9600 && !Reached();++Index) Tennis.Update({},Harbour::Session::Step);
        return Reached();
    };
    bool Good=true;
    if (Frame==0)
    {
        Controls Keys;
        switch (Stage)
        {
        case 0:
            Tennis.Camera=2;
            Tennis.Openings=true;
            Tennis.AutoReplays=false;
            Tennis.Options.Values[Harbour::Preferences::Introductions]=1;
            Tennis.Options.Values[Harbour::Preferences::Highlights]=0;
            Tennis.PointerBar=false;
            bNight=true;
            LightArena();
            Good=Tennis.Lobby && !Tennis.InFinal();
            break;
        case 1:
        {
            const Harbour::MenuLayout UI(Tennis,Width,Height);
            const auto Button=UI[MenuAction::Solana];
            const auto Hit=UI.HitTest((Button.X+Button.W*.5f)*UI.Scale,(Button.Y+Button.H*.5f)*UI.Scale);
            Hit.Apply(Keys,Tennis.Setup,true);
            Action(Keys);
            Good=Keys.Solana && Tennis.InFinal() && Game.ClayFinal && Tennis.Introducing() &&
                 !bNight && Advance([&]{return Tennis.Intro>.91f;});
            break;
        }
        case 2:
        case 3:
            Good=Advance([&]{return Tennis.Intro>Harbour::Session::VenueSeconds+
                            Harbour::Session::PlayerSeconds*(Stage-2)+.141f;});
            break;
        case 4:
            Good=Advance([&]{return !Tennis.Introducing();}) && Tennis.MainFeed() && Game.AutoNear &&
                 Game.Players[0].Identity==0 && Game.Players[1].Identity==7;
            break;
        case 5:
            Good=Advance([&]{return Game.State==Phase::Toss && Game.Clock>.54f;});
            break;
        case 6:
            Good=Advance([&]{return Game.Hits>=3 && FMath::Abs(Game.Players[0].VelocityX)>3.f;});
            break;
        case 7:
            // Exercise the late sky without playing a full set on the GPU.
            Game.Afternoon.Ticks=Harbour::SolanaSun::Limit;
            break;
        case 8:
            Keys.Broadcast=true;
            Action(Keys);
            Good=Tennis.TV.Queued() && Game.AutoNear;
            break;
        case 9:
            Good=Advance([&]{return Tennis.TV.Playing();}) && Game.State==Phase::Ready && !Game.AutoNear;
            break;
        case 10:
            Keys.Back=true;
            Action(Keys);
            Good=Tennis.Paused;
            break;
        case 11:
            Keys.Back=true;
            Action(Keys);
            Good=Tennis.Lobby && !Tennis.InFinal() && !Game.ClayFinal && Tennis.Camera==2 && bNight;
            break;
        default:
            FinishDiagnostics(!bClayCamera && !bClaySun,TEXT("SOLANA"));
            return;
        }
    }
    const bool Details=Stage==2 || Stage==3;
    if (Details && (Frame==4 || Frame==8))
    {
        const float Cue=Frame==4 ? .63f : 1.16f;
        Good=Good && Advance([&]{return Tennis.Intro>Harbour::Session::VenueSeconds+
                                  Harbour::Session::PlayerSeconds*(Stage-2)+Cue;});
    }
    Tennis.ReplaySeek=Frame==0 || (Details && (Frame==4 || Frame==8));
    Present(1.f/60);
    if (Details && (Frame==2 || Frame==6))
    {
        const int32 Number=12+(Stage-2)*2+(Frame==6);
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Solana%02d.png"),Number),true,false);
    }
    if (Frame==Hold-3)
    {
        if (Stage==4)
        {
            // This tests the engine projection, including aspect-ratio
            // handling and the offset on tall windows.
            FVector2D NearLine,FarLine;
            const double Picture=FMath::Min(double(Width),Height*16./9.);
            Good=bClayCamera && bClaySun && Picture>0. &&
                PC->ProjectWorldLocationToScreen(FVector(-1188.5,548.5,0.),NearLine) &&
                PC->ProjectWorldLocationToScreen(FVector(1188.5,548.5,0.),FarLine) &&
                FMath::Abs((2.*NearLine.X-Width)/Picture-.626)<.012 &&
                FMath::Abs((2.*FarLine.X-Width)/Picture-.342)<.012 &&
                FMath::Abs((Height-NearLine.Y)/(Picture*9./16.)-.2144)<.012;
        }
        if (Stage==7) Good=Good && ClayLightSecond==Harbour::SolanaSun::Minutes*60;
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Solana%02d.png"),Stage),true,false);
    }
    if (!Good)
    {
        UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_SOLANA stage %d frame %d hits %d"),Stage,Frame,Game.Hits);
        FinishDiagnostics(false,TEXT("SOLANA"));
        return;
    }
    ++SolanaFrame;
}
