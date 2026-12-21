#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SurfaceDirection.h"
#include "ArmSurface.h"
#include "LegSurface.h"
#include "GripLight.h"
#include "PalmLight.h"
#include "CourtDetail.h"
#include "RacketFlex.h"
#include "MatchKit.h"
#include "HarbourFace.h"
#include "VenueDesign.h"
#include "StadiumSky.h"
#include "FloodlightShadows.h"

class UProceduralMeshComponent;
namespace Harbour {struct SolanaWarmup;}
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;

struct FClubGeometry
{
    TArray<FVector> Points,Normals;
    TArray<FProcMeshTangent> Tangents;
    // UV3 stores fixed anatomical coordinates on skin and the current
    // fold positions on the close shirt. Only the latter needs rewriting.
    TArray<FVector2D> UV,PriorXY,PriorZ,SurfaceUV;
    void UpdatePlayer(UProceduralMeshComponent* Mesh,int32 Part,bool WriteVelocity,bool WriteSurface=false);
    TArray<int32> Faces;
    TArray<FColor> Colors;
    void BuildNet(UProceduralMeshComponent* Club,int32 Part,UMaterialInterface* Cord);
    void ShadeStands();
    void Build(UProceduralMeshComponent* Mesh,int32 Part,UMaterialInterface* Paint,FLinearColor Tint);
};

struct FHarbourView
{
    struct FBodyBinding
    {
        Harbour::BodyMesh Skin,TrackSkin,SmallSkin;
        Harbour::MuscleLoad Tension;
        std::vector<Harbour::SurfaceDirection> Directions;
        Harbour::SleeveFit Sleeves;
        TArray<Harbour::ArmSurface::Site> ArmSites;
        TArray<Harbour::LegSurface::Site> LegSites;
        TArray<int32> Pads;
        Harbour::GripLight Grip;
        Harbour::PalmLight Palm;
        FVector WorldBall{};
        void BindLimbs(const Harbour::BodyMesh& Source);
        void LightLimbs(const Harbour::Pose& Pose,const Harbour::BodyPose& Body,const Harbour::Player& Player);
        FClubGeometry Geometry,Accessories,Clothing;
        Harbour::CourtWear Wear,TrackWear,SmallWear;
        Harbour::KitDetail Detail=Harbour::KitDetail::Broadcast;
        Harbour::BodyMesh& Mesh()
        {
            if (Detail==Harbour::KitDetail::Tracking) return TrackSkin;
            return Detail==Harbour::KitDetail::CloseUp ? Skin : SmallSkin;
        }
        Harbour::CourtWear& Shoes()
        {
            if (Detail==Harbour::KitDetail::Tracking) return TrackWear;
            return Detail==Harbour::KitDetail::CloseUp ? Wear : SmallWear;
        }
    };
    FBodyBinding Bodies[2];
    Harbour::RacketFlex Rackets[2];
    bool InspectingStrings=false;
    FClubGeometry GroundShades,Marks[2],Felt;
    FFloodlightShadows FloorLights;
    bool Dust[2]{};
    bool HasFelt=false;
    void LiftFelt(UProceduralMeshComponent* Floor,const Harbour::CourtMotion& Motion,const FVector& Eye,bool Night);
    bool Paired=false;
    void Disturbance(UProceduralMeshComponent* Floor,const Harbour::CourtMotion& Response,
                     const FVector& Eye,bool Night,bool Second=false);
    struct FNetLayer
    {
        int32 Part=INDEX_NONE;
        TArray<FVector> Rest,Displaced;
    } NetLayers[3];
    bool NetMoving=false;
    void FlexNet(UProceduralMeshComponent* Club,const Harbour::NetStrike& Impact);
    struct FFootprint
    {
        FVector Heel,Pad,Tip,Along;
        float Scale=1;
    };
    FFootprint Prints[4]{};
    void Contact(UProceduralMeshComponent* Ground,const Harbour::BallMotion& Ball,const Harbour::BallMotion* Partner=nullptr);
    void FitAccessories(UProceduralMeshComponent* Model,UMaterialInterface* Material,
                        const Harbour::Pose& Pose,const Harbour::BodyPose& Body,bool Away,bool Initial);
    bool FitBody(UProceduralMeshComponent* Model,UMaterialInterface* Material,const Harbour::Pose& Pose,
                 const Harbour::Player& P,bool Away,bool Initial);
    Harbour::Athlete Athlete;
    Harbour::MatchKit Kit;
    Harbour::TrackingKit RailKit;
    Harbour::BroadcastKit Match;
    int32 ClosePlayer=INDEX_NONE;
    bool NearKit=false,CompactKit=false,WriteVelocity=true;
    // Accumulate both players. Only the offline frame benchmark opts in.
    struct FPlayerTiming
    {
        bool Enabled=false;
        double Body=0,Clothing=0,Face=0;
        double Start() const {return Enabled ? FPlatformTime::Seconds() : 0.;}
        void Mark(double& From,double& Total) const
        {
            if (!Enabled) return;
            const double Now=FPlatformTime::Seconds();
            Total+=Now-From;
            From=Now;
        }
    } PlayerTiming;
    template<class KitType> void Dress(KitType& Jersey,UProceduralMeshComponent* Model,UMaterialInterface* Material,const Harbour::Pose& Pose,
               bool Away,const Harbour::Player& Player,bool Initial);
    struct FPlayerPart
    {
        std::vector<int32_t> Indices;
        TArray<Harbour::GripLight::Sample> Tape;
        FClubGeometry Buffer;
        void ShadeTape(const Harbour::GripLight* Grip);
    };
    TArray<FPlayerPart> PlayerParts[2];
    FVenueDesign Venue;
    FStadiumSky Skyline;
    int32 Surface=-1;
    bool CustomFloor=false;
    void BuildSurface(UProceduralMeshComponent* Club,UMaterialInterface* Material);
    void MarkCourt(UProceduralMeshComponent* Club,UMaterialInterface* Material);
    float Time=0;
    FHarbourExpression Expressions[2];
    Harbour::Vec BallPosition{};
    float Delta=0;
    bool Tracking=false;
    bool Portrait=false,Evening=false;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Stands;
    struct FLowerTier
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Full,Wide;
    };
    TArray<FLowerTier> LowerRows;
    TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> FrontRow,NearOfficials;
    bool WideRows=false,ShowFrontRow=false;
    int32 SavedTriangles=0;
    void SetWideRows(bool Wide,bool FromStand);
    float CrowdResponse=0,TrackLength=0,TrackWidth=0;
    void WatchPoint(bool Scored,int RallyLength,float Dt,bool Cut,float Attention=0,float Response=0);
    void FillStadium(UProceduralMeshComponent* Arena);
    void AddLights(UProceduralMeshComponent* Club,UMaterialInterface* Light);
    bool Load(UProceduralMeshComponent* Club,UMaterialInterface* Paint,UMaterialInterface* CourtPaint);
    void SetSurface(UProceduralMeshComponent* Club,int32 Index);
    void DrawPlayer(UProceduralMeshComponent* Model,UProceduralMeshComponent* Head,const Harbour::Player& Player,bool Away,
        UMaterialInterface* Paint,UMaterialInterface* Skin,UMaterialInterface* Fabric,UMaterialInterface* KitMaterial,
        const Harbour::PlayerFocus* Recorded,bool OutsideFrame,const Harbour::SolanaWarmup& Intro);
};
