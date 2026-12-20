#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "InputKeyEventArgs.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

void AHarbourGameMode::StartDiagnostics()
{
    if (!bDiagnosticMode) return;
    if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointFilm"))) StartReel();
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointPractice"))) PracticeFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointTour"))) TourFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointBroadcast"))) BroadcastFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointSolana"))) SolanaFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointFinalists"))) FinalistFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointVenues"))) VenueFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointRoster"))) RosterFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointStudio"))) StudioFrame=0;
    else if (FParse::Param(FCommandLine::Get(),TEXT("BreakPointViewer"))) ViewerFrame=0;
    else
    {
        TestFrame=0;
#if WITH_EDITOR
        View->SetSurface(Arena,1);
        View->SetSurface(Arena,2);
        View->SetSurface(Arena,Tennis.Game.Surface);
        FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    }
}

void AHarbourGameMode::FinishDiagnostics(bool Passed,const TCHAR* Task)
{
    const auto& G=Tennis.Game;
    Passed=Passed && View->Venue.Complete();
    const FString Work=FString::Printf(TEXT("%s %s | hits %d | sections %d | people %d | heads %d | roster %d | contacts %d | %.1f fps"),
        Task,Passed?TEXT("PASS"):TEXT("FAIL"),G.Hits,Arena->GetNumSections(),Bodies.Num(),
        int32(Heads[0]!=nullptr)+int32(Heads[1]!=nullptr),Harbour::TourSize,ReplayContacts,MeasuredFPS);
    FFileHelper::SaveStringToFile(Work,*(FPaths::ProjectSavedDir()/TEXT("BreakPointChecks.txt")));
    FPlatformMisc::RequestExitWithStatus(false,Passed ? 0 : 1);
}

void AHarbourGameMode::RunRosterTest()
{
    const bool Wardrobe=FParse::Param(FCommandLine::Get(),TEXT("Wardrobe"));
    constexpr int32 Interval=22;
    const int32 Id=RosterFrame/Interval,Frame=RosterFrame%Interval;
    // The portrait baker runs before the card file exists. The normal
    // packaged test also previews both slots, using real menu hit tests.
    const bool ViewGrid=!Wardrobe && !FParse::Param(FCommandLine::Get(),TEXT("PortraitsOnly"));
    const int32 Extra=Id-Harbour::TourSize;
    if (ViewGrid && Extra>=0 && Extra<2)
    {
        if (Frame==0)
        {
            if (Extra==0)
            {
                Harbour::Controls Open;
                Open.Roster=true;
                Open.Slot=0;
                Tennis.Update(Open,0);
            }
            else
            {
                Harbour::Controls Switch;
                Switch.SwitchPlayer=true;
                Tennis.Update(Switch,0);
            }
            const int32 Choice=Extra ? 3 : 0;
            Harbour::MenuLayout Layout(Tennis,1280,720);
            const auto Box=Layout.Card(Choice);
            const auto Target=Layout.HitTest((Box.X+68)*Layout.Scale,(Box.Y+66)*Layout.Scale);
            Harbour::Controls Select;
            Target.Apply(Select,Tennis.Setup,true);
            Tennis.Update(Select,0);
            const auto* PC=GetWorld()->GetFirstPlayerController();
            auto* MenuHud=PC ? Cast<AHarbourHUD>(PC->GetHUD()) : nullptr;
            if (Tennis.Selection.Slot!=Extra || Tennis.Selection.Current()!=Choice ||
                !MenuHud || !MenuHud->PlayerCards())
            {
                UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_ROSTER FAIL gallery %d"),Extra);
                FinishDiagnostics(false,TEXT("ROSTER"));
                return;
            }
        }
        Present(1.f/60);
        if (Frame==Interval-4)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
                FString::Printf(TEXT("HarbourSelect%d.png"),Extra),true,false);
        ++RosterFrame;
        return;
    }
    if (Id>=Harbour::TourSize)
    {
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_ROSTER PASS %d athletes"),Harbour::TourSize);
        FinishDiagnostics(true,TEXT("ROSTER"));
        return;
    }
    if (Frame==0)
    {
        Tennis.Setup.Cursor=Id%2 ? Harbour::Settings::Rival : Harbour::Settings::Style;
        Tennis.Setup.Options[Tennis.Setup.Cursor]=Id;
        Tennis.Setup.Apply(Tennis.Game);
        if (Wardrobe)
        {
            Tennis.Lobby=false;
            bVenueCloseup=true;
            Tennis.Intro=Harbour::Session::VenueSeconds+.598f+(Id%2)*Harbour::Session::PlayerSeconds;
        }
        // Use an open-eye frame for the roster portrait. The separate blink
        // and tracking checks still run with the natural expression clock.
        using Focus=Harbour::PlayerFocus;
        View->Time=0;
        const float capture=Focus::Clock((Interval-3)/60.f,Id,Id%2!=0);
        if (Focus::BlinkAt(capture)>.03f) View->Time=.617f;
    }
    Present(1.f/60);
    if (Frame==0)
    {
#if WITH_EDITOR
        FAssetCompilingManager::Get().FinishAllCompilation();
#endif
        const int32 Slot=Id%2;
        if (!Heads[Slot] || PlayerIds[Slot]!=Id || View->Bodies[Slot].Skin.Vertices.empty())
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_ROSTER FAIL player %d"),Id);
            FinishDiagnostics(false,TEXT("ROSTER"));
            return;
        }
    }
    if (Frame==Interval-4)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Harbour%s%02d.png"),Wardrobe?TEXT("Kit"):TEXT("Player"),Id),Wardrobe || ViewGrid,false);
    ++RosterFrame;
}

// Drive the same input path as a player, one fixed simulation step per frame.
// A packaged game accepts this route only with the explicit verification flag.
void AHarbourGameMode::RunCourtTest(APlayerController* PC)
{
    auto& G=Tennis.Game;
    // Hold the fourth contact for a second capture under the alternate
    // lighting. The match simulation stays frozen for a direct comparison.
    constexpr int32 TraceStart=1031,TraceFrames=36;
    if (TestFrame>=TraceStart && TestFrame<TraceStart+TraceFrames)
    {
        // Visit the four impacts in the same recorded rally, then close
        // the analysis before checking ordinary replay and line calls.
        const int32 Frame=TestFrame-TraceStart;
        Harbour::Controls Keys;
        if (Frame==0) Keys.Review=true;
        if (Frame==1)
        {
            const Harbour::MenuLayout Menu(Tennis,1280,720);
            const auto& Button=Menu[Harbour::MenuAction::Trace];
            const auto Target=Menu.HitTest((Button.X+.5f*Button.W)*Menu.Scale,(Button.Y+.5f*Button.H)*Menu.Scale);
            Target.Apply(Keys,Tennis.Setup,true);
        }
        Keys.NextHit=Frame==9 || Frame==17 || Frame==25;
        Keys.NextBounce=Frame==33;
        Keys.Back=Frame==35;
        Tennis.Update(Keys,0);
        Present(0);
        const auto& Trace=Tennis.Analysis;
        if (Frame>0 && Frame<=32)
        {
            const int32 Hit=(Frame-1)/8;
            const auto& At=Tennis.History.Read(G);
            const Harbour::Vec Centre{At.Ball.X,At.Ball.Y,At.Ball.Z};
            if (!Trace.InRange() || !Tennis.History.Frozen() || At.Hits!=Hit+1 || G.Hits!=4 ||
                Trace.Hitter!=PreviousSubject || Trace.Seconds()!=0 ||
                (Trace.Measure(Trace.Now).Strings-Centre).Length()>.019f)
            {
                UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_PATHS FAIL hit %d"),Hit);
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
            if (Frame%8==0)
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
                    FString::Printf(TEXT("HarbourPaths%d.png"),Hit+1),true,false);
        }
        if (Frame==35)
        {
            if (Tennis.History.Active() || Trace.Active() || G.Hits!=4)
            {
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_PATHS PASS"));
        }
        ++TestFrame;
        return;
    }
    if (TestFrame>=TraceStart+TraceFrames)
    {
        const int32 ReplayFrame=TestFrame-TraceFrames;
        Harbour::Controls Review;
        Review.Review=ReplayFrame==1031;
        Review.NextHit=ReplayFrame==1115;
        Review.NextBounce=ReplayFrame==1121;
        Review.Zoom=ReplayFrame==1123 ? 1.f : ReplayFrame==1134 ? 8.f : 0.f;
        Review.Pause=ReplayFrame==1135;
        Review.ResetLens=ReplayFrame==1136;
        // One recorded sample per render frame, including the impact frame.
        constexpr float FrameDuration=1.f/72;
        Tennis.Update(Review,FrameDuration);
        const int32 OriginalSurface=G.Surface;
        if (ReplayFrame>=1124 && ReplayFrame<=1129) G.Surface=ReplayFrame<=1126?1:2;
        Present(FrameDuration);
        G.Surface=OriginalSurface;
        if (ReplayFrame==1126 || ReplayFrame==1129)
        {
            if (Ground->GetNumSections()<2)
            {
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
                (ReplayFrame==1126 ? TEXT("HarbourClayCall.png") : TEXT("HarbourGrassCall.png")),true,false);
        }
        if (!Tennis.History.Active() || ReplayFrame>2030)
        {
            const bool Passed=(!FParse::Param(FCommandLine::Get(),TEXT("BreakPointVerify")) ||
                (Heads[0] && Heads[1] && View->Expressions[0].HairSection!=INDEX_NONE && View->Expressions[1].HairSection!=INDEX_NONE)) &&
                ReplayContacts==4 && G.Hits==4 && !Tennis.History.Active();
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_REPLAY %s contacts=%d"),Passed ? TEXT("PASS") : TEXT("FAIL"),ReplayContacts);
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SMOKE %s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
            FinishDiagnostics(Passed,TEXT("MATCH"));
            return;
        }
        const auto Sample=Tennis.History.Read(G);
        if (ReplayFrame>=1115 && ReplayFrame<=1120)
        {
            if (!Tennis.History.Frozen() || Sample.Hits!=1 || Sample.Players[Sample.Server].MotionTime!=0.f)
            {
                UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FREEZE FAIL"));
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
            if (ReplayFrame==1120)
            {
                UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_FREEZE PASS"));
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourImpact.png"),true,false);
            }
        }
        if (ReplayFrame==1134)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourCloseBall.png"),true,false);
        if (ReplayFrame==1133)
        {
            if (!Tennis.History.LineView() || !Tennis.History.Frozen() ||
                !Sample.Response.Landing.Judged || Sample.Ball.Y!=Harbour::BallMotion::Radius)
            {
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_BOUNCE PASS"));
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourCall.png"),true,false);
        }
        if (Sample.Hits>ReplayContacts)
        {
            if (PreviousSubject!=(Sample.Server^(ReplayContacts&1)))
            {
                UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_REPLAY wrong player at hit %d"),Sample.Hits);
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
            ++ReplayContacts;
            const TCHAR* Frame=ReplayContacts==1 ? TEXT("Serve") : ReplayContacts==2 ? TEXT("Return") :
                ReplayContacts==3 ? TEXT("Replay") : TEXT("Drive");
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Harbour%s.png"),Frame),true,false);
        }
        if (ReplayFrame==1109)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourWindup.png"),true,false);
        ++TestFrame;
        return;
    }
    if (TestFrame>=1000)
    {
        if (TestFrame==1000 || TestFrame==1002 || TestFrame==1005 || TestFrame==1007)
        {
            Harbour::Controls Info;
            Info.ShotMap=TestFrame==1000 || TestFrame==1005;
            Info.Adjust=TestFrame==1002 ? 1 : 0;
            Info.Stats=TestFrame==1007;
            Tennis.Update(Info,0);
            if (TestFrame==1000 && (!Tennis.Mapping || G.Journal.Count()<2))
            {
                UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_MAP FAIL"));
                FinishDiagnostics(false,TEXT("MATCH"));
                return;
            }
        }
        if (TestFrame==1001 || TestFrame==1004 || TestFrame==1006)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
                (TestFrame==1001?TEXT("HarbourMap.png"):TestFrame==1004?TEXT("HarbourPlacement.png"):TEXT("HarbourStats.png")),true,false);
        if (TestFrame==1002)
        {
            bNight=false;
            LightArena();
        }
        // Reframe the same frozen exchange on each court. Swapping just
        // the material leaves the previous venue's camera and sun active.
        if (TestFrame==1003 || TestFrame==1012 || TestFrame==1021)
        {
            const int SavedSurface=G.Surface;
            G.Surface=TestFrame==1003 ? 1 : TestFrame==1012 ? 2 : SavedSurface;
            Present(0.f);
            G.Surface=SavedSurface;
        }
        if (TestFrame==1011)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourClay.png"),true,false);
        if (TestFrame==1020)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourGrass.png"),true,false);
        if (TestFrame==1026)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourDay.png"),true,false);
        ++TestFrame;
        return;
    }
    Harbour::Controls Keys;
    // Send real controller events one tick before polling the button edge.
    // Only the viewport coordinates are supplied directly for offscreen play.
    using Action=Harbour::MenuAction;
    Hover={};
    const Harbour::MenuLayout Layout(Tennis,1280,720);
    struct TestClick { int32 Frame; Action Id; };
    constexpr TestClick Clicks[]={{17,Action::Configure},{19,Action::Preset30},{21,Action::Preset30},{23,Action::Back},
                                  {30,Action::Accept},{33,Action::Pause},{38,Action::Help},
                                  {42,Action::Back},{46,Action::Pause}};
    auto Pointer=[&](Action Id)
    {
        const auto& Area=Layout[Id];
        Hover=ReadPointer(PC,Layout,(Area.X+Area.W/2)*Layout.Scale,(Area.Y+Area.H/2)*Layout.Scale,Tennis.Setup,Keys);
    };
    if (TestFrame==24) Pointer(Action::Accept);
    if (TestFrame==35) Pointer(Action::Help);
    for (const auto& Click:Clicks)
    {
        if (TestFrame==Click.Frame-1)
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Pressed,1.f));
        if (TestFrame==Click.Frame)
        {
            Pointer(Click.Id);
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Released,0.f));
        }
    }
    if (TestFrame==60) Keys.Flat=true;
    if (G.State==Harbour::Phase::Toss) Keys.Flat=G.Toss()<G.IdealRelease();
    if (G.Hits==2)
    {
        const auto& P=G.Players[0];
        float Gap=G.TargetX-Harbour::Sign(G.TargetX)*.5f-P.X;
        Keys.Flat=G.ball.Z-P.Z<1.5f;
        if (!Keys.Flat && FMath::Abs(Gap)>.12f) Keys.Horizontal=float(Harbour::Sign(Gap));
    }
    const auto Events=Tennis.Update(Keys,Harbour::Session::Step);
    if ((TestFrame==20 && (!Tennis.Options.Shown || Tennis.Options.MaxFPS()!=30 || !Tennis.Options.CanUndoPreset())) ||
        (TestFrame==23 && (Tennis.Options.Shown || Tennis.Options.CanUndoPreset())) ||
        (TestFrame==24 && (!PC->ShouldShowMouseCursor() || PC->CurrentMouseCursor!=EMouseCursor::Hand)) ||
        (TestFrame==30 && Tennis.Lobby) || (TestFrame==35 && !Tennis.Paused) ||
        (TestFrame==40 && !Tennis.Help) || (TestFrame==43 && (Tennis.Help || !Tennis.Paused)) ||
        (TestFrame==48 && (Tennis.Paused || Tennis.Lobby || Tennis.Help)))
    {
        UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_POINTER FAIL frame=%d"),TestFrame);
        FinishDiagnostics(false,TEXT("MATCH"));
        return;
    }
    if (TestFrame==162 || TestFrame==220)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(TestFrame==162?TEXT("HarbourRelease.png"):TEXT("HarbourTiming.png")),true,false);
    if (TestFrame==20)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourOptions.png"),true,false);
    if (TestFrame==48) UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_POINTER PASS"));
    // Render one complete lid closure in the same setup camera as the open eyes.
    if (TestFrame==5) View->Time=1.585f;
    if (TestFrame==15) View->Time=0;
    Present(Harbour::Session::Step);
    if (TestFrame==12 && Heads[0])
    {
        const auto& Focus=View->Expressions[0].Focus;
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_BLINK %.3f"),Focus.Blink);
        if (!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourBlink.png"),true,false);
    }
    if (Events.Contact) UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_CONTACT %d"),G.Hits);
    if (TestFrame==24 || TestFrame==35 || TestFrame==40 || TestFrame==54 || TestFrame==102 || (Events.Contact && G.Hits==3))
    {
        const TCHAR* Shot=TestFrame==24 ? TEXT("Menu") : TestFrame==35 ? TEXT("Pause") :
            TestFrame==40 ? TEXT("Help") : TestFrame==54 ? TEXT("Court") :
            TestFrame==102 ? TEXT("Toss") : TEXT("Block");
        if (!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Harbour%s.png"),Shot),true,false);
    }
    if (++TestFrame>960 || G.Hits>=4)
    {
        bool Passed=G.Hits>=4 && Arena->GetNumSections()>0 && Bodies.Num()==2 &&
            Bodies[0]->GetNumSections()>0 && Bodies[1]->GetNumSections()>0 && Ball->GetStaticMesh();
        if (Passed && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("HarbourNight.png"),true,false);
            TestFrame=1000;
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SMOKE %s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
        FinishDiagnostics(Passed,TEXT("MATCH"));
    }
}


// A fixed set of calibration poses for reviewing footwork, apparel and
// hand placement in the same renderer as the broadcast replays.
void AHarbourGameMode::RunStudio()
{
    using Harbour::Stroke;
    struct Play {int Profile,Motion; Stroke Shot; float Side,Height,Depth; bool Night;};
    constexpr Play Clips[]={
        {0,0,Stroke::Drive,.17f,2.64f,.255f,true},
        {2,0,Stroke::Drive,.17f,2.64f,.255f,false},
        {0,2,Stroke::Drive,-.85f,1.04f,.56f,false},
        {1,2,Stroke::Topspin,-.77f,.92f,.40f,true},
        {0,1,Stroke::Drive,.78f,1.13f,.38f,true},
        {3,1,Stroke::Topspin,.92f,1.31f,.42f,false},
        {4,2,Stroke::Slice,-1.17f,.58f,.34f,false},
        {6,1,Stroke::Drive,1.36f,.41f,.29f,false},
        {8,2,Stroke::Drive,-1.05f,1.09f,.43f,true}
    };
    constexpr float Times[]={-.41f,-.248f,-.157f,-.095f,-.048f,0,.042f,.079f,.153f,.264f,.416f};
    constexpr int32 Hold=5;
    int32 Shot=StudioFrame/(Hold*UE_ARRAY_COUNT(Times));
    int32 Mark=StudioFrame/Hold%UE_ARRAY_COUNT(Times);
    if (Shot>=int32(UE_ARRAY_COUNT(Clips)))
    {
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_STUDIO PASS"));
        FinishDiagnostics(true,TEXT("STUDIO"));
        return;
    }
    auto& G=Tennis.Game;
    auto Clip=Clips[Shot];
    const float When=Times[Mark];
    if (bNight!=Clip.Night)
    {
        bNight=Clip.Night;
        LightArena();
    }
    Tennis.Lobby=false;
    G.Surface=Shot%3;
    G.Hits=Clip.Motion==0 ? 0 : 2;
    G.State=Harbour::Phase::InPlay;
    G.Server=0;
    auto& P=G.Players[0];
    P=Harbour::Player::Select(Clip.Profile);
    P.Z=-11.36f;
    P.Motion=Clip.Motion;
    P.Slice=Clip.Shot==Stroke::Slice;
    P.Swing=Clip.Shot;
    P.HitWidth=FMath::Abs(Clip.Side);
    P.HitDepth=Clip.Depth;
    P.HitHeight=Clip.Height;
    // Run into the sample with the same fixed-timestep winding as match
    // play. Capturing an isolated pose would lose the preceding hand roll.
    for (int32 Lead=32;Lead>=0;--Lead)
    {
        P.SwingTime=When-Lead*Harbour::Session::Step;
        P.MotionTime=P.SwingTime/(P.SwingTime<0 ? (!P.Motion ? Harbour::ServePath::Duration(P.Delivery):.56f)
            : P.FollowTime());
        P.ServingStance=Clip.Motion==0 && P.SwingTime<0;
        if (Tennis.MotionRig) Harbour::BodyPose::Record(*Tennis.MotionRig,P);
    }
    if (!P.Motion && When<=0) G.PlaceToss(1+P.MotionTime);
    else
    {
        const float T=FMath::Abs(When);
        G.ball=Harbour::BallMotion{P.Hand*Clip.Side+T*2.f,Clip.Height+When*1.26f-4.9f*T*T,
                                   P.Z+Clip.Depth+(When<0?15.f:29.f)*T};
    }
    Present(1.f/60);
    if (StudioFrame%Hold==Hold-1)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Study%02d_%02d.png"),Shot,Mark),false,false);
    }
    ++StudioFrame;
}

void AHarbourGameMode::RunVenueTest()
{
    constexpr int32 Hold=13,Angles=6;
    int32 Venue=VenueFrame/(Hold*Angles),Mark=VenueFrame/Hold%Angles;
    auto& G=Tennis.Game;
    if (Venue>=3)
    {
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_VENUES PASS"));
        FinishDiagnostics(true,TEXT("VENUES"));
        return;
    }
    if (VenueFrame%(Hold*Angles)==0)
    {
        Tennis.Lobby=true;
        Tennis.Openings=true;
        Tennis.Setup.Options[Harbour::Settings::Court]=Venue;
        Tennis.Setup.Options[Harbour::Settings::Style]=Venue*3;
        Tennis.Setup.Options[Harbour::Settings::Rival]=Venue*3+1;
        Tennis.Load(391);
        Tennis.Setup.Cursor=Harbour::Settings::Court;
    }
    if (Mark==1 && Tennis.Lobby)
    {
        Harbour::Controls Choose;
        Choose.Accept=true;
        Tennis.Update(Choose,.016f);
    }
    const bool Night=Mark==2;
    if (Night!=bNight)
    {
        bNight=Night;
        LightArena();
    }
    if (Mark!=0)
    {
        constexpr float Times[]={-1,.57f,1.49f,2.91f,4.37f,-1.f};
        Tennis.Intro=Times[Mark];
        if (Mark==5)
        {
            G.State=Harbour::Phase::Point;
            G.Clock=.17f;
            G.Hits=7;
            if (Venue>0)
            {
                const auto& P=G.Players[0];
                G.Response.Shoes[0].Start(P.X,P.Z,7.27f,.72f);
                G.Response.Shoes[0].Age=.109f;
            }
        }
    }
    Present(.042f);
    if (VenueFrame%Hold==Hold-1)
    {
        if (!View->Venue.Complete() || View->Surface!=Venue || (Mark==5 && View->CrowdResponse<.78f))
        {
            FinishDiagnostics(false,TEXT("VENUES"));
            return;
        }
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Location%d_%d.png"),Venue,Mark),true,false);
    }
    ++VenueFrame;
}
