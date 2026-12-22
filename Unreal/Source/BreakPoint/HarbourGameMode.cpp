#include "HarbourGameMode.h"
#include "Misc/App.h"
#include "BaselineLens.h"
#include "MatchCamera.h"
#include "ImpactLens.h"
#include "RacketFeedback.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#include "HarbourCourt.h"
#include "BroadcastLook.h"
#include "SolanaWarmup.h"
#include "PlayerPortrait.h"
#include "HarbourFace.h"
#include "PlayerLook.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/GameUserSettings.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "Modules/ModuleManager.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, BreakPoint, "BreakPoint");

namespace
{
template<class T> T* Attach(AActor* Owner)
{
    T* Component=NewObject<T>(Owner);
    Owner->AddInstanceComponent(Component);
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Owner->GetRootComponent());
    Component->RegisterComponent();
    return Component;
}


Harbour::Controls ReadKeys(APlayerController* PC,const Harbour::Session& Play)
{
    Harbour::Controls K;
    auto Down=[PC](FKey Key){return PC->IsInputKeyDown(Key);};
    auto Tap=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
    auto Axis=[&](FKey Low,FKey High,FKey Stick,FKey PadLow,FKey PadHigh)
    {
        const int Key=int(Down(High) || Down(PadHigh))-int(Down(Low) || Down(PadLow));
        float Value=PC->GetInputAnalogKeyState(Stick);
        return Key!=0 ? float(Key) : FMath::Sign(Value)*FMath::Clamp((FMath::Abs(Value)-.16f)/.84f,0.f,1.f);
    };
    K.Horizontal=Axis(EKeys::A,EKeys::D,EKeys::Gamepad_LeftX,EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right);
    K.Forward=Axis(EKeys::S,EKeys::W,EKeys::Gamepad_LeftY,EKeys::Gamepad_DPad_Down,EKeys::Gamepad_DPad_Up);
    K.Row=int(Tap(EKeys::Down) || Tap(EKeys::S) || Tap(EKeys::Gamepad_DPad_Down))-
          int(Tap(EKeys::Up) || Tap(EKeys::W) || Tap(EKeys::Gamepad_DPad_Up));
    K.Adjust=int(Tap(EKeys::Right) || Tap(EKeys::D) || Tap(EKeys::Gamepad_DPad_Right))-
             int(Tap(EKeys::Left) || Tap(EKeys::A) || Tap(EKeys::Gamepad_DPad_Left));
    bool Menu=Play.Lobby || Play.ShowingDraw() || Play.Options.Shown || Play.Introducing() || Play.Paused || Play.Help || Play.ConfirmExit || Play.Stats ||
              (Play.Viewing.Active() && !Play.Viewing.Live() && Play.Viewing.Stage!=Harbour::PointView::Finish::Ready) ||
              Play.History.Active() || Play.Game.State==Harbour::Phase::Finished;
    K.Flat=Down(EKeys::H) || (!Menu && Down(EKeys::Gamepad_FaceButton_Bottom));
    const bool PadKick=!Menu && Down(EKeys::Gamepad_FaceButton_Left);
    K.Spin=Down(EKeys::J) || PadKick;
    K.Slice=Down(EKeys::I) || (!Menu && Down(EKeys::Gamepad_RightShoulder));
    K.Drop=Down(EKeys::K) || (!Menu && Down(EKeys::Gamepad_FaceButton_Right));
    K.Lob=Down(EKeys::L) || (!Menu && Down(EKeys::Gamepad_FaceButton_Top));
    // On a controller, Y still modifies an X serve. RB alone is slice.
    if (PadKick && K.Serving(Play.Game)) K.Slice=K.Lob;
    K.Second.Horizontal=float(int(Down(EKeys::Right))-int(Down(EKeys::Left)));
    K.Second.Forward=float(int(Down(EKeys::Up))-int(Down(EKeys::Down)));
    K.Second.Flat=Down(EKeys::One) || Down(EKeys::NumPadOne);
    K.Second.Spin=Down(EKeys::Two) || Down(EKeys::NumPadTwo);
    K.Second.Drop=Down(EKeys::Three) || Down(EKeys::NumPadThree);
    K.Second.Lob=Down(EKeys::Four) || Down(EKeys::NumPadFour);
    K.Second.Slice=Down(EKeys::Five) || Down(EKeys::NumPadFive);
    K.Accept=Tap(EKeys::Enter) || (Menu && Tap(EKeys::Gamepad_FaceButton_Bottom));
    K.Accept|=(Play.Introducing() || Play.Highlight.Active()) && Tap(EKeys::SpaceBar);
    K.Accept|=Play.Walking() && !Menu && (Tap(EKeys::SpaceBar) || Tap(EKeys::Gamepad_FaceButton_Bottom));
    K.Back=Tap(EKeys::Escape) || Tap(EKeys::BackSpace) || (Menu && Tap(EKeys::Gamepad_FaceButton_Right));
    K.Pause=Tap(EKeys::P) || Tap(EKeys::Gamepad_Special_Right);
    K.Review=Tap(EKeys::R) || Tap(EKeys::Gamepad_Special_Left);
    K.NextHit=Tap(EKeys::N) || ((Play.History.Active() || Play.Inspection.Active()) && Tap(EKeys::Gamepad_RightShoulder));
    K.Track=Tap(EKeys::Q) && !Play.Studio.Active() && !Play.History.Active() && !Play.Lobby;
    if (!Menu) K.Panels=Tap(EKeys::F5) || Tap(EKeys::Gamepad_LeftThumbstick);
    K.Camera=K.Track || Tap(EKeys::C) || Tap(EKeys::Gamepad_LeftShoulder);
    if (!Menu && Play.Game.State==Harbour::Phase::Ready)
        K.NextBounce=Tap(EKeys::B) || Tap(EKeys::Gamepad_RightThumbstick);
    const bool ReplayControls=Play.History.Active() || Play.Studio.Active() ||
        (Play.Viewing.Active() && !Play.Viewing.Trying());
    K.ImpactCam=ReplayControls && (Tap(EKeys::G) || Tap(EKeys::Gamepad_RightTrigger));
    if (ReplayControls)
    {
        const bool Magnify=Tap(EKeys::Equals) || Tap(EKeys::Add);
        const bool Widen=Tap(EKeys::Hyphen) || Tap(EKeys::Subtract);
        K.Zoom=float(int(Magnify)-int(Widen));
    }
    if (Play.History.Active() || Play.Studio.Active())
    {
        K.NextBounce=Tap(EKeys::B) || Tap(EKeys::Gamepad_FaceButton_Top);
        K.ResetLens=Tap(EKeys::Home);
        K.Framing=Tap(EKeys::F);
        K.HandCam=Tap(EKeys::H);
        K.Flat=false;
        K.Pause|=Tap(EKeys::SpaceBar);
        K.PlaybackRate=Tap(EKeys::V) || Tap(EKeys::Gamepad_FaceButton_Left);
        K.FrameStep=K.Adjust*(Down(EKeys::LeftShift)?6:1);
        K.Adjust=0;
        if (Play.Studio.Active())
        {
            K.PlayerCam=Tap(EKeys::Q);
            K.CompareShot=Tap(EKeys::B) || Tap(EKeys::Gamepad_RightThumbstick);
            K.Trace=Tap(EKeys::T) || Tap(EKeys::Gamepad_FaceButton_Top);
            K.Panels=Tap(EKeys::F5) || Tap(EKeys::Gamepad_LeftThumbstick);
        }
        else
        {
            K.Row=0;
            K.PlayerCam=Tap(EKeys::Q) || Tap(EKeys::Gamepad_LeftThumbstick);
            K.Trace=Tap(EKeys::T) || Tap(EKeys::Gamepad_RightThumbstick);
        }
    }
    K.Watch=Tap(EKeys::F6) || (Play.Lobby && Tap(EKeys::Gamepad_LeftThumbstick));
    K.Broadcast=Tap(EKeys::F7) || Tap(EKeys::Gamepad_LeftTrigger);
    K.Solana=Play.Lobby && Tap(EKeys::F9);
    if (Play.Viewing.Active() && !Play.Studio.Active())
    {
        K.Pause|=Tap(EKeys::SpaceBar);
        if (!Play.Viewing.Trying()) K.Review|=Tap(EKeys::Z);
        if (Play.Viewing.Stage==Harbour::PointView::Finish::Ready)
            K.Flat=Down(EKeys::H) || Tap(EKeys::Gamepad_FaceButton_Bottom);
        K.NextHit|=Menu && Tap(EKeys::Gamepad_RightShoulder);
        K.CompareShot|=Tap(EKeys::B) || (Menu && Tap(EKeys::Gamepad_RightThumbstick));
        K.Panels=Tap(EKeys::F5) || Tap(EKeys::Gamepad_LeftThumbstick);
        K.PlaybackRate=Tap(EKeys::V) || Tap(EKeys::Gamepad_FaceButton_Left);
        K.ResetLens=Tap(EKeys::Home);
        K.FrameStep=K.Adjust*(Down(EKeys::LeftShift)?6:1);
        K.Adjust=0;
    }
    K.Studio=Tap(EKeys::F4) || (Play.Lobby && Tap(EKeys::Gamepad_RightShoulder) && !Play.Selection.Open());
    K.Roster=Tap(EKeys::F3) || (Play.Lobby && Tap(EKeys::Gamepad_FaceButton_Left));
    K.SwitchPlayer=Play.Studio.Active() ? (Tap(EKeys::Tab) || Tap(EKeys::Gamepad_LeftShoulder)) :
        Play.Selection.Open() && (Tap(EKeys::Tab) || Tap(EKeys::Gamepad_LeftShoulder) ||
        Tap(EKeys::Gamepad_RightShoulder));
    K.Configure=Tap(EKeys::F2) || (Play.Lobby && Tap(EKeys::Gamepad_Special_Left));
    K.Defaults=Play.Options.Shown && Tap(EKeys::Home);
    K.Preset30=Play.Options.Shown && Tap(EKeys::F8);
    K.Sound=Tap(EKeys::M);
    K.Help=Tap(EKeys::F1);
    K.Lighting=Tap(EKeys::X);
    K.Stats=Tap(EKeys::Tab);
    K.ShotMap=(!ReplayControls && Tap(EKeys::G)) || (Play.Stats && Tap(EKeys::Gamepad_FaceButton_Top));
    K.Draw=!Play.Studio.Active() && !Play.History.Active() && Tap(EKeys::T);
    K.ResumeCup=Tap(EKeys::U) || (Play.Lobby && Tap(EKeys::Gamepad_FaceButton_Top));
    K.Fullscreen=Tap(EKeys::F11);
    return K;
}

UMaterialInterface* LoadPaint(const TCHAR* Name)
{
    return LoadObject<UMaterialInterface>(nullptr,Name,nullptr,LOAD_NoWarn);
}
}

Harbour::MenuTarget AHarbourGameMode::ReadPointer(APlayerController* PC,const Harbour::MenuLayout& Layout,float X,float Y,
                                const Harbour::Settings& Setup,Harbour::Controls& Keys)
{
    const auto Target=Layout.HitTest(X,Y);
    const int Wheel=int(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))-
                    int(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp));
    Target.Apply(Keys,Setup,PC->WasInputKeyJustPressed(EKeys::LeftMouseButton),
                 PC->WasInputKeyJustPressed(EKeys::RightMouseButton),Wheel);
    PC->CurrentMouseCursor=Target.Action==Harbour::MenuAction::None ? EMouseCursor::Default : EMouseCursor::Hand;
    return Target;
}

void AHarbourGameMode::DragReplay(APlayerController* PC,const Harbour::MenuLayout& Layout,float X,float Y,Harbour::Controls& Keys)
{
    using A=Harbour::MenuAction;
    if ((!Tennis.History.Active() && !Tennis.Studio.Active() && !Tennis.Viewing.Active()) ||
        ((Tennis.Viewing.Trying() || Tennis.Highlight.Active()) && !Tennis.Studio.Active()) || Tennis.Help || Layout.Scale<=0)
    {
        bOrbiting=bScrubbing=false;
        return;
    }
    if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        bScrubbing=Hover.Action==A::Timeline;
        bOrbiting=Hover.Action==A::None && (Tennis.Studio.Active() || (Tennis.Viewing.Active() ?
            Tennis.Viewing.Subject()>=0 : Tennis.Courtside || Tennis.History.LineView()));
        GrabX=X; GrabY=Y;
    }
    if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) bOrbiting=bScrubbing=false;
    if (bScrubbing)
    {
        auto Bar=Layout[A::Timeline];
        Keys.Scrub=FMath::Clamp((X/Layout.Scale-Bar.X)/Bar.W,0.f,1.f);
        PC->CurrentMouseCursor=EMouseCursor::ResizeLeftRight;
    }
    if (bOrbiting)
    {
        Keys.Orbit=(GrabX-X)*.0058f/Layout.Scale;
        Keys.Tilt=(Y-GrabY)*.0031f/Layout.Scale;
        GrabX=X; GrabY=Y;
        PC->CurrentMouseCursor=EMouseCursor::GrabHandClosed;
    }
    Keys.Zoom+=float(int(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))-
                    int(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)));
}

AHarbourGameMode::AHarbourGameMode()
{
    Tennis.HasCourtside=true;
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    DefaultPawnClass=nullptr;
    HUDClass=AHarbourHUD::StaticClass();
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Base(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BallMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Paint=Base.Object;
    Sphere=BallMesh.Object;
}

void AHarbourGameMode::BeginPlay()
{
    Super::BeginPlay();
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if (!PC || !Paint || !Sphere) return;
    bDiagnosticMode=FParse::Param(FCommandLine::Get(),TEXT("BreakPointVerify"));
#if !UE_BUILD_SHIPPING
    bDiagnosticMode|=FParse::Param(FCommandLine::Get(),TEXT("BreakPointSmoke")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointRoster")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointVenues")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointFilm")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointBroadcast")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointSolana")) ||
        FParse::Param(FCommandLine::Get(),TEXT("BreakPointTour")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointPractice")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointViewer")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("BreakPointStudio"));
#endif
    Tennis.Openings=!bDiagnosticMode && !FParse::Param(FCommandLine::Get(),TEXT("SkipIntro"));
    Tennis.AutoReplays=!bDiagnosticMode;
    bSaveRecords=!FApp::IsUnattended() && !bDiagnosticMode;
    LoadRecords();
    int32 DisplayW=0,DisplayH=0;
    PC->GetViewportSize(DisplayW,DisplayH);
    if (bDiagnosticMode)
    {
        int32 Override=0;
        FParse::Value(FCommandLine::Get(),TEXT("BPFrameCap="),DiagnosticLimit);
        DiagnosticLimit=FMath::Clamp(DiagnosticLimit,0,240);
        if (FParse::Value(FCommandLine::Get(),TEXT("BPQuality="),Override))
            Tennis.Options.Values[Harbour::Preferences::Quality]=FMath::Clamp(Override,0,2);
        if (FParse::Value(FCommandLine::Get(),TEXT("BPSmooth="),Override))
            Tennis.Options.Values[Harbour::Preferences::Smoothing]=FMath::Clamp(Override,0,1);
    }
    ConfigureGraphics(DisplayW,DisplayH);
    SetActorHiddenInGame(false);
    if (auto* Club=LoadPaint(TEXT("/Game/Harbour/M_Club.M_Club"))) Paint=Club;
    Skin=LoadPaint(TEXT("/Game/Harbour/M_Skin.M_Skin"));
    RacquetPaint=LoadPaint(TEXT("/Game/Harbour/M_Carbon.M_Carbon"));
    if (!RacquetPaint) RacquetPaint=Paint;
    CourtPaint=LoadPaint(TEXT("/Game/Harbour/M_Acrylic.M_Acrylic"));
    Fabric=LoadPaint(TEXT("/Game/Harbour/M_Knit.M_Knit"));
    KitMaterial=LoadPaint(TEXT("/Game/Harbour/M_ProKit.M_ProKit"));
    if (!KitMaterial) KitMaterial=LoadPaint(TEXT("/Game/Harbour/M_MatchKit.M_MatchKit"));
    Arena=Attach<UProceduralMeshComponent>(this);
    Arena->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ground=Attach<UProceduralMeshComponent>(this);
    Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Display=Attach<UProceduralMeshComponent>(this);
    Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Display->SetCastShadow(false);
    Diodes=LoadPaint(TEXT("/Game/Harbour/M_Beacon.M_Beacon"));
    PortraitBackdrop=Attach<UProceduralMeshComponent>(this);
    PlayerPortrait::Build(PortraitBackdrop,LoadPaint(TEXT("/Game/Harbour/M_Topsoil.M_Topsoil")));
    View=MakeShared<FHarbourView>();
    if (!View->Load(Arena,Paint,CourtPaint))
    {
        UE_LOG(LogTemp,Error,TEXT("Break Point could not load the Club and Player assets in Content/Match"));
        View.Reset();
        return;
    }
    Tennis.MotionRig=&View->Athlete.rig;
    for (int32 I=0;I<2;++I)
    {
        auto* Model=Attach<UProceduralMeshComponent>(this);
        Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Model->SetLightingChannels(true,true,false);
        Bodies.Add(Model);
        Heads.Add(nullptr);
        Equip(I,Tennis.Game.Players[I].Identity);
    }
    if (Heads[0])
    {
        PortraitLight=Attach<USpotLightComponent>(this);
        PortraitLight->SetCastShadows(false);
        PortraitLight->SetAttenuationRadius(380.f);
        PortraitLight->SetInnerConeAngle(11.f);
        PortraitLight->SetOuterConeAngle(26.f);
        PortraitLight->bUseInverseSquaredFalloff=false;
        PortraitLight->LightFalloffExponent=1.f;
        PortraitLight->SetIntensity(1.6f);
        PortraitLight->SetLightColor(FLinearColor(1.f,.91f,.79f));
    }
    NearFelt=LoadPaint(TEXT("/Game/Harbour/M_CourtBall.M_CourtBall"));
    auto* Felt=LoadPaint(TEXT("/Game/Harbour/M_LiveFelt.M_LiveFelt"));
    if (!Felt) Felt=LoadPaint(TEXT("/Game/Harbour/M_Felt.M_Felt"));
    auto MakeBall=[&]()
    {
        auto* Model=Attach<UStaticMeshComponent>(this);
        Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Model->SetStaticMesh(Sphere);
        Model->SetWorldScale3D(FVector(2*Harbour::BallMotion::Radius));
        if (Felt) Model->CreateDynamicMaterialInstance(0,Felt);
        else
        {
            auto* Mat=UMaterialInstanceDynamic::Create(Paint,this);
            Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.78f,1.f,.012f,1.f));
            Model->SetMaterial(0,Mat);
        }
        return Model;
    };
    Ball=MakeBall();
    PartnerBall=MakeBall();
    PartnerBall->SetVisibility(false);
    Attach<USkyAtmosphereComponent>(this);
    View->Skyline.Build(Attach<UProceduralMeshComponent>(this));
    Sun=Attach<UDirectionalLightComponent>(this);
    Sun->SetAtmosphereSunLight(true);
    // Concentrate the shadow maps on the playable stadium and its roof.
    Sun->SetDynamicShadowDistanceMovableLight(7520.f);
    Sun->SetDynamicShadowDistanceStationaryLight(7520.f);
    Sun->SetDynamicShadowCascades(4);
    Sun->SetCascadeDistributionExponent(2.16f);
    Sun->SetCascadeTransitionFraction(.16f);
    Sun->SetShadowBias(.398f);
    Sun->SetShadowSlopeBias(.478f);
    Sky=Attach<USkyLightComponent>(this);
    // The directional key carries shadows. The four fixed beams fill the two
    // baselines from opposite corners without four more shadow passes.
    for (int32 Bank=0;Bank<4;++Bank)
    {
        auto* Beam=Attach<USpotLightComponent>(this);
        Beam->SetCastShadows(false);
        const FVector Mount=FFloodlightShadows::Mount(Bank);
        const double X=Mount.X,Y=Mount.Y;
        Beam->SetWorldLocationAndRotation(Mount,(FVector(X*.81,-Y*.13,0.)-Mount).Rotation());
        Beam->SetAttenuationRadius(3030.f);
        Beam->SetInnerConeAngle(21.f);
        Beam->SetOuterConeAngle(58.f);
        Beam->bUseInverseSquaredFalloff=false;
        Beam->LightFalloffExponent=2.f;
        Beam->SetIntensity(2.89f);
        Beam->SetLightColor(Y>0 ? FLinearColor(1.f,.87f,.74f) : FLinearColor(.66f,.83f,1.f));
        Floods.Add(Beam);
    }
    // Back-wall bounce lights separate the far player from the dark stands.
    for (double X : {-1740.,1740.})
    {
        auto* Fill=Attach<USpotLightComponent>(this);
        Fill->SetCastShadows(false);
        FVector Mount(X*.38,0.,655.);
        Fill->SetWorldLocationAndRotation(Mount,(FVector(X,0.,240.)-Mount).Rotation());
        Fill->SetAttenuationRadius(2570.f);
        Fill->SetInnerConeAngle(31.f);
        Fill->SetOuterConeAngle(60.f);
        Fill->bUseInverseSquaredFalloff=false;
        Fill->LightFalloffExponent=1.15f;
        Fill->SetIntensity(1.82f);
        Fill->SetLightColor(FLinearColor(.55f,.76f,1.f));
        Floods.Add(Fill);
    }
    // Narrow, shadow-free back lights separate each player's shoulders
    // from the court, even when the end wall is in deep shade.
    for (double End : {-1.,1.})
    {
        auto* Rim=Attach<USpotLightComponent>(this);
        Rim->SetCastShadows(false);
        FVector Mount(End*1570.,290.,548.);
        Rim->SetWorldLocationAndRotation(Mount,(FVector(End*1030.,-130.,115.)-Mount).Rotation());
        Rim->SetAttenuationRadius(1420.f);
        Rim->SetInnerConeAngle(21.f);
        Rim->SetOuterConeAngle(53.f);
        Rim->bUseInverseSquaredFalloff=false;
        Rim->LightFalloffExponent=2.f;
        Rim->SetLightColor(FLinearColor(1.f,.89f,.79f));
        Rim->SetIntensity(1.6f);
        Floods.Add(Rim);
    }
    LightArena();
    TV=GetWorld()->SpawnActor<AMatchCamera>();
    PC->bAutoManageActiveCameraTarget=false;
    PC->SetViewTarget(TV);
    // Canvas buttons coexist with the player's keyboard controls, even in a rally.
    FInputModeGameAndUI InputMode;
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    InputMode.SetHideCursorDuringCapture(false);
    PC->SetShowMouseCursor(true);
    PC->SetInputMode(InputMode);
    Present(0);
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_READY court=%d players=%d"),Arena->GetNumSections(),Bodies.Num());
    StartDiagnostics();
}

void AHarbourGameMode::Equip(int32 I,int32 Identity)
{
    if (PlayerIds[I]==Identity) return;
    if (Heads[I])
    {
        Heads[I]->DestroyComponent();
        Heads[I]=nullptr;
    }
    UProceduralMeshComponent* Model=Bodies[I];
    Model->ClearAllMeshSections();
    Model->EmptyOverrideMaterials();
    View->Bodies[I]={};
    View->Expressions[I]={};
    PlayerIds[I]=Identity;
    if (FParse::Param(FCommandLine::Get(),TEXT("ClassicPlayers"))) return;
    auto* Head=NewObject<UProceduralMeshComponent>(this);
    Head->SetupAttachment(Model);
    Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto& Expression=View->Expressions[I];
    if (!HarbourFace::Create(Head,Identity,Paint,Expression))
    {
        UE_LOG(LogTemp,Warning,TEXT("Missing athlete data for slot %d"),Identity);
        Head->DestroyComponent();
        return;
    }
    Expression.AttachHair(Head,PlayerLook::Groom(Head,Expression.SkinSection,Identity,KitMaterial));
    if (Harbour::Profile(Identity).Hair==Harbour::Haircut::Cap)
        HarbourFace::AddCap(Head,Fabric ? Fabric.Get() : Paint.Get(),Expression,Identity);
    Expression.FinishSkin(Head);
    Head->SetLightingChannels(true,true,false);
    Head->RegisterComponent();
    Heads[I]=Head;
}

void AHarbourGameMode::SyncFinalLighting(bool WasFinal)
{
    if (Tennis.InFinal()==WasFinal) return;
    const bool Prior=bNight;
    if (WasFinal) bNight=bPriorNight;
    else
    {
        bPriorNight=bNight;
        bNight=false;
        BarTime=0;
        Tennis.PointerBar=false;
    }
    if (bNight!=Prior) LightArena();
}

void AHarbourGameMode::LightClay(const Harbour::SolanaSun& Light)
{
    // At this pace a one-second move is a fraction of a pixel. Keep
    // the ambient capture stable while the directional key travels.
    if (ClayLightSecond==Light.Second()) return;
    ClayLightSecond=Light.Second();
    Sun->SetWorldRotation(FRotator(-Light.Altitude(),Light.Heading(),0.));
    Sun->SetIntensity(Light.Intensity());
}

void AHarbourGameMode::LightArena()
{
    // The western roof itself sets the edge of the shade. A low key
    // crosses both baselines, with a warm diffuse bounce off the brick.
    bClaySun=!bNight && Tennis.Game.Surface==1;
    ClayLightSecond=INDEX_NONE;
    if (bClaySun) LightClay(Tennis.Game.Afternoon);
    else
    {
        Sun->SetWorldRotation(bNight ? FRotator(-52.,-116.,0.) : FRotator(-55.,29.,0.));
        Sun->SetIntensity(bNight ? 1.71f : 4.61f);
    }
    Sun->SetLightColor(bNight ? FLinearColor(.56f,.71f,1.f) :
                       bClaySun ? FLinearColor(1.f,.91f,.775f) : FLinearColor(1.f,.91f,.8f));
    Sun->SetCascadeDistributionExponent(bClaySun ? 1.36f : 2.16f);
    Sky->SetLowerHemisphereColor(bNight ? FLinearColor(.047f,.073f,.097f) :
                                 bClaySun ? FLinearColor(.37f,.29f,.25f) : FLinearColor(.265f,.284f,.317f));
    KeyLight=EKeyLight::Reset;
    ExposeCourt(EKeyLight::Court);
    for (USpotLightComponent* Beam : Floods) Beam->SetVisibility(bNight);
    Sky->RecaptureSky();
}

void AHarbourGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if (!PC || !View || !TV) return;
    if (PreviousQuality==INDEX_NONE)
    {
        int32 ScreenW=0,ScreenH=0;
        PC->GetViewportSize(ScreenW,ScreenH);
        ConfigureGraphics(ScreenW,ScreenH);
    }
    if (Reel) { RunReel(); return; }
    if (PracticeFrame!=INDEX_NONE) { RunPracticeTest(); return; }
    if (BroadcastFrame!=INDEX_NONE) { RunBroadcastTest(); return; }
    if (SolanaFrame!=INDEX_NONE) { RunSolanaTest(); return; }
    if (FinalistFrame!=INDEX_NONE) { RunFinalistTest(); return; }
    if (TourFrame!=INDEX_NONE) { RunTourTest(); return; }
    if (VenueFrame!=INDEX_NONE) { RunVenueTest(); return; }
    if (StudioFrame!=INDEX_NONE) { RunStudio(); return; }
    if (ViewerFrame!=INDEX_NONE) { RunViewerTest(); return; }
    if (RosterFrame!=INDEX_NONE) { RunRosterTest(); return; }
    if (TestFrame!=INDEX_NONE)
    {
        if (TestFrame==160)
        {
            SampleStart=FPlatformTime::Seconds();
            SamplePose=0;
        }
        if (TestFrame==460)
        {
            double Elapsed=FPlatformTime::Seconds()-SampleStart;
            MeasuredFPS=300./Elapsed;
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_BENCH 300 frames: %.2f fps | %.2f ms updating athletes"),
                   300./Elapsed,SamplePose*1000./300.);
        }
        RunCourtTest(PC);
        return;
    }
    auto Keys=ReadKeys(PC,Tennis);
    // Keep the last stroke input through the toss and release. Moving a
    // stick alone shouldn't vibrate a pad while playing on the keyboard.
    if (Keys.Any())
        bPadStroke=PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) ||
            PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left) ||
            PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right) ||
            PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top) ||
            PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder);
    int32 Width=0,Height=0;
    float X=0,Y=0;
    PC->GetViewportSize(Width,Height);
    if (DeltaSeconds>0)
        PlayingFPS=FMath::FInterpTo(PlayingFPS,1.f/DeltaSeconds,DeltaSeconds,3.f);
    Hover={};
    BarTime=FMath::Max(0.f,BarTime-DeltaSeconds);
    Tennis.PointerBar=BarTime>0;
    if (PC->GetMousePosition(X,Y))
    {
        const FVector2D Mouse(X,Y);
        if (!PreviousMouse.Equals(Mouse,1.25) || Y>Height-76)
        {
            BarTime=2.4f;
            Tennis.PointerBar=true;
            PreviousMouse=Mouse;
        }
        const Harbour::MenuLayout Layout(Tennis,Width,Height);
        Hover=ReadPointer(PC,Layout,X,Y,Tennis.Setup,Keys);
        DragReplay(PC,Layout,X,Y,Keys);
    }
    else PC->CurrentMouseCursor=EMouseCursor::Default;
    if (Keys.Lighting && !Tennis.ConfirmExit)
    {
        bNight=!bNight;
        LightArena();
    }
    if (Keys.Fullscreen && GEngine)
    {
        if (auto* Settings=GEngine->GetGameUserSettings())
        {
            bool Windowed=Settings->GetFullscreenMode()==EWindowMode::Windowed;
            Settings->SetFullscreenMode(Windowed ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
            Settings->SetScreenResolution(Windowed ? Settings->GetDesktopResolution() : FIntPoint(1280,720));
            Settings->ApplyResolutionSettings(false);
            Settings->ConfirmVideoMode();
            Settings->SaveSettings();
        }
    }
    const bool WasReplay=Tennis.History.Active();
    const bool Applied=Tennis.Selection.Open() && !Tennis.Studio.Active() && Keys.Accept && !Keys.Back;
    const auto Saved=Tennis.Revision;
    const bool Watching=Harbour::WatchPoints::Handles(Tennis,Keys);
    const bool PriorLight=bNight,WasFinal=Tennis.InFinal();
    auto Cues=Watching ? Exhibition.Update(Tennis,Keys,DeltaSeconds,bNight) : Tennis.Update(Keys,DeltaSeconds);
    if (Tennis.InFinal()!=WasFinal) SyncFinalLighting(WasFinal);
    else if (bNight!=PriorLight) LightArena();
    const bool ShowPointMenu=Watching && (Keys.Watch || Keys.Pause || Keys.Camera || Keys.Panels || Keys.Accept || Keys.Back ||
                     (!Tennis.Viewing.Trying() && (Keys.Row || Keys.PlaybackRate || Keys.NextHit || Keys.FrameStep ||
                                                   Keys.Scrub>=0 || Keys.Review)));
    if (Keys.Broadcast || ShowPointMenu)
    {
        BarTime=2.4f;
        Tennis.PointerBar=true;
    }
    ConfigureGraphics(Width,Height,FApp::GetDeltaTime());
    if (!Tennis.Viewing.Active() && (Watching || Applied || Keys.Adjust || Keys.Camera || Keys.Sound ||
        Keys.Lighting || Keys.Defaults || Keys.Preset30 || Tennis.Revision!=Saved || Tennis.ExitRequested)) SaveRecords();
    if (Tennis.ExitRequested)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    UpdateSound(Keys,Cues,DeltaSeconds);
    if (Cues.ImpactPulse && !bDiagnosticMode && !FApp::IsUnattended() && FApp::HasFocus())
    {
        const auto Hit=Harbour::RacketFeedback::Contact(Tennis,Cues,bPadStroke);
        if (Hit.Weight>0)
        {
            PC->PlayDynamicForceFeedback(Hit.Weight,Hit.Duration,true,false,true,false);
            PC->PlayDynamicForceFeedback(Hit.Brush,Hit.TextureTime,false,true,false,true);
        }
    }
    if (Tennis.Options.Shown || Tennis.Stats || Tennis.ConfirmExit || Tennis.Help || (Tennis.Paused && !Tennis.History.Active() && !WasReplay)) return;
    Present(DeltaSeconds);
}

void AHarbourGameMode::Present(float DeltaSeconds,const Harbour::Moment* Exposure)
{
    const bool Studio=Tennis.Studio.Active();
    const bool WinnerCam=!Studio && Tennis.Highlight.Feature();
    const bool Lobby=Tennis.Lobby && !Studio;
    auto M=Exposure ? *Exposure : Tennis.Picture();
    const bool Paired=Tennis.Comparing();
    View->Paired=Paired;
    TOptional<Harbour::Moment> Companion;
    FVector Pivot=FVector::ZeroVector;
    if (Paired)
    {
        Companion.Emplace(Tennis.Partner.Picture());
        Harbour::StrokeStudio::Translate(M,Tennis.Studio.Lane(0));
        Harbour::StrokeStudio::Translate(*Companion,Tennis.Studio.Lane(1));
        M.Players[1]=Companion->Players[0];
        Pivot=FVector((M.Players[0].Z+M.Players[1].Z)*50.,(M.Players[0].X+M.Players[1].X)*50.,0.);
    }
    PostSpeed(FMath::RoundToInt(M.ServeSpeed));
    PostScore();
    const int32 Featured=Studio ? Tennis.Studio.Subject : Tennis.Selection.Open() ? Tennis.Selection.Slot :
        int32(Tennis.Setup.Cursor==Harbour::Settings::Rival);
    const bool CourtPreview=Lobby && !Tennis.Selection.Open() && Tennis.Setup.Cursor==Harbour::Settings::Court;
    const bool Changed=PlayerIds[Featured]!=M.Players[Featured].Identity ||
                       (!CourtPreview && View->ClosePlayer!=Featured) || CourtPreview!=bWasCourtPreview;
    bWasCourtPreview=CourtPreview;
    for (int32 I=0;I<2;++I) Equip(I,M.Players[I].Identity);
    if (Lobby)
    {
        auto& Player=M.Players[Featured];
        if (!CourtPreview)
        {
            const auto X=Player.X,Z=Player.Z;
            Player=Harbour::Player::Select(Player.Identity);
            Player.X=X;
            Player.Z=Z;
        }
    }
    const int32 IntroShot=Tennis.IntroShot();
    const int32 Subject=IntroShot>0 ? IntroShot-1 : Studio ? Tennis.Studio.Subject : StudioFrame!=INDEX_NONE ? 0 :
        FeaturedPlayer!=INDEX_NONE ? FeaturedPlayer :
        Tennis.CameraPlayer();
    const bool Reaction=Subject!=INDEX_NONE && Tennis.ReactionSide()==Subject;
    const bool TightReaction=Reaction && Tennis.InFinal() && Heads[Subject];
    const bool StudyPlayer=Studio && !Paired && Tennis.Studio.PlayerCam;
    const int32 CloseContact=StudyPlayer ? Tennis.Studio.Impact :
        Tennis.AtPlayer() ? Tennis.PlayerContact() : INDEX_NONE;
    const bool CloseUp=CloseContact>=0 && Subject>=0 && Heads[Subject];
    const bool GripShot=CloseUp && (StudyPlayer ? Tennis.Studio.Lens.Hands :
                                    !Tennis.Highlight.Active() && Tennis.History.Lens.Hands);
    const unsigned Edition=StudyPlayer ? Tennis.Studio.Edition : 0;
    const bool NewAngle=CloseUp ? CloseUpRig.Changed(CloseContact,Subject,Edition) : CloseUpRig.Active();
    if (!CloseUp) CloseUpRig.Clear();
    else if (NewAngle && StudyPlayer) CloseUpRig.Study(Tennis.Studio,View->Athlete.rig);
    else if (NewAngle) CloseUpRig.Prepare(Tennis.History,CloseContact,Subject,View->Athlete.rig);
    const float TapeTick=StudyPlayer ? Tennis.Studio.Position() : Tennis.History.Position()*120.f;
    const bool Baseline=!Lobby && Subject==INDEX_NONE && !Tennis.Introducing() && !Tennis.History.LineView();
    const bool FromStand=Baseline && Tennis.Camera==0 && Tennis.Game.Surface==1;
    const bool Cut=NewAngle || FromStand!=bClayCamera || IntroShot!=LastIntro || (Changed && Lobby) || Subject!=PreviousSubject ||
                   Lobby!=bShowWasLobby || Tennis.ReplaySeek || Reaction!=bWasReaction;
    bWasReaction=Reaction;
    LastIntro=IntroShot;
    if (Tennis.ReplaySeek)
        for (auto& Person:View->Expressions) Person.Focus.Initialized=false;
    // A reaction can follow several seconds of slow motion from an
    // earlier stroke. Start at the live gaze on the first frame back.
    if (Cut && TightReaction) View->Expressions[Subject].Focus.Initialized=false;
    if (Cut)
    {
        if (APlayerCameraManager* Manager=GetWorld()->GetFirstPlayerController()->PlayerCameraManager.Get())
            Manager->SetGameCameraCutThisFrame();
    }
    const float MotionDelta=DeltaSeconds*Tennis.DisplaySpeed();
    View->Time+=MotionDelta;
    View->Evening=bNight;
    View->BallPosition={M.Ball.X,M.Ball.Y,M.Ball.Z};
    View->Tracking=M.Visible;
    const auto State=Tennis.Game.State;
    const bool Match=!Lobby && !Tennis.Game.InPractice() && !Studio;
    const bool Watching=Match && (State==Harbour::Phase::InPlay || Tennis.History.Active());
    const bool React=Match && !Tennis.History.Active() &&
        (State==Harbour::Phase::Point || State==Harbour::Phase::Finished) && Tennis.Game.Clock<2.7f;
    bClayCamera=FromStand;
    TV->NearPlaneCm=FromStand ? Harbour::SolanaLens::NearPlane*100.f : -1.f;
    const bool Track=Baseline && Tennis.Camera==Harbour::BaselineLens::Tracking;
    const int32 Quality=Tennis.Options[Harbour::Preferences::Quality];
    if (bClaySun!=(!bNight && Tennis.Game.Surface==1)) LightArena();
    // The high camera already clips the first 21 m. One map covers
    // both baselines and clears the far wall before it fades. Restore
    // the full split range on the cut to a player or the line camera.
    const bool HighStand=Quality==0 && FromStand && bClaySun;
    Sun->SetDynamicShadowCascades(HighStand ? 1 : 4);
    Sun->SetDynamicShadowDistanceMovableLight(HighStand ? 6480.f : 7520.f);
    if (bClaySun)
    {
        LightClay(M.Afternoon);
        // Balanced has three shadow cascades. Concentrate the first
        // around the athlete on the long lens, then give the baseline
        // camera its full view of the roof shadow again on the cut.
        const bool Portrait=CloseUp || TightReaction || IntroShot>0 || FeaturedPlayer!=INDEX_NONE;
        Sun->SetCascadeDistributionExponent(Quality==1 && Portrait ? 2.94f : 1.36f);
    }
    // Contact-hardening shadows preserve a crisp shoe and soften the
    // roof edge. Keep the low-cost filter in Performance and outside
    // this afternoon session. Do not change the editor's preview worlds.
    const bool Soft=bClaySun && Quality>0 && FApp::IsGame();
    if (Soft!=bSoftShadows)
    {
        if (auto* Method=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.FilterMethod")))
            Method->Set(Soft ? 1 : 0,ECVF_SetByCode);
        bSoftShadows=Soft;
    }
    // A replay should spend the extra detail on the athlete. Switching
    // every seat back to the full mesh in the same frame as the close
    // face and kit costs over a million extra triangles on this court.
    // Keep the audience's positions, gestures and reaction clocks.
    View->SetWideRows((Quality==0 && !Lobby && !Studio) || (Quality==1 && (Track || FromStand)),FromStand);
    View->WatchPoint(React,M.Hits,MotionDelta,Cut,Watching ? M.Attention : 0.f,Tennis.Game.Pulse.Response);
    View->FlexNet(Arena,M.Response.Net);
    View->Delta=MotionDelta;
    View->Portrait=Lobby && !CourtPreview && Heads[Featured]!=nullptr;
    Ground->SetVisibility(!Lobby);
    // The rail sees the back of the head. Reserve individual eyelashes
    // and full facial uploads for cameras that can actually resolve them.
    View->NearKit=Track;
    View->CompactKit=Quality==0 && !Lobby && !Studio && !WinnerCam;
    View->ClosePlayer=View->Portrait ? Featured : Subject;
    const bool SideLight=bClaySun && !Lobby && !Paired && Subject!=INDEX_NONE && Heads[Subject] &&
        PortraitLight && Harbour::StrokeExpression::Fitted(M.Players[Subject].Identity);
    ExposeCourt(SideLight ? (Quality>0 ? EKeyLight::ClayShadows : EKeyLight::ClayFill) :
                Paired ? EKeyLight::Pair : EKeyLight::Court);
    if (PortraitLight)
    {
        PortraitLight->SetVisibility(View->Portrait || Subject!=INDEX_NONE);
        if (View->Portrait) PortraitLight->SetIntensity(bNight ? 1.63f : 1.36f);
    }
    View->SetSurface(Arena,Tennis.Game.Surface);
    View->Skyline.Select(Tennis.Game.Surface,bNight);
    const bool Follow=Subject!=INDEX_NONE && !Studio && !Tennis.Introducing();
    const bool Courtside=Follow && !Lobby && StudioFrame==INDEX_NONE && !Tennis.History.LineView();
    // Resolve each launch once. In the paired studio both recordings
    // have a near-side hitter but there are two separate balls.
    View->Rackets[0]={};
    View->Rackets[1]={};
    View->InspectingStrings=Studio ? Tennis.Studio.Director.Enabled &&
        !Tennis.Studio.Director.WholeSwing && Tennis.Studio.Director.Cut(Tennis.Studio.Seconds())==0 :
        Tennis.Highlight.AtStrings();
    auto Strike=[&](const Harbour::Moment& Shot,bool Second)
    {
        const auto& Hit=Shot.Response.Strings;
        const int32 I=Hit.Hitter;
        if (!Lobby && Shot.Visible && (I==0 || (I==1 && !Paired)) && Hit.Active(I))
        {
            const auto& P=Shot.Players[I];
            Harbour::Pose Pose;
            Pose.Sample(View->Athlete.rig,P);
            auto& Racket=View->Rackets[Second ? 1 : I];
            Racket=Harbour::RacketFlex::Sample(Hit,P,Pose,Shot.Ball,I==1);
            return Racket.Ball;
        }
        return Harbour::BallPocket{};
    };
    const auto Pocket=Strike(M,false);
    const auto OtherPocket=Paired ? Strike(*Companion,true) : Harbour::BallPocket{};
    Harbour::SolanaWarmup Warmup[2];
    if (Tennis.InFinal() && Tennis.Introducing())
    {
        const float Cue=Tennis.Intro-Harbour::Session::VenueSeconds;
        Warmup[0]={true,Cue};
        Warmup[1]={false,Cue-Harbour::Session::PlayerSeconds};
    }
    // The zoom and orbit can reveal the opponent. Use the same expanded
    // horizontal angle for culling and projection on an ultrawide screen.
    int32 ScreenW=0,ScreenH=0;
    GetWorld()->GetFirstPlayerController()->GetViewportSize(ScreenW,ScreenH);
    auto ScreenAngle=[&](float Angle)
    {
        if (ScreenH<=0 || ScreenW*9<=ScreenH*16) return Angle;
        const float Scale=float(ScreenW)*9.f/(float(ScreenH)*16.f);
        return 2.f*FMath::RadiansToDegrees(FMath::Atan(Scale*FMath::Tan(FMath::DegreesToRadians(Angle*.5f))));
    };
    View->WriteVelocity=Quality>0 || Tennis.Options[Harbour::Preferences::Smoothing]!=0;
    auto DrawPlayers=[&](const FVector& Eye,const FVector& Direction,float Angle,int32 Only)
    {
        const double Begin=FPlatformTime::Seconds();
        const auto Performance=CloseUp ? CloseUpRig.Performance(TapeTick) : Tennis.Studio.Performance();
        const auto OtherEyes=Tennis.Partner.Performance();
        for (int32 I=0;I<2;++I)
        {
            if (Only!=INDEX_NONE && I!=Only) continue;
            auto& Binding=View->Bodies[I];
            Binding.Palm.Active=false;
            Binding.WorldBall=(Paired && I==1 ? PartnerBall : Ball)->GetComponentLocation();
            if (View->Portrait && I!=Featured && Bodies[I]->GetNumSections()) continue;
            const auto& P=M.Players[I];
            const Harbour::Vec Offset{P.X-float(Eye.Y*.01),1.25f-float(Eye.Z*.01),P.Z-float(Eye.X*.01)};
            const Harbour::Vec Axis{float(Direction.Y),float(Direction.Z),float(Direction.X)};
            const bool Outside=I!=Subject && Harbour::CourtsideLens::Outside(Offset,Axis,Angle);
            View->DrawPlayer(Bodies[I],Heads[I],P,I==1,RacquetPaint,Skin,Fabric,KitMaterial,
                             (Studio || CloseUp) && I==Subject ? &Performance : Paired ? &OtherEyes : nullptr,Outside,Warmup[I]);
        }
        if (TestFrame!=INDEX_NONE) SamplePose+=FPlatformTime::Seconds()-Begin;
    };
    // Intro and reaction lenses follow the animated head. Sample the
    // subject first, then test the other player against the actual lens.
    const bool FrameFirst=(Courtside || StudyPlayer) && !TightReaction && FinalistFrame==INDEX_NONE;
    const bool HeadFirst=!FrameFirst && (TightReaction || IntroShot>0) && !Lobby && !Studio && FinalistFrame==INDEX_NONE;
    auto PlaceBall=[](UStaticMeshComponent* Model,const Harbour::Moment& Shot,Harbour::Vec Shift)
    {
        const auto& Path=Shot.Ball;
        const auto& Q=Shot.Response.Rotation;
        Model->SetWorldLocationAndRotation(FVector(Path.Z+Shift.z,Path.X+Shift.x,Path.Y+Shift.y)*100,
            FQuat(Q.Z,Q.X,Q.Y,Q.W).GetNormalized());
    };
    if (Paired) PlaceBall(PartnerBall,*Companion,OtherPocket.Shift);
    const auto& B=M.Ball;
    if (M.Visible) PlaceBall(Ball,M,Pocket.Shift);
    else
    {
        const auto& Server=M.Players[M.Server];
        float Dir=M.Server==0 ? 1.f : -1.f;
        auto Hold=Harbour::ServePath::At(Server.Delivery,0,Server.Scale());
        const auto Lift=Warmup[M.Server].Palm()*Server.Scale();
        Ball->SetWorldLocation(FVector(Server.Z+(Hold.z+Lift.z)*Dir,
                                      Server.X+Dir*Server.Hand*(Hold.x+Lift.x),Hold.y+Lift.y)*100);
    }

    if (!FrameFirst)
        DrawPlayers(FVector::ZeroVector,FVector::ZeroVector,0.f,HeadFirst ? Subject : INDEX_NONE);
    const bool Gallery=View->Portrait && (Tennis.Selection.Open() || RosterFrame!=INDEX_NONE);
    PlayerPortrait::Set(PortraitBackdrop,Gallery,Gallery?Heads[Featured]->GetComponentLocation():FVector::ZeroVector,Featured?-1.:1.);

    FVector Origin=FVector::ZeroVector;
    FVector Focus=FVector::ZeroVector;
    float Fov=0;
    if (Lobby)
    {
        const double Pan=Gallery?0.:FMath::Sin(GetWorld()->GetTimeSeconds()*.24);
        if (CourtPreview)
        {
            Origin=FVector(-1560,1040+Pan*73,510);
            Focus=FVector(-478,-616,45);
            Fov=68;
        }
        else if (Heads[Featured])
        {
            const double D=Featured ? -1. : 1.;
            const FVector Head=Heads[Featured]->GetComponentLocation();
            if (PortraitLight)
            {
                const bool Fitted=Harbour::StrokeExpression::Fitted(M.Players[Featured].Identity);
                const FVector Key=Head+(Fitted ? FVector(124*D,-84*D,38) : FVector(95*D,-114*D,73));
                PortraitLight->SetWorldLocationAndRotation(Key,(Head-Key).Rotation());
                if (Fitted) PortraitLight->SetIntensity(bNight ? 1.87f : 1.81f);
            }
            Origin=Head+FVector(143*D,(-81+Pan*10)*D,6);
            Focus=Head+FVector(-6*D,43*D,Tennis.Selection.Open() ? -17.9 : -10.);
            Fov=40;
        }
        else
        {
            Origin=FVector(-1610,-157+Pan*32,162);
            Focus=FVector(-1190,51,125);
            Fov=42;
        }
    }
    else if (Tennis.Introducing()) OpeningCamera(Origin,Focus,Fov);
    else if (!Studio && Tennis.History.LineView())
    {
        const auto& Touch=M.Response.Landing;
        const FVector Point(Touch.CentreZ()*100,Touch.CentreX()*100,1.38);
        const FVector Edge(Touch.EdgeZ*100,Touch.EdgeX*100,1.38);
        const FVector Gap=Edge-Point;
        const double Distance=FMath::Clamp(.48+Gap.Size()*.0214,.62,10.6);
        const auto& Optic=Tennis.History.Lens;
        // Look along the actual judging line. Pick the side with the most
        // room and start with both ends of the measurement in frame.
        const double Zoom=FMath::Max(1.,double(Optic.Zoom));
        Focus=FMath::Lerp(Point,Edge,.45/(Zoom*Zoom));
        Focus.Z+=1.68*(1.-1./Zoom);
        FVector Along=Gap.IsNearlyZero() ? FVector(1,0,0) : Gap.GetSafeNormal().Cross(FVector::UpVector);
        if (FVector::DotProduct(Along,Focus)>0.) Along=-Along;
        const double Yaw=FMath::Atan2(Along.Y,Along.X)+.148+Optic.Orbit;
        const double Pitch=FMath::Clamp(.65+Optic.Tilt,.256,1.515);
        Origin=Focus+FVector(FMath::Cos(Yaw)*FMath::Cos(Pitch),FMath::Sin(Yaw)*FMath::Cos(Pitch),
                             FMath::Sin(Pitch))*(Distance*100.);
        Fov=FMath::Clamp(37.f/Optic.Zoom,13.f,68.f);
    }
    else if (Subject!=INDEX_NONE)
    {
        // Both cameras stay on the same sideline so the direction of a shot
        // reads consistently across cuts. Allow more height for the toss.
        const auto& P=M.Players[Subject];
        const double End=Subject==0 ? 1. : -1.;
        const bool Serving=Subject==M.Server && M.Hits<=1;
        const FVector CourtOrigin=Paired ? Pivot : FVector(P.Z*100.,P.X*100.,0.);
        const float High=bFeaturedSmash ? 1.f : P.HighPose*(1-Harbour::Ease(.6f,1.f,P.MotionTime));
        const bool Reset=Cut || DeltaSeconds<=0;
        const float Zoom=Studio ? Tennis.Studio.Lens.Zoom : Tennis.History.Lens.Zoom;
        auto Portrait=[&]()
        {
            const auto ToCourt=[](FVector V){return Harbour::Vec{float(V.Y),float(V.Z),float(V.X)};};
            const auto Head=ToCourt(Heads[Subject]->GetComponentLocation()*.01);
            const auto Front=ToCourt(Heads[Subject]->GetForwardVector());
            return ReactionRig.Portrait(P,Subject,Head,Front,MotionDelta,Reset);
        };
        const bool Panels=StudyPlayer ? !Tennis.Studio.Hidden : !Tennis.CourtOnly;
        const auto Shot=GripShot ? CloseUpRig.HandsAt(TapeTick,P.Scale(),Panels) :
            CloseUp ? CloseUpRig.Compose(TapeTick,P.Scale(),!StudyPlayer && Tennis.Highlight.AtPlayer(),Zoom,Panels) :
            TightReaction ? Portrait() :
            Reaction ? ReactionRig.Update(P,Subject,MotionDelta,Reset) :
            CloseRig.Update(P,Subject,Serving,High,MotionDelta,Reset);
        Origin=FVector(Shot.Eye.z,Shot.Eye.x,Shot.Eye.y)*100.;
        Focus=FVector(Shot.Focus.z,Shot.Focus.x,Shot.Focus.y)*100.;
        Fov=Shot.Fov;
        if (StudioFrame!=INDEX_NONE && Heads[Subject] && FParse::Param(FCommandLine::Get(),TEXT("ProfileCamera")))
        {
            Focus=Heads[Subject]->GetComponentLocation()+FVector(0.,0.,-7.);
            Origin=Focus+FVector(77.,225.,-3.);
            Fov=21.f;
        }
        if (WinnerCam || (Studio && Tennis.Studio.Director.Enabled && !Paired))
        {
            const auto Frame=WinnerCam ?
                Harbour::ImpactLens::Winner(Tennis.Highlight,Tennis.History,View->Athlete.rig,M,Pocket.Shift) :
                Harbour::ImpactLens::Compose(Tennis.Studio,View->Athlete.rig,M,Pocket.Shift);
            Origin=FVector(Frame.Eye.z,Frame.Eye.x,Frame.Eye.y)*100.;
            Focus=FVector(Frame.Focus.z,Frame.Focus.x,Frame.Focus.y)*100.;
            Fov=Frame.Fov;
        }
        else if (Studio && !CloseUp)
        {
            const auto& Preview=Tennis.Studio;
            const auto& Optic=Preview.Lens;
            const auto& Athlete=M.Players[0];
            const double Wing=Preview.Wing();
            const double Yaw=Preview.Direction()+Optic.Orbit;
            const double Tilt=.134+Optic.Tilt;
            const bool Tall=Serving || Athlete.Overhead;
            const double Aim=(Tall ? 1.425 : .976)-(Preview.Camera==2 ? .094 : 0.);
            const double Radius=Paired ? 7.66 : Preview.Camera==2 ? 5.27 : 6.49;
            const double Size=Paired ? FMath::Max(Athlete.Scale(),M.Players[1].Scale()) : Athlete.Scale();
            const double Mid=Size*Aim;
            Focus=CourtOrigin+FVector(28,Paired ? 0. : Wing*12,Mid*100.);
            Origin=Focus+FVector(FMath::Cos(Yaw)*FMath::Cos(Tilt),FMath::Sin(Yaw)*FMath::Cos(Tilt),
                FMath::Sin(Tilt))*(Radius*100.);
            // Reserve space for the timeline under both feet. Studio
            // extends to the toss apex for all three service rhythms.
            const double Span=Paired ? (Tall?2.52:1.94)*FMath::Max(.98,Size)*Preview.PairScale() :
                ((Tall ? 2.425 : 1.647)+(Preview.Camera==2 ? .047 : 0.))*Size;
            Fov=FMath::Clamp(float(2*FMath::RadiansToDegrees(FMath::Atan(Span*16./(9.*Radius))))/Optic.Zoom,12.f,90.f);
        }
        else if (CloseUp || Tennis.History.Active() || Tennis.Viewing.Active())
        {
            const auto& Optic=Studio ? Tennis.Studio.Lens :
                Tennis.Viewing.Active() ? Tennis.Viewing.Lens : Tennis.History.Lens;
            FRotator Orbit=(Origin-Focus).Rotation();
            Orbit.Yaw+=FMath::RadiansToDegrees(double(Optic.Orbit));
            Orbit.Pitch+=FMath::RadiansToDegrees(double(Optic.Tilt));
            if (!Studio && !GripShot && (Tennis.Analysis.Active() || (Tennis.Viewing.Active() && !Tennis.Viewing.Hidden)))
            {
                // Leave a clear strip under the landing step for the
                // replay timeline. Manual zoom still works from here.
                const float Room=1.218f-.058f*CloseRig.ServiceFrame();
                Fov=2.f*FMath::RadiansToDegrees(FMath::Atan(Room*FMath::Tan(FMath::DegreesToRadians(.5f*Fov))));
                Focus.Z-=7.-2.*CloseRig.ServiceFrame();
            }
            Origin=Focus+Orbit.Vector()*(Origin-Focus).Size();
            Fov=FMath::Clamp(Fov/Optic.Zoom,CloseUp ? 5.9f : 11.f,75.f);
        }
        if (Studio || Tennis.History.Active() || Tennis.Viewing.Active())
        {
            const auto Metres=[](FVector V)
            {
                return Harbour::Vec{float(V.Y*.01),float(V.Z*.01),float(V.X*.01)};
            };
            const FVector Ray=Origin-Focus;
            const float Keep=Harbour::CourtsideLens::ClearFraction(Metres(Focus),Metres(Ray),Studio || WinnerCam || CloseUp);
            Origin=Focus+Ray*Keep;
            Fov=Harbour::CourtsideLens::Reframe(Fov,Keep);
        }
        if (PortraitLight && !SideLight)
        {
            // Simulate court bounce on the backlit baseline without lifting
            // the black level of the stadium or affecting the match camera.
            const FVector Key=CourtOrigin+FVector(205.*End,129.,207.);
            const FVector Target=CourtOrigin+FVector(0.,0.,139.);
            PortraitLight->SetWorldLocationAndRotation(Key,(Target-Key).Rotation());
            PortraitLight->SetIntensity(bNight ? .899f : Subject==0 ? 1.89f : 1.18f);
        }
    }
    else
    {
        const float PanTime=Tennis.Paused || Tennis.Help || Tennis.Stats || Tennis.Options.Shown ||
            Tennis.ConfirmExit ? 0.f : MotionDelta;
        const bool Reset=Cut || DeltaSeconds<=0.f;
        const auto Aim=M.Visible ? Harbour::Vec{B.X,B.Y,B.Z} : Harbour::Vec{M.Players[0].X,0,0};
        const auto Shot=FromStand ? ClayCamera.Update(M.Players[0],Aim,PanTime,Reset) :
            Track ? TrackingRig.Update(M.Players[0],Aim,PanTime,Reset) :
            TrackingRig.Broadcast(Tennis.Camera,M.Players[0],{B.X,B.Y,B.Z},PanTime,Reset);
        Origin=FVector(Shot.Eye.z,Shot.Eye.x,Shot.Eye.y)*100.;
        Focus=FVector(Shot.Focus.z,Shot.Focus.x,Shot.Focus.y)*100.;
        Fov=Shot.Fov;
    }
    const float PanRate=(Tennis.History.Active() || Studio) ? 18.f : Subject==INDEX_NONE ? 4.2f : 10.f;
    FVector Eye=(DeltaSeconds>0 && !Cut && !Baseline && !Follow) ?
        FMath::VInterpTo(TV->GetActorLocation(),Origin,DeltaSeconds,PanRate) : Origin;
    if (TightReaction)
        TV->NearPlaneCm=100.f*Harbour::ReactionLens::PortraitNear(float(FVector::Dist(Eye,Focus)*.01));
    if (FrameFirst || HeadFirst)
        DrawPlayers(Eye,(Focus-Eye).GetSafeNormal(),ScreenAngle(Fov),HeadFirst ? 1-Subject : INDEX_NONE);
    if (SideLight) BounceLight(Subject);
    if (!Lobby)
    {
        auto ContactBall=B;
        const FVector WorldBall=Ball->GetComponentLocation()*.01;
        ContactBall.X=WorldBall.Y;
        ContactBall.Y=WorldBall.Z;
        ContactBall.Z=WorldBall.X;
        View->Contact(Ground,ContactBall,Paired ? &Companion->Ball : nullptr);
        View->FloorLights.Render(Ground,bNight);
        View->Disturbance(Ground,M.Response,Eye,bNight);
        View->LiftFelt(Ground,M.Response,Eye,bNight);
    }
    if (Paired) View->Disturbance(Ground,Companion->Response,Eye,bNight,true);
    PreviousSubject=Subject;
    bShowWasLobby=Lobby;
    // The narrow lens resolves the physical diameter at the near end.
    // Preserve a small bright core at the far end without doubling it.
    const FVector RayToBall=Ball->GetComponentLocation()-Eye;
    const float BallAngle=FromStand ? Harbour::SolanaLens::BallAngle(RallyScale) : .00158f;
    const float RangeM=float(RayToBall.Size())*.01f;
    float Radius=FMath::Max(Harbour::BallMotion::Radius,RangeM*BallAngle);
    if (FromStand)
    {
        const float Depth=float(FVector::DotProduct(RayToBall,(Focus-Eye).GetSafeNormal()))*.01f;
        const float Adjust=Harbour::SolanaLens::RunoutScale(Depth);
        if (Adjust>1.f)
        {
            Ball->SetWorldLocation(Eye+RayToBall*Adjust);
            Radius*=Adjust;
        }
    }
    const float Compress=M.Visible ? M.Response.Landing.Compression() : 0.f;
    Ball->SetWorldScale3D(FVector(2.f*Radius));
    if (auto* Cover=Cast<UMaterialInstanceDynamic>(Ball->GetMaterial(0)))
        Cover->SetScalarParameterValue(TEXT("Compression"),Compress);
    UpdateBallCover(FVector::Distance(Eye,Ball->GetComponentLocation()),Compress,!Lobby,false,&Pocket,ScreenAngle(Fov));
    if (Paired)
    {
        const float Flatten=Companion->Response.Landing.Compression();
        if (auto* Cover=Cast<UMaterialInstanceDynamic>(PartnerBall->GetMaterial(0)))
            Cover->SetScalarParameterValue(TEXT("Compression"),Flatten);
        UpdateBallCover(FVector::Distance(Eye,PartnerBall->GetComponentLocation()),Flatten,true,true,&OtherPocket,ScreenAngle(Fov));
    }
    else if (PartnerBall->IsVisible() || (PartnerCover && PartnerCover->IsVisible()))
        UpdateBallCover(0.,0.f,false,true);
    auto* Lens=TV->GetCameraComponent();
    // Fit the entire 16:9 match composition in any resizable window.
    // Extra space reveals the stadium rather than clipping a baseline.
    Lens->SetConstraintAspectRatio(false);
    Lens->bOverrideAspectRatioAxisConstraint=true;
    Lens->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
    TV->Rise=FromStand ? Harbour::SolanaLens::Rise(ScreenW,ScreenH) : 0.f;
    Fov=ScreenAngle(Fov);
    Lens->SetFieldOfView(Fov);
    FPostProcessSettings& FX=Lens->PostProcessSettings;
    const bool Close=Subject!=INDEX_NONE || View->Portrait;
    BroadcastLook::Develop(FX,bNight,Close,Lobby);
    if (bClaySun) BroadcastLook::Afternoon(FX,Close,Lobby,SideLight);
    FX.bOverride_DepthOfFieldFstop=true;
    FX.bOverride_DepthOfFieldFocalDistance=true;
    FX.DepthOfFieldFstop=2.4f;
    FX.DepthOfFieldFocalDistance=View->Portrait ? float(FVector::Dist(Eye,Heads[Featured] ?
        Heads[Featured]->GetComponentLocation() : FVector(-1190,M.Players[0].X*100,149))) : 0.f;
    FX.bOverride_DepthOfFieldSensorWidth=Subject!=INDEX_NONE;
    if (FromStand && Quality>0) BroadcastLook::MainStand(FX,Fov);
    // Short shutter for the long lens. Pauses, seeks and the insert
    // showing the strings are always sharp.
    // Prior positions come from the deforming mesh, including the hoop.
    static const bool ExposureEnabled=!FParse::Param(FCommandLine::Get(),TEXT("BPCrisp"));
    const bool Moving=ExposureEnabled && !Cut && MotionDelta>0 && DeltaSeconds<=.067f &&
        !Lobby && (Subject!=INDEX_NONE || FromStand) && Quality>0 && !View->InspectingStrings;
    FX.bOverride_MotionBlurAmount=true;
    FX.bOverride_MotionBlurMax=true;
    FX.bOverride_MotionBlurTargetFPS=true;
    FX.MotionBlurTargetFPS=60;
    FX.MotionBlurMax=FromStand ? .31f : 1.1f;
    const float Shutter=FromStand ? .106f : .186f;
    FX.MotionBlurAmount=Moving ? Shutter*Harbour::Ease(.24f,.57f,Tennis.DisplaySpeed()) : 0.f;
    if (Subject!=INDEX_NONE)
    {
        if (Tennis.Introducing())
        {
            FX.DepthOfFieldSensorWidth=Tennis.InFinal() ? 46.f : 56.f;
            FX.DepthOfFieldFstop=Tennis.InFinal() ? 4.05f : 2.78f;
            FX.DepthOfFieldFocalDistance=float(FVector::Dist(Eye,Focus));
        }
        else
        {
            const FVector Sight=(Focus-Eye).GetSafeNormal();
            const double Spread=Paired ?
                FMath::Abs(FVector::DotProduct(Sight,Bodies[1]->GetComponentLocation()-
                                              Bodies[0]->GetComponentLocation()))*.5 : 0.;
            BroadcastLook::SubjectLens(FX,Fov,FVector::Dist(Eye,Focus),Spread,Studio || WinnerCam);
            if (WinnerCam || (Studio && Tennis.Studio.Director.Enabled))
            {
                if (View->InspectingStrings)
                {
                    FX.DepthOfFieldSensorWidth=32.f;
                    FX.DepthOfFieldFstop=5.7f;
                }
                else FX.DepthOfFieldFstop=FMath::Max(1.31f,FX.DepthOfFieldFstop*.78f);
            }
        }
    }
    if (GripShot)
    {
        // Look ahead with the camera but pull focus to the tape itself.
        const auto Grip=CloseUpRig.GripAt(TapeTick);
        const auto AtGrip=FVector(Grip.z,Grip.x,Grip.y)*100.;
        FX.DepthOfFieldFocalDistance=float(FVector::DotProduct(AtGrip-Eye,(Focus-Eye).GetSafeNormal()));
        FX.DepthOfFieldSensorWidth=32.f;
        FX.DepthOfFieldFstop=6.25f;
    }
    else if (CloseUp || TightReaction || (Tennis.Introducing() && Tennis.InFinal() && Subject>=0 && Heads[Subject]))
    {
        // Focus on the corneal plane rather than the centre of the
        // composition. On a tilted return these differ by several cm.
        const FVector AtEyes=Heads[Subject]->GetComponentLocation()+Heads[Subject]->GetForwardVector()*8.9;
        FX.DepthOfFieldFocalDistance=float(FVector::DotProduct(AtEyes-Eye,(Focus-Eye).GetSafeNormal()));
        FX.DepthOfFieldSensorWidth=43.f;
        FX.DepthOfFieldFstop=CloseUp ? 4.84f : 3.97f;
    }
    if (!Studio && Tennis.History.LineView())
    {
        FX.DepthOfFieldFocalDistance=float(FVector::Dist(Eye,Focus));
        FX.DepthOfFieldFstop=6.2f;
    }
    TV->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
}
