#include "HarbourGameMode.h"
#include "MatchCamera.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "HarbourCourt.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

// Exercise the real save path under Saved/TourCheck, with the same buttons
// that a mouse sees. The test never reads or writes the user's saves.
void AHarbourGameMode::RunTourTest()
{
    using Action=Harbour::MenuAction;
    constexpr int32 Interval=14;
    const int32 Scene=TourFrame/Interval,Frame=TourFrame%Interval;
    const TCHAR* Images[]={TEXT("Draw"),TEXT("OpeningPoint"),TEXT("Continue"),TEXT("Load"),
        TEXT("Resumed"),TEXT("Paused"),TEXT("Quarterfinal"),TEXT("Semifinal"),
        TEXT("Final"),TEXT("Champion"),TEXT("Trophy"),TEXT("Wide"),TEXT("Low"),TEXT("Sky"),
        TEXT("Crowd"),TEXT("Officials"),TEXT("Stands"),TEXT("Clap"),TEXT("Chair")};
    bool Pass=bDiagnosticMode;
    if (!Pass || Scene>=UE_ARRAY_COUNT(Images))
    {
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_TOUR %s"),Pass?TEXT("PASS"):TEXT("FAIL"));
        FinishDiagnostics(Pass,TEXT("TOUR"));
        return;
    }
    if (Frame==0)
    {
        const auto click=[&](Action Which)
        {
            int32 W=0,H=0;
            GetWorld()->GetFirstPlayerController()->GetViewportSize(W,H);
            const Harbour::MenuLayout Layout(Tennis,W,H);
            const auto R=Layout[Which];
            const auto Target=Layout.HitTest((R.X+R.W*.5f)*Layout.Scale,(R.Y+R.H*.5f)*Layout.Scale);
            if (Target.Action!=Which) Pass=false;
            Harbour::Controls Keys;
            Target.Apply(Keys,Tennis.Setup,true);
            Tennis.Update(Keys,Harbour::Session::Step);
        };
        auto& G=Tennis.Game;
        const auto Victory=[&]()
        {
            // Put a best-of-three match one point from its conclusion.
            G.Sets[0]=1;
            G.Completed[0][0]=6; G.Completed[0][1]=3;
            G.Games[0]=5; G.Games[1]=2;
            G.Score[0]=3; G.Score[1]=0;
            G.ResetPoint();
            G.Hits=2;
            G.Point(0);
            Tennis.RecordFinish();
            SaveRecords();
            Pass&=G.State==Harbour::Phase::Finished && !Tennis.SaveError;
        };
        switch (Scene)
        {
        case 0:
            bSaveRecords=true;
            Tennis.Load(661273);
            Tennis.Setup.Options={2,4,1,2,3,int(Harbour::Event::Cup)};
            click(Action::Accept);
            Pass&=Tennis.ShowingDraw();
            break;
        case 1:
            click(Action::Accept);
            for (int32 I=0;I<24;++I) G.Award(0);
            for (int32 I=0;I<8;++I) G.Award(1);
            for (int32 I=0;I<5;++I) G.Award(0);
            G.ResetPoint();
            Tennis.WriteCheckpoint();
            SaveRecords();
            Pass&=!Tennis.SaveError;
            break;
        case 2:
            Tennis=Harbour::Session{};
            LastCupRevision=0;
            LoadRecords();
            Pass&=Tennis.HasSavedCup() && Tennis.Lobby && Tennis.SavedCup.Board.Sets[0]==1;
            break;
        case 3:
            click(Action::ResumeCup);
            Pass&=Tennis.Resuming();
            break;
        case 4:
            click(Action::Accept);
            Pass&=G.Sets[0]==1 && G.Games[1]==2 && G.Games[0]==1 && G.Score[0]==1 && G.Points[0]==29;
            break;
        case 5: click(Action::Pause); break;
        case 6: click(Action::Pause); Victory(); break;
        case 7: click(Action::Accept); break;
        case 8: click(Action::Accept); Victory(); click(Action::Accept); break;
        case 9: click(Action::Accept); Victory(); break;
        case 10:
            click(Action::Draw);
            Pass&=Tennis.Cup.Champion()==2 && Tennis.Titles==1 && !Tennis.HasSavedCup();
            break;
        case 11:
            Tennis=Harbour::Session{};
            LoadRecords();
            Pass&=Tennis.Titles==1 && !Tennis.HasSavedCup();
            bSaveRecords=false;
            Tennis.Setup.Options={0,1,0,1,0,0};
            click(Action::Accept);
            break;
        case 12: case 13: click(Action::Camera); break;
        case 14:
            bVenueCloseup=true;
            break;
        case 16:
            bNight=false;
            LightArena();
            break;
        default: break;
        }
        if (!Pass)
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_TOUR FAIL scene %d"),Scene);
            FinishDiagnostics(false,TEXT("TOUR"));
            return;
        }
    }
    Present(1.f/60);
    if (Scene>=14)
    {
        const FVector Eye=Scene==15 ? FVector(-1260.,373.,98.) : Scene==18 ? FVector(196.,372.,167.) : FVector(-385.,705.,366.);
        const FVector Aim=Scene==15 ? FVector(-1810.,600.,100.) : Scene==18 ? FVector(0.,733.,249.) : FVector(-375.,1300.,373.);
        TV->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        auto* Camera=TV->GetCameraComponent();
        Camera->SetFieldOfView(Scene==15 ? 24.f : Scene==18?33.f:44.f);
        Camera->PostProcessSettings.DepthOfFieldFocalDistance=0.f;
        View->WatchPoint(Scene==17,11,1.f/15,false);
    }
#if WITH_EDITOR
    if (!Frame) FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    if (Frame==Interval-2)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Tour%s.png"),Images[Scene]),true,false);
    ++TourFrame;
}
