#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "MatchCamera.h"
#include "BroadcastLook.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UnrealClient.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/Texture.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
// Keep cues in simulation steps. A different monitor or a slow capture
// should still show the same pose on both sides of a comparison.
enum class EFitArea : uint8 { Face, Torso, Arm, Guide, Grip, Shorts, Shoe, Palm };
struct FCourtMark
{
    int32 Player,Hits,Steps;
    float Azimuth;
    EFitArea Area=EFitArea::Face;
};

constexpr FCourtMark PortraitCues[]={
    {0,-1,133,-20},{1,-1,31,-42},{1,-1,143,24},{0,-2,0,28},
    {0,1,0,-37},{0,1,12,-17},{0,1,16,21,EFitArea::Torso},{1,1,14,16},
    {1,2,0,32},{1,2,10,-20},{1,2,14,-23,EFitArea::Torso},{1,2,8,13},
    {0,3,0,-18},{0,3,11,25},{0,3,6,23,EFitArea::Torso},{0,3,10,-14},
    {1,4,11,-37},{1,4,6,-57,EFitArea::Torso},
    {0,-3,91,18},{1,-3,0,-33},{0,-3,66,-24},{1,-3,0,54}
};

constexpr FCourtMark FitCues[]={
    {0,-2,0,73,EFitArea::Arm},{0,-2,2,90,EFitArea::Grip},{0,-2,8,-58,EFitArea::Guide},
    {0,1,0,95,EFitArea::Arm},{0,1,8,42,EFitArea::Arm},{0,1,16,51,EFitArea::Shorts},
    {0,1,3,46,EFitArea::Shoe},{1,1,9,70,EFitArea::Arm},
    {1,2,0,-52,EFitArea::Grip},{1,2,2,49,EFitArea::Arm},{1,2,8,-40,EFitArea::Guide},
    {1,2,14,22,EFitArea::Arm},{1,2,7,-23,EFitArea::Shorts},
    {0,3,0,-28,EFitArea::Arm},{0,3,10,35,EFitArea::Grip},{0,3,4,56,EFitArea::Arm},
    {1,4,0,-24,EFitArea::Shoe},{1,4,18,46,EFitArea::Grip},
    {0,5,0,45,EFitArea::Arm},{0,5,12,95,EFitArea::Arm},
    {1,6,0,51,EFitArea::Arm},{1,6,16,85,EFitArea::Arm}
};
static_assert(UE_ARRAY_COUNT(PortraitCues)==UE_ARRAY_COUNT(FitCues));

// Hold the service hand in frame from the first turn through the
// bounce, catch and release. Follow both players onto the grip.
constexpr FCourtMark HandCues[]={
    {0,0,1,-59,EFitArea::Palm},{0,0,7,-61,EFitArea::Palm},{0,0,8,4,EFitArea::Palm},
    {0,0,3,66,EFitArea::Palm},{0,0,7,-73,EFitArea::Palm},{0,0,45,42,EFitArea::Palm},
    {0,0,7,-89,EFitArea::Palm},{0,0,9,-34,EFitArea::Palm},{0,0,11,55,EFitArea::Palm},
    {0,-4,10,-52,EFitArea::Palm},{0,-4,16,-62,EFitArea::Palm},{0,-4,5,-70,EFitArea::Palm},
    {0,-4,3,-73,EFitArea::Palm},{0,-4,7,-76,EFitArea::Palm},
    {0,1,0,86,EFitArea::Grip},{0,1,17,54,EFitArea::Grip},{0,1,25,2,EFitArea::Grip},
    {1,2,0,-52,EFitArea::Grip},{1,2,12,48,EFitArea::Grip},
    {0,3,0,46,EFitArea::Grip},{0,3,14,53,EFitArea::Grip},{0,3,20,-16,EFitArea::Grip}
};
static_assert(UE_ARRAY_COUNT(PortraitCues)==UE_ARRAY_COUNT(HandCues));

// Consecutive deltas on each introduction clock, in simulation ticks.
// Include the closing ramp, the seal and the slower opening ramp.
constexpr FCourtMark EyeCues[]={
    {0,-1,34,-12},{0,-1,9,-12},{0,-1,2,-12},{0,-1,2,-12},{0,-1,2,-12},
    {0,-1,2,-12},{0,-1,2,-12},{0,-1,2,-12},{0,-1,4,-12},{0,-1,4,-12},{0,-1,7,-12},
    {1,-1,13,-25},{1,-1,9,-25},{1,-1,2,-25},{1,-1,2,-25},{1,-1,2,-25},
    {1,-1,2,-25},{1,-1,2,-25},{1,-1,2,-25},{1,-1,4,-25},{1,-1,4,-25},{1,-1,7,-25}
};
static_assert(UE_ARRAY_COUNT(PortraitCues)==UE_ARRAY_COUNT(EyeCues));

bool CheckAperture(const FHarbourExpression& Face,int32 Stage)
{
    const double Blink=Face.Focus.Blink;
    const auto& Keys=Face.Rig.LidLight;
    if (Keys.Num()<100) return false;
    double Change=0.;
    for (const auto& Fold:Keys)
    {
        if (!Face.Features.Visibility.IsValidIndex(Fold.Index)) return false;
        const FVector2D Moved=Face.Features.Visibility[Fold.Index]-Fold.Open;
        if (Moved.ContainsNaN()) return false;
        Change=FMath::Max(Change,Moved.Size());
    }
    if (Blink>.95 && Change<.18) return false;
    double Lo=10.,Hi=-10.;
    for (const auto& Lid:Face.Lids.Eyes)
    {
        if (Lid.Upper.Indices.Num()<8 || Lid.Lower.Indices.Num()<8) return false;
        for (double Y=2.32;Y<4.01;Y+=.12)
        {
            const auto Top=Lid.Upper.Sample(Y,Face.Skin);
            const auto Bottom=Lid.Lower.Sample(Y,Face.Skin);
            const double Gap=10.*(Top.Z-Bottom.Z);
            if (!FMath::IsFinite(Gap)) return false;
            Lo=FMath::Min(Lo,Gap);
            Hi=FMath::Max(Hi,Gap);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("BP_LIDS %d %.3f gap %.3f..%.3f mm"),Stage,Blink,Lo,Hi);
    const int32 Step=Stage%11;
    if (Step==5 && Blink<.95) return false;
    if ((Step==0 || Step==10) && (Blink>.01 || Hi<3.5)) return false;
    return Lo>-.72 && (Blink<.982 || Hi<.56);
}

void InspectFit(const FCourtMark& Mark,const Harbour::Player& Player,const Harbour::Rig& Rig,
                const FTransform& World,FVector& Aim,FVector& Look,float& Fov)
{
    Harbour::Pose Pose;
    Pose.Sample(Rig,Player);
    const auto Joint=[&](int32 I)
    {
        const auto& P=Pose.joint[I];
        return World.TransformPosition(FVector(P.z,P.x,P.y)*100.);
    };
    const int32 Upper=Mark.Area==EFitArea::Guide ? 10 : 13;
    Aim=Joint(Upper)*.21+Joint(Upper+1)*.52+Joint(Upper+2)*.27;
    Fov=16.7f;
    float Elevation=8.f;
    switch (Mark.Area)
    {
    case EFitArea::Palm: Aim=Joint(12); Fov=8.2f; Elevation=6.f; break;
    case EFitArea::Grip: Aim=Joint(15); Fov=10.4f; Elevation=14.f; break;
    case EFitArea::Shorts: Aim=Joint(0)*.58+(Joint(5)+Joint(8))*.21; Fov=26.f; break;
    case EFitArea::Shoe: Aim=(Joint(6)+Joint(9))*.5; Fov=32.f; Elevation=16.f; break;
    default: break;
    }
    const FVector Offset=FRotator(Elevation,Mark.Azimuth,0.).Vector();
    Look=World.TransformVector(Offset).GetSafeNormal();
}

bool MatchesShirt(UProceduralMeshComponent* Body,int32 Part,const FClubGeometry& Cloth)
{
    auto* Material=Body->GetMaterial(Part);
    const auto* Section=Body->GetProcMeshSection(Part);
    if (!Section || !Material || !Material->GetMaterial() ||
        Material->GetMaterial()->GetName()!=TEXT("M_CourtKit") ||
        Section->ProcVertexBuffer.Num()!=Cloth.SurfaceUV.Num() ||
        Cloth.SurfaceUV.Num()!=Harbour::MatchKit::PanelCount) return false;
    // Check GPU upload inputs again after the first pose. The dynamic
    // folds must make the trip with and without temporal smoothing.
    for (int32 I=0;I<Harbour::MatchKit::ShirtCount;I+=83)
    {
        const auto& V=Section->ProcVertexBuffer[I];
        if (V.UV3.X<=0. || !V.UV3.Equals(Cloth.SurfaceUV[I],.00001) ||
            V.Color.A!=Cloth.Colors[I].A) return false;
    }
    return true;
}

bool MatchesCuffs(UProceduralMeshComponent* Model,int32 Part,const FClubGeometry& Gear)
{
    auto* Material=Model->GetMaterial(Part);
    const auto* Section=Model->GetProcMeshSection(Part);
    if (!Section || !Material || !Material->GetMaterial() ||
        Material->GetMaterial()->GetName()!=TEXT("M_CourtWear") ||
        Section->ProcVertexBuffer.Num()!=Gear.SurfaceUV.Num() ||
        Gear.UV.Num()!=Gear.SurfaceUV.Num()) return false;
    // Verify the ring after the velocity streams have been updated. A
    // swapped or cleared UV channel stretches one row over a whole cuff.
    int32 Count=0;
    for (int32 I=0;I<Gear.SurfaceUV.Num();++I)
    {
        const auto& Vertex=Section->ProcVertexBuffer[I];
        if (!Vertex.UV3.Equals(Gear.SurfaceUV[I],.00001)) return false;
        if (Gear.SurfaceUV[I].IsNearlyZero()) continue;
        if (!Vertex.UV0.Equals(Gear.UV[I],.00001) ||
            FMath::Abs(Vertex.UV3.SizeSquared()-1.)>.0001) return false;
        ++Count;
    }
    using Fit=Harbour::WristFit;
    return Count==2*Fit::Around*(Fit::Rows+1);
}

bool MatchesHandle(UProceduralMeshComponent* Model,bool Detailed)
{
    const auto* Surface=Model->GetProcMeshSection(4);
    const auto* Material=Model->GetMaterial(4);
    if (!Surface || !Material || !Material->GetMaterial() ||
        Material->GetMaterial()->GetName()!=TEXT("M_CourtGrip")) return false;
    int32 Covered=0,Clear=0;
    for (const auto& V:Surface->ProcVertexBuffer)
    {
        if (V.Color.A!=0)
        {
            if (!V.UV0.IsNearlyZero() || !V.UV3.IsNearlyZero()) return false;
            continue;
        }
        if (V.UV0.X!=1. || V.UV0.Y<-.001 || V.UV0.Y>1. ||
            FMath::Abs(V.UV3.SizeSquared()-1.)>.0001) return false;
        if (V.Color.R<196) ++Covered;
        if (V.Color.R>245) ++Clear;
    }
    return Clear>12 && (!Detailed || Covered>28);
}

bool MatchesBrows(UProceduralMeshComponent* Head,const FHarbourExpression& Face)
{
    const auto* Part=Head->GetProcMeshSection(Face.HairSection+2);
    const auto* Forehead=Head->GetProcMeshSection(Face.SkinSection);
    const auto& Knots=Face.Brows.Knots;
    if (!Part || !Forehead || !Part->bSectionVisible || Knots.Num()<2800 || Knots.Num()%4 ||
        Part->ProcVertexBuffer.Num()!=2*Knots.Num()) return false;
    FVector Last=FVector::ZeroVector;
    int32 Shaded=0;
    for (int32 I=0;I<Knots.Num();++I)
    {
        const auto& Knot=Knots[I];
        const auto& A=Part->ProcVertexBuffer[2*I].Position;
        const auto& B=Part->ProcVertexBuffer[2*I+1].Position;
        const FVector Centre=.5*(A+B);
        const FVector Slide=Centre-Knot.Target(Face.Skin);
        if (Centre.ContainsNaN() || !((B-A)*.5).Equals(Knot.HalfWidth,.00001)) return false;
        if (I%4==0)
        {
            const auto& Skin=Forehead->ProcVertexBuffer;
            const double Shade=Skin[Knot.A].Color.A*Knot.Weights.X+Skin[Knot.B].Color.A*Knot.Weights.Y+
                               Skin[Knot.C].Color.A*Knot.Weights.Z;
            if (Shade>24.) ++Shaded;
            if (!Slide.IsNearlyZero(.00001) || FVector::DotProduct(Knot.Normal,Knot.Offset)>-.0069) return false;
        }
        else if (FMath::Abs((Centre-Last).Size()-Knot.Length)>.00001 ||
                 FMath::Abs(FVector::DotProduct(Knot.Normal,Slide))>.001) return false;
        Last=Centre;
    }
    return Shaded>Knots.Num()/5;
}

bool MatchesGroom(UProceduralMeshComponent* Head,const FHarbourExpression& Face)
{
    if (Face.HairSection==INDEX_NONE || Face.Lids.Section==INDEX_NONE) return false;
    if (!MatchesBrows(Head,Face)) return false;
    const auto* Fringe=Head->GetProcMeshSection(Face.Lids.Section);
    const auto& Roots=Face.Lids.Roots;
    if (!Fringe || !Fringe->bSectionVisible || Roots.Num()<100 ||
        Fringe->ProcVertexBuffer.Num()!=8*Roots.Num()) return false;
    // Check rendered positions. Each of the three segments must keep
    // its length on a full blink, squint or upwards glance.
    for (int32 J=0;J<Roots.Num();J+=11)
    {
        const auto Centre=[&](int32 I)
        {
            const int32 K=8*J+2*I;
            return .5*(Fringe->ProcVertexBuffer[K].Position+Fringe->ProcVertexBuffer[K+1].Position);
        };
        for (int32 I=0;I<3;++I)
            if (FMath::Abs((Centre(I+1)-Centre(I)).Size()-Roots[J].Size/3.)>.00005) return false;
    }
    const auto* Section=Head->GetProcMeshSection(Face.HairSection);
    const auto* Brush=Head->GetMaterial(Face.HairSection);
    if (!Section || !Brush || Brush->GetName()!=TEXT("M_CourtHair") ||
        Section->ProcVertexBuffer.Num()<10000) return false;
    // Sample both sides of the ribbon, including the final knot.
    const auto& V=Section->ProcVertexBuffer;
    for (int32 I=0;I<V.Num();I+=263)
    {
        const FVector& Axis=V[I].Tangent.TangentX;
        if (!Axis.IsNormalized() || FMath::Abs(FVector::DotProduct(Axis,V[I].Normal))>.001 ||
            FMath::Abs(V[I].UV0.X)!=1. || V[I].UV0.Y<0. || V[I].UV0.Y>1.) return false;
    }
    return V.Last().UV0.Y==1.;
}

bool MatchesSkin(UProceduralMeshComponent* Head,const FHarbourExpression& Face,const FString& Slot)
{
    using Key=Harbour::FaceAction;
    auto* Skin=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(Face.SkinSection));
    if (!Skin || Head->GetMaterial(Face.Features.Section)!=Skin || Head->GetMaterial(Face.Collar.Section)!=Skin)
        return false;
    for (const TCHAR* Layer:{TEXT("Press"),TEXT("Lift")})
    {
        auto* Map=Skin->K2_GetTextureParameterValue(FName(Layer));
        if (!Map || Map->GetName()!=Slot+TEXT("_")+Layer) return false;
    }
    const auto& A=Face.Focus.Actions;
    const FLinearColor Expected(A[Key::TightenL],A[Key::TightenR],A[Key::Clench],A[Key::Blow]);
    return Skin->K2_GetVectorParameterValue(TEXT("CheekPull")).Equals(Expected,.0001f);
}

// Rebuild the two displacement fields in channel order, using every
// key. This independently checks the boundaries of all worker ranges.
bool MatchesActions(const FFinalistRig::FPart& Part,const Harbour::StrokeExpression& Pose)
{
    TArray<FVector3f> Shift,Slope;
    Shift.SetNumZeroed(Part.Shift.Num());
    Slope.SetNumZeroed(Part.Slope.Num());
    for (int32 Action=0;Action<int32(Harbour::FaceAction::Count);++Action)
    {
        const float Weight=Pose.Weights[Action];
        if (FMath::Abs(Weight)<.0001f) continue;
        for (const auto& Key:Part.Channels[Action])
        {
            Shift[Key.Index]+=Key.Delta*Weight;
            Slope[Key.Index]+=Key.Normal*Weight;
        }
    }
    for (int32 I=0;I<Shift.Num();++I)
    {
        if (!Shift[I].Equals(Part.Shift[I],.000001f) ||
            !Slope[I].Equals(Part.Slope[I],.000001f)) return false;
    }
    return true;
}
}

// A fixed set of actual moments under the lighting of the first clay point.
// The inspection lens stays relative to the skull so a change to a camera
// operator cannot disguise a face, lid or shoulder regression.
void AHarbourGameMode::RunFinalistTest()
{
    using namespace Harbour;
    constexpr int32 Hold=6;
    const int32 Stage=FinalistFrame/Hold,Frame=FinalistFrame%Hold;
    const bool Fit=FParse::Param(FCommandLine::Get(),TEXT("BPFitStudy"));
    const bool Hands=FParse::Param(FCommandLine::Get(),TEXT("BPHandStudy"));
    const bool Eyes=FParse::Param(FCommandLine::Get(),TEXT("BPEyeStudy"));
    if (Stage==UE_ARRAY_COUNT(PortraitCues))
    {
        FinishDiagnostics(true,TEXT("FINALISTS"));
        return;
    }
    const auto& Mark=Eyes ? EyeCues[Stage] : Hands ? HandCues[Stage] : Fit ? FitCues[Stage] : PortraitCues[Stage];
    const int32 Who=Mark.Player;
    auto& Match=Tennis.Game;
    if (Frame==0)
    {
        if (Stage==0)
        {
            Tennis.Openings=true;
            Tennis.AutoReplays=false;
            Tennis.Options.Values[Preferences::Introductions]=1;
            Controls Keys;
            Keys.Solana=true;
            Tennis.Update(Keys,0);
            SyncFinalLighting(false);
        }
        const auto AtCue=[&]
        {
            if (Mark.Hits==-1)
                return Tennis.IntroShot()==Who+1;
            if (Tennis.Introducing()) return false;
            if (Mark.Hits==-2) return Match.State==Phase::Toss && Match.Clock>=.39f;
            if (Mark.Hits==-3) return Match.State==Phase::Point;
            if (Mark.Hits==-4) return Match.State==Phase::Toss;
            return Match.Hits==Mark.Hits;
        };
        for (int32 I=0;I<7200 && !AtCue();++I) Tennis.Update({},Harbour::Session::Step);
        if (!AtCue() || !Tennis.InFinal())
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS cue %d missed, hits %d"),Stage,Match.Hits);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        for (int32 I=0;I<Mark.Steps;++I) Tennis.Update({},Harbour::Session::Step);
        FeaturedPlayer=Who;
        View->Time=.37f*Stage;
    }
    Tennis.ReplaySeek=Frame==0;
    Present(0);
    if (!Heads[Who] || !View->Expressions[Who].Rig.Ready() || !View->Expressions[Who].Focus.Initialized ||
        View->Expressions[Who].Lids.Contact.IsEmpty() ||
        Match.Players[Who].Identity!=(Who ? 7 : 0))
    {
        FinishDiagnostics(false,TEXT("FINALISTS"));
        return;
    }
    if (Frame==Hold-2)
    {
        const auto& Expression=View->Expressions[Who];
        const auto& Pose=Expression.Focus.Actions;
        if (Eyes && !CheckAperture(Expression,Stage))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS eye opening at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        if (Mark.Hits>0 && !Expression.Sample.Reused())
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS held face rebuilt at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        for (const auto& Eye:Expression.Eyes)
        {
            bool Valid=!Eye.Direction.IsEmpty() && Eye.OpticalNormals.Num()==Eye.Direction.Num();
            for (int32 I=0;Valid && I<Eye.Direction.Num();++I)
            {
                const FVector& N=Eye.OpticalNormals[I];
                Valid=N.IsNormalized() && FVector::DotProduct(N,Eye.Direction[I])>.95;
            }
            if (!Valid)
            {
                UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS invalid cornea at %d"),Stage);
                FinishDiagnostics(false,TEXT("FINALISTS"));
                return;
            }
        }
        const bool ClayKey=KeyLight==EKeyLight::ClayShadows || KeyLight==EKeyLight::ClayFill;
        if (!ClayKey || !MatchesGroom(Heads[Who],Expression))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS lighting or hair detail mismatch at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        const auto& Athlete=View->Bodies[Who];
        if (!MatchesHandle(Bodies[Who],Athlete.Detail==Harbour::KitDetail::CloseUp))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS overgrip illumination mismatch at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        if (Athlete.Detail==Harbour::KitDetail::CloseUp &&
            (Athlete.ArmSites.IsEmpty() || Athlete.LegSites.IsEmpty() ||
             Athlete.LegSites.Num()+Athlete.ArmSites.Num()!=Athlete.Geometry.Points.Num() ||
             Athlete.Geometry.SurfaceUV.Num()!=Athlete.Geometry.Points.Num() ||
             Athlete.Geometry.Colors.Num()!=Athlete.Geometry.Points.Num()))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS incomplete limb coverage at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        if (Athlete.Detail==Harbour::KitDetail::CloseUp &&
            !MatchesCuffs(Bodies[Who],int32(View->Athlete.parts.size())+2,Athlete.Accessories))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS incomplete wristband at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        if (Athlete.Detail==Harbour::KitDetail::CloseUp &&
            !MatchesShirt(Bodies[Who],int32(View->Athlete.parts.size()),Athlete.Clothing))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS missing shirt folds at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        if (!MatchesSkin(Heads[Who],Expression,Who ? TEXT("Tour07") : TEXT("Home")))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS facial material mismatch at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
        if (!Expression.Detailed || !MatchesActions(Expression.Rig.Face,Pose) ||
            !MatchesActions(Expression.Rig.Dentition,Pose))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_FINALISTS facial action mismatch at %d"),Stage);
            FinishDiagnostics(false,TEXT("FINALISTS"));
            return;
        }
    }
    const FVector Skull=Heads[Who]->GetComponentLocation();
    const FQuat Orientation=Heads[Who]->GetComponentQuat();
    const bool Wide=Mark.Area==EFitArea::Torso;
    FVector Look=Orientation.RotateVector(FRotator(-5.,Mark.Azimuth,0.).Vector());
    FVector Aim=Skull+Orientation.RotateVector(FVector(6.,0.,-3.4))-FVector(0.,0.,Wide ? 21. : 0.);
    float Fov=Wide ? 30.4f : 12.8f;
    if (Eyes)
    {
        Aim=Skull+Orientation.RotateVector(FVector(9.,0.,.48));
        Fov=5.15f;
    }
    else if (Fit || Hands)
        InspectFit(Mark,Match.Players[Who],View->Athlete.rig,Bodies[Who]->GetComponentTransform(),Aim,Look,Fov);
    const FVector Eye=Aim+Look*308.;
    if (Mark.Area==EFitArea::Palm)
    {
        // The inspection lens replaces the broadcast lens after
        // Present, so evaluate the ball at the new magnification.
        UpdateBallCover(FVector::Distance(Eye,Ball->GetComponentLocation()),0.f,true,false,nullptr,Fov);
    }
    auto* Lens=TV->GetCameraComponent();
    Lens->SetFieldOfView(Fov);
    BroadcastLook::SubjectLens(Lens->PostProcessSettings,Fov,308.,0.,true);
    TV->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
    if (Frame==Hold-2)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Finalists%02d.png"),Stage),false,false);
    ++FinalistFrame;
}
