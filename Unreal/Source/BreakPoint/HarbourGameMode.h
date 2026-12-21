#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Menu.h"
#include "WatchPoints.h"
#include "CourtsideLens.h"
#include "SolanaLens.h"
#include "ReactionLens.h"
#include "CloseUpLens.h"
#include "RallyResolution.h"
#include "HarbourGameMode.generated.h"

class AMatchCamera;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FHarbourView;
struct FHarbourAudio;
struct FHarbourReel;
namespace Harbour { struct BallPocket; }

UCLASS()
class BREAKPOINT_API AHarbourGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AHarbourGameMode();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    const Harbour::Session& GetTennis() const {return Tennis;}
    Harbour::MenuTarget GetHover() const {return Hover;}
    bool IsNight() const {return bNight;}
    float FrameRate() const {return PlayingFPS;}
    bool CleanFrame() const
    {
        const bool portrait=RosterFrame!=INDEX_NONE && Tennis.Lobby && !Tennis.Selection.Open();
        return StudioFrame!=INDEX_NONE || bVenueCloseup || FeaturedPlayer!=INDEX_NONE || portrait || Tennis.Unobstructed();
    }
    bool HasCourt() const {return View.IsValid();}

private:
    Harbour::Session Tennis;
    bool bPadStroke=false;
    Harbour::WatchPoints Exhibition;
    Harbour::MenuTarget Hover;
    TSharedPtr<FHarbourView> View;
    TSharedPtr<FHarbourAudio> Audio;
    void UpdateSound(const Harbour::Controls& Keys,const Harbour::Cues& Events,float Delta);
    UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
    UPROPERTY() TObjectPtr<UMaterialInterface> RacquetPaint;
    UPROPERTY() TObjectPtr<UMaterialInterface> Skin;
    UPROPERTY() TObjectPtr<UMaterialInterface> CourtPaint;
    UPROPERTY() TObjectPtr<UMaterialInterface> Fabric;
    UPROPERTY() TObjectPtr<UMaterialInterface> KitMaterial;
    UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<class USkyLightComponent> Sky;
    UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Floods;
    UPROPERTY() TObjectPtr<class USpotLightComponent> PortraitLight;
    bool bNight=true,bSaveRecords=false;
    bool bClaySun=false,bSoftShadows=false,bPriorNight=false;
    int32 PreviousQuality=INDEX_NONE,AppliedLimit=INDEX_NONE,DiagnosticLimit=0;
    int32 TemporalAction=INDEX_NONE,AppliedStep=0;
    Harbour::RallyResolution Resolution;
    float RallyScale=1.f;
    FIntPoint ViewportSize{0,0};
    float PlayingFPS=0,BarTime=0;
    FVector2D PreviousMouse{-1,-1};
    void ConfigureGraphics(int32 Width,int32 Height,double Elapsed=0.);
    void LoadRecords();
    void SaveRecords();
    int32 LastCupRevision=0;
    int32 ClayLightSecond=INDEX_NONE;
    void LightClay(const Harbour::SolanaSun& Light);
    void LightArena();
    enum class EKeyLight : uint8 { Reset, Court, Pair, ClayFill, ClayShadows };
    EKeyLight KeyLight=EKeyLight::Reset;
    void ExposeCourt(EKeyLight Mode);
    void BounceLight(int32 Subject);
    void SyncFinalLighting(bool WasFinal);
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<AMatchCamera> TV;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Ball;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> FineBall;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PartnerBall;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PartnerCover;
    UPROPERTY() TObjectPtr<UMaterialInterface> NearFelt;
    void UpdateBallCover(double Distance,float Compress,bool Visible,bool Secondary=false,
                         const Harbour::BallPocket* Pocket=nullptr,float HorizontalFov=90.f);
    bool Squeezed[2]{},HandTint[2]{};
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Arena;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ground;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Display;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PortraitBackdrop;
    UPROPERTY() TObjectPtr<UMaterialInterface> Diodes;
    int32 LastDisplay=INDEX_NONE;
    void PostSpeed(int32 Kmh);
    TArray<int32> LastBoard;
    void PostScore();
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Bodies;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Heads;
    int32 PlayerIds[2]={INDEX_NONE,INDEX_NONE};
    TSharedPtr<FHarbourReel> Reel;
    int32 FeaturedPlayer=INDEX_NONE;
    bool bFeaturedSmash=false;
    void StartReel();
    void RunReel();
    bool bDiagnosticMode=false;
    double MeasuredFPS=0;
    int32 StudioFrame=INDEX_NONE,VenueFrame=INDEX_NONE;
    int32 LastIntro=INDEX_NONE;
    void RunVenueTest();
    int32 TourFrame=INDEX_NONE;
    int32 PracticeFrame=INDEX_NONE,PracticePassed=0;
    void RunPracticeTest();
    int32 BroadcastFrame=INDEX_NONE,ViewerFrame=INDEX_NONE,SolanaFrame=INDEX_NONE;
    bool bCheckedLine=false;
    void RunBroadcastTest();
    void RunSolanaTest();
    int32 FinalistFrame=INDEX_NONE;
    void RunFinalistTest();
    void RunWatchTest(int32 Frame);
    void RunTVTest(int32 Frame);
    void RunViewerTest();
    bool bVenueCloseup=false;
    void RunTourTest();
    void OpeningCamera(FVector& Eye,FVector& Target,float& Fov);
    void StartDiagnostics();
    void FinishDiagnostics(bool Passed,const TCHAR* Task);
    void RunStudio();
    static Harbour::MenuTarget ReadPointer(APlayerController* PC,const Harbour::MenuLayout& Layout,float X,float Y,
                                           const Harbour::Settings& Setup,Harbour::Controls& Keys);
    int32 RosterFrame=INDEX_NONE;
    void Equip(int32 Slot,int32 Identity);
    void RunRosterTest();
    bool bShowWasLobby=false,bWasCourtPreview=false;
    bool bOrbiting=false,bScrubbing=false;
    float GrabX=0,GrabY=0;
    void DragReplay(APlayerController* PC,const Harbour::MenuLayout& Layout,float X,float Y,Harbour::Controls& Keys);
    int32 PreviousSubject=INDEX_NONE;
    Harbour::BaselineRig TrackingRig;
    Harbour::SolanaLens ClayCamera;
    bool bClayCamera=false;
    Harbour::CourtsideRig CloseRig;
    Harbour::ReactionLens ReactionRig;
    Harbour::CloseUpLens CloseUpRig;
    bool bWasReaction=false;
    int32 TestFrame=INDEX_NONE;
    int32 ReplayContacts=0;
    double SampleStart=0,SamplePose=0;
    void RunCourtTest(APlayerController* PC);
    void Present(float DeltaSeconds,const Harbour::Moment* Exposure=nullptr);
};

UCLASS()
class BREAKPOINT_API AHarbourHUD : public AHUD
{
    GENERATED_BODY()
public:
    AHarbourHUD();
    class UTexture2D* PlayerCards();
    void DrawHUD() override;
private:
    UPROPERTY() TObjectPtr<class UFont> Typeface;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> Portraits;
    bool bReadCards=false;
};
