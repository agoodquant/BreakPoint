#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

// The control path is the same one a player gets from F4. Each interval
// spans a full 120 Hz feed, with pauses that cover different camera views.
void AHarbourGameMode::RunViewerTest()
{
    constexpr int32 Hold=7;
    constexpr int32 Steps[]={-28,-12,-5,0,5,13,24,35};
    constexpr int32 Players[]={0,3,0,4,11,5,1,9,2,3,4,5,6,3,0,9,1};
    static_assert(UE_ARRAY_COUNT(Players)==Harbour::StrokeStudio::Count);
    constexpr int32 Marks=UE_ARRAY_COUNT(Steps);
    constexpr int32 Pairs[]={2,1,8,10,7,12,13,14,15,16};
    constexpr int32 Others[]={1,0,0,3,7,1,0,3,0,3};
    static_assert(UE_ARRAY_COUNT(Pairs)==UE_ARRAY_COUNT(Others));
    constexpr int32 Variations[]={0,2,4,5,6,8,10,12,13,14,15,16};
    constexpr int32 Solo=Harbour::StrokeStudio::Count;
    constexpr int32 Dual=Solo+int32(UE_ARRAY_COUNT(Pairs));
    if (ViewerFrame==0 && FParse::Param(FCommandLine::Get(),TEXT("BPPairsOnly")))
        ViewerFrame=Solo*Marks*Hold;
    const int32 Cycle=ViewerFrame/(Marks*Hold);
    const bool Paired=Cycle>=Solo;
    const bool ByShot=Cycle>=Dual;
    const int32 Mark=ViewerFrame/Hold%Marks;
    const int32 Phase=ViewerFrame%Hold;
    if (Cycle>=Dual+int32(UE_ARRAY_COUNT(Variations)))
    {
        Harbour::Controls Exit;
        Exit.Back=true;
        Tennis.Update(Exit,0);
        Present(0);
        const bool Passed=Tennis.Lobby && !Tennis.Studio.Active() && !Tennis.Partner.Active() &&
            Tennis.Game.Hits==0 && !PartnerBall->IsVisible() && (!PartnerCover || !PartnerCover->IsVisible());
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_VIEWER %s"),Passed?TEXT("PASS"):TEXT("FAIL"));
        FinishDiagnostics(Passed,TEXT("VIEWER"));
        return;
    }
    const int32 Clip=ByShot ? Variations[Cycle-Dual] : Paired ? Pairs[Cycle-Solo] : Cycle;
    // Include the start of a run. Opposite hands start closer in
    // three-quarter and rear views than they are at impact.
    const int32 OffsetTicks=Clip>=13 && Mark==0 ? (Clip==15 ? -37 : -63) : Steps[Mark];
    if (Phase==0)
    {
        if (Mark==0)
        {
            if (Tennis.Studio.Active()) Tennis.Studio.Close();
            const int32 Id=Players[Clip];
            const int32 Rival=Paired && !ByShot ? Others[Cycle-Solo] : (Id+4)%Harbour::TourSize;
            Tennis.Setup.Options={Id,Rival,(Clip/3)%3,2,0,0};
            Tennis.Setup.Cursor=0;
            Tennis.Load(811);
            Tennis.Studio.Index=Clip;
            Harbour::Controls Enter;
            Enter.Studio=true;
            Tennis.Update(Enter,0);
            if (Paired)
            {
                Harbour::Controls Compare;
                Compare.SwitchPlayer=!ByShot;
                Compare.CompareShot=ByShot;
                Tennis.Update(Compare,0);
            }
            bNight=Clip==1 || Clip==4 || Clip==9;
            LightArena();
        }
        if (!Tennis.Studio.Active() || Tennis.Comparing()!=Paired || Tennis.Studio.Identity()!=Players[Clip] ||
            (Tennis.Mode()==Harbour::Session::Comparison::Shots)!=ByShot)
        {
            FinishDiagnostics(false,TEXT("VIEWER"));
            return;
        }
        const int32 Angle=Mark%4;
        if (Tennis.Studio.Camera!=Angle)
        {
            Harbour::Controls Side;
            Side.Camera=true;
            Tennis.Update(Side,0);
        }
        Harbour::Controls Hit;
        Hit.NextHit=true;
        Hit.Trace=Tennis.Studio.Trace!=(Mark==2 || Mark==4 || Mark==5 || (Mark==3 && (Paired || Clip%2==1)));
        Tennis.Update(Hit,0);
        if (Tennis.Studio.Hidden!=(Mark==6))
        {
            Harbour::Controls Toggle;
            Toggle.Panels=true;
            Tennis.Update(Toggle,0);
        }
        if (OffsetTicks)
        {
            Harbour::Controls Jog;
            Jog.FrameStep=OffsetTicks;
            Tennis.Update(Jog,0);
        }
        if (!Tennis.Studio.Paused || Tennis.Studio.Camera!=Angle ||
            FMath::Abs(Tennis.Studio.Seconds()*120-OffsetTicks)>.001f)
        {
            FinishDiagnostics(false,TEXT("VIEWER"));
            return;
        }
    }
    else Tennis.Update({},1.f/60);
    Present(1.f/60);
    // A valid simulation can still render the menu with a hidden ball.
    // Verify the live component, including its world-space contact point.
    if (OffsetTicks==0 && Phase==Hold-3)
    {
        const auto InPlace=[&](const Harbour::StrokeStudio& Feed,int32 Lane,
                               UStaticMeshComponent* Cover,UProceduralMeshComponent* Fine)
        {
            const auto Scene=Feed.Picture();
            const auto& B=Scene.Ball;
            const auto Offset=Paired ? Tennis.Studio.Lane(Lane) : Harbour::Vec{};
            const bool Regular=Cover && Cover->IsVisible();
            const bool Detail=Fine && Fine->IsVisible();
            if (Regular==Detail || !Scene.Visible || FMath::Abs(Feed.Seconds())>.00001f) return false;
            const FVector Shown=Detail ? Fine->GetComponentLocation() : Cover->GetComponentLocation();
            // The sound and the solver use the launch at the resting bed.
            // The displayed ball is already compressed against bent strings.
            const auto& Hit=Scene.Response.Strings;
            const auto& Flex=View->Rackets[Lane];
            const auto Launch=Harbour::Vec{B.X,B.Y,B.Z}+Offset;
            const auto Spot=Feed.Measure(Feed.Impact).Strings+Offset;
            const Harbour::Vec Centre{float(Shown.Y*.01),float(Shown.Z*.01),float(Shown.X*.01)};
            if (Hit.Hitter!=0 || Hit.Pressure()<.999f || (Launch-Spot).Length()>.002f ||
                (Centre-Launch-Flex.Ball.Shift).Length()>.001f ||
                FMath::Abs(Flex.Ball.Compression-Hit.Flatten())>.0001f) return false;

            const auto& P=Scene.Players[0];
            Harbour::Pose Pose;
            Pose.Sample(View->Athlete.rig,P);
            const auto& Head=Pose.bone[16];
            auto Face=Pose.StringCentre(),Normal=Head.front;
            Flex.Deform({Flex.OffsetX,Harbour::RacketGeometry::Centre+Flex.OffsetY,0},Head,true,Face,Normal);
            const Harbour::Vec Surface=Harbour::Vec{P.X,0,P.Z}+Offset+
                Harbour::Vec{Face.x*P.Hand,Face.y,Face.z}*P.Scale();
            const float Gap=(Centre-Surface).Dot(Flex.Ball.Axis)-
                Harbour::BallMotion::Radius*(1-Flex.Ball.Compression)-Harbour::StringBed::Gauge*P.Scale();
            return FMath::Abs(Gap)<.00008f;
        };
        if (!InPlace(Tennis.Studio,0,Ball,FineBall) ||
            (Paired && !InPlace(Tennis.Partner,1,PartnerBall,PartnerCover)))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_VIEWER missing ball at contact on stroke %d"),Clip);
            FinishDiagnostics(false,TEXT("VIEWER"));
            return;
        }
    }
#if WITH_EDITOR
    if (Mark==0 && Phase==0) FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    if (Phase==Hold-3)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("%s%02d_%02d.png"),ByShot?TEXT("Spin"):Paired?TEXT("Pair"):TEXT("Stroke"),Clip,Mark),true,false);
    ++ViewerFrame;
}
