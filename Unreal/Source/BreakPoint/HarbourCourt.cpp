#include "HarbourCourt.h"
#include "PlayerLayers.h"
#include "RacketCap.h"
#include "HarbourFace.h"
#include "PlayerLook.h"
#include "PlayerWork.h"
#include "Apparel.h"
#include "SolanaWarmup.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"

namespace
{
using Harbour::Vec;
FVector Court(Vec P) {return FVector(P.z,P.x,P.y);}
FLinearColor Colour(Vec C) {return FLinearColor(C.x,C.y,C.z,1.f);}

// At broadcast distance a 3 mm cord is about 0.13 pixels. Give the rendered
// mesh enough coverage to survive temporal filtering at 720p. The simulation
// uses the centre of the net and the outside of each painted line.
void ImproveCourtVisibility(int32 Part,TArray<FVector>& Points)
{
    constexpr int32 PaintSection=2, CordSection=5;
    if (Part==CordSection)
    {
        // The venue exporter uses two four-vertex rings per net strand.
        for (int32 I=0; I+3<Points.Num(); I+=4)
        {
            FVector Centre=(Points[I]+Points[I+1]+Points[I+2]+Points[I+3])*.25;
            for (int32 K=I; K<I+4; ++K)
                Points[K]=Centre+(Points[K]-Centre)*5.5;
        }
    }
    if (Part==PaintSection)
    {
        for (FVector& P:Points)
        {
            // Only extend the inward-facing edge on the far side. Values in cm.
            if (P.Z<0 || P.Z>.5 || FMath::Abs(P.Y)>549.) continue;
            if (FMath::IsNearlyEqual(P.X,635.,.01) && FMath::Abs(P.Y)>406.) P.X-=9.;
            if (FMath::IsNearlyEqual(P.X,1178.5,.01) && FMath::Abs(P.Y)>548.) P.X-=9.;
        }
    }
}

void Dye(UMeshComponent* Model,int32 Part,UMaterialInterface* Parent,FLinearColor Tint)
{
    UMaterialInstanceDynamic* Mat=UMaterialInstanceDynamic::Create(Parent,Model);
    Mat->SetVectorParameterValue(TEXT("Color"),Tint);
    Model->SetMaterial(Part,Mat);
}

bool ReadContent(const TCHAR* Name,TArray<uint8>& Bytes)
{
    FString AssetPath=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("Match"),Name);
    return FFileHelper::LoadFileToArray(Bytes,*AssetPath);
}

}

void FClubGeometry::Build(UProceduralMeshComponent* Mesh,int32 Part,UMaterialInterface* Paint,FLinearColor Tint)
{
    Mesh->CreateMeshSection(Part,Points,Faces,Normals,UV,{},{},SurfaceUV,Colors,Tangents,false);
    Dye(Mesh,Part,Paint,Tint);
}

// The body and strings are posed on the CPU. Unreal already accounts for
// component movement, so send only the change inside each mesh. The material
// uses these coordinates exclusively in the previous-frame vertex pass.
void FClubGeometry::UpdatePlayer(UProceduralMeshComponent* Mesh,int32 Part,bool WriteVelocity,bool WriteSurface)
{
    static const bool Deform=!FParse::Param(FCommandLine::Get(),TEXT("BPNoDeformation"));
    const FProcMeshSection* Previous=Mesh->GetProcMeshSection(Part);
    // Performance with FXAA has no temporal filter and no motion blur.
    // UV0 is fixed for the lifetime of a section. Both unused velocity
    // streams are rebuilt from the previous positions when re-enabled.
    if (Deform && WriteVelocity && Previous && Previous->ProcVertexBuffer.Num()==Points.Num())
    {
        const FTransform& World=Mesh->GetComponentTransform();
        PriorXY.SetNumUninitialized(Points.Num());
        PriorZ.SetNumUninitialized(Points.Num());
        for (int32 I=0;I<Points.Num();++I)
        {
            const FVector Shift=World.TransformVector(Previous->ProcVertexBuffer[I].Position-Points[I]);
            PriorXY[I]=FVector2D(Shift.X,Shift.Y);
            PriorZ[I]=FVector2D(Shift.Z,0.);
        }
        const TArray<FVector2D> Empty;
        Mesh->UpdateMeshSection(Part,Points,Normals,{},PriorXY,PriorZ,WriteSurface ? SurfaceUV : Empty,Colors,Tangents);
    }
    else if (WriteSurface) Mesh->UpdateMeshSection(Part,Points,Normals,{},{},{},SurfaceUV,Colors,Tangents);
    else Mesh->UpdateMeshSection(Part,Points,Normals,{},Colors,Tangents);
}

bool FHarbourView::Load(UProceduralMeshComponent* Club,UMaterialInterface* Paint,UMaterialInterface* CourtPaint)
{
    TArray<uint8> Bytes;
    if (!ReadContent(TEXT("Player.bin"),Bytes) || !Athlete.Load({Bytes.GetData(),size_t(Bytes.Num())})) return false;
    Harbour::RacketCap::Fit(Athlete);
    if (!Harbour::StringBed::Fit(Athlete))
        UE_LOG(LogTemp,Warning,TEXT("BREAKPOINT_STRINGS no replaceable string bed"));
    for (int32 Part=0;Part<int32(Athlete.parts.size());++Part)
    {
        auto& Source=Athlete.parts[Part];
        if (Part==0) Harbour::FitUpperLegs(Source);
        if (Harbour::IsFabric(Part)) Harbour::Tailor(Source);
        if (Part==6 || Part==7 || Part==11)
        {
            // Keep the top of the sleeve on the shoulder yoke as the humerus
            // rotates. Let the cuff follow the arm through the serving motion.
            for (auto& V:Source.vertices)
            {
                if (V.primary!=10 && V.primary!=13) continue;
                const float Yoke=Harbour::Ease(.427f,.525f,V.point.y);
                V.secondary=1;
                V.mix=.85f*Yoke;
                const float Side=V.point.x<0 ? -1.f : 1.f;
                V.point.x-=Side*.035f*Yoke;
                V.point.y+=.019f*Yoke;
                const float Seam=Harbour::Ease(.18f,.28f,FMath::Abs(V.point.x));
                V.point.y-=.014f*Yoke*Seam;
            }
        }
    }
    const bool Pavilion=ReadContent(TEXT("Pavilion.bin"),Bytes);
    if (!Pavilion && !ReadContent(TEXT("Club.bin"),Bytes)) return false;
    auto* Hard=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Hard.M_Hard"));
    auto* Lines=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Lines.M_Lines"));
    auto* Cord=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Weave.M_Weave"));
    if (!Cord) Cord=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Cord.M_Cord"));
    if (Hard && Lines) BuildSurface(Club,Hard);
    auto* Seats=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Seats.M_Seats"));
    auto* Light=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Beacon.M_Beacon"));
    bool Loaded=Harbour::LoadClub({Bytes.GetData(),size_t(Bytes.Num())},
        [this,Club,Paint,CourtPaint,Cord,Seats](int32 Part,Vec Tint,const auto& Vertices,const auto& Indices)
    {
        FClubGeometry Buffer;
        if (Part<2 && CustomFloor) return;
        if (Part==5 && Cord)
        {
            Buffer.BuildNet(Club,Part,Cord);
            return;
        }
        Buffer.Points.Reserve(int32(Vertices.size()));
        for (Vec V:Vertices)
        {
            Buffer.Points.Emplace(100*V.y,100*V.x,100*V.z);
            Buffer.UV.Emplace(.5f+V.x/23.9f,.5f+V.y/37.8f);
        }
        ImproveCourtVisibility(Part,Buffer.Points);
        if (Part==2 && CustomFloor)
        {
            // Skip only the old raised lines and tape. Seating and the
            // net-side fixtures share this paint batch.
            for (size_t K=0;K<Indices.size();K+=3)
            {
                const FVector& P=Buffer.Points[Indices[K]];
                if (FMath::Abs(P.X)<1190 && FMath::Abs(P.Y)<640 && P.Z<=110) continue;
                Buffer.Faces.Append(&Indices[K],3);
            }
        }
        else Buffer.Faces.Append(Indices.data(),int32(Indices.size()));
        Buffer.Normals.Init(FVector::ZeroVector,Buffer.Points.Num());
        for (int32 I=0;I<Buffer.Faces.Num();I+=3)
        {
            int32 A=Buffer.Faces[I],B=Buffer.Faces[I+1],C=Buffer.Faces[I+2];
            FVector N=FVector::CrossProduct(Buffer.Points[C]-Buffer.Points[A],Buffer.Points[B]-Buffer.Points[A]);
            Buffer.Normals[A]+=N;
            Buffer.Normals[B]+=N;
            Buffer.Normals[C]+=N;
        }
        for (FVector& N:Buffer.Normals) N=N.GetSafeNormal();
        auto* Base=Paint;
        if (Part<2 && CourtPaint) Base=CourtPaint;
        else if (Seats)
        {
            Buffer.ShadeStands();
            Base=Seats;
        }
        Buffer.Build(Club,Part,Base,Colour(Tint));
        if (Part>=2) Venue.Bind(Part,Colour(Tint));
    });
    if (Loaded && CustomFloor) MarkCourt(Club,Lines);
    if (Loaded && Light) AddLights(Club,Light);
    if (Loaded && Pavilion)
    {
        Venue.Build(Club);
        FillStadium(Club);
    }
    return Loaded;
}

template<class KitType> void FHarbourView::Dress(KitType& Jersey,UProceduralMeshComponent* Model,UMaterialInterface* Material,
                         const Harbour::Pose& Pose,bool Away,const Harbour::Player& Player,bool Initial)
{
    auto& Binding=Bodies[Away?1:0];
    auto& Garment=Binding.Clothing;
    const int32 Identity=Player.Identity;
    const float Damp=Harbour::Ease(.04f,.58f,Player.Fatigue);
    Jersey.Fit(Pose,Away,Time,FMath::Max(Player.Run,Player.Effort),Identity,Player.Cloth,Damp,
               Binding.Tension,Binding.Sleeves.Band[0].Length>0 ? &Binding.Sleeves : nullptr,
               [](int Count,const auto& Panel)
               {
                   FPlayerWork::ForEach(Count,1,Panel);
               });
    const int32 Index=int32(Athlete.parts.size());
    const int32 N=int32(Jersey.Vertices.size());
    const int32 FoldCount=int32(Jersey.Tension.size());
    const uint8 Moisture=uint8(FMath::RoundToInt(255.f*(.18f+.82f*Damp)));
    if (Initial)
    {
        Garment.Points.SetNumUninitialized(N);
        Garment.Normals.SetNumUninitialized(N);
        Garment.UV.SetNumUninitialized(N);
        Garment.Colors.SetNumUninitialized(N);
        Garment.SurfaceUV.Reset();
        if (FoldCount)
        {
            Garment.SurfaceUV.SetNumZeroed(N);
            if (auto* Knit=LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/Harbour/M_CourtKit.M_CourtKit"),nullptr,LOAD_NoWarn)) Material=Knit;
        }
        Garment.Faces.Reset();
        Garment.Faces.Append(Jersey.Triangles.data(),int32(Jersey.Triangles.size()));
    }
    for (int32 I=0;I<N;++I)
    {
        const auto& V=Jersey.Vertices[I];
        Garment.Points[I]=Court(V.Position)*100;
        Garment.Normals[I]=Court(V.Normal);
        if (Initial) Garment.UV[I]=FVector2D(V.U,V.V);
        Garment.Colors[I]=Colour(V.Color).ToFColor(false);
        if (I<FoldCount)
        {
            const auto& Weave=Jersey.Tension[I];
            Garment.SurfaceUV[I]=FVector2D(Weave.Gather,Weave.Fold);
            Garment.Colors[I].A=Moisture;
        }
    }
    if (Initial)
    {
        Garment.Build(Model,Index,Material,FLinearColor::White);
        if (auto* MID=Cast<UMaterialInstanceDynamic>(Model->GetMaterial(Index)))
        {
            MID->SetScalarParameterValue(TEXT("Pattern"),float(Identity));
            MID->SetVectorParameterValue(TEXT("Thread"),PlayerLook::Color(Harbour::Profile(Identity).Trim));
        }
    }
    else Garment.UpdatePlayer(Model,Index,WriteVelocity,FoldCount>0);
}

void FHarbourView::FitAccessories(UProceduralMeshComponent* Model,UMaterialInterface* Material,
                                  const Harbour::Pose& Pose,const Harbour::BodyPose& Body,bool Away,bool Initial)
{
    const int32 Index=int32(Athlete.parts.size())+2;
    auto& Binding=Bodies[Away?1:0];
    auto& Wear=Binding.Shoes();
    auto& Buffer=Binding.Accessories;
    const bool Detail=Binding.Detail==Harbour::KitDetail::CloseUp;
    if (Initial)
    {
        Buffer={};
        UMaterialInterface* Cotton=Detail ? LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Harbour/M_CourtWear.M_CourtWear"),nullptr,LOAD_NoWarn) : nullptr;
        auto Count=int32(Wear.Vertices.size());
        Buffer.Points.SetNumUninitialized(Count);
        Buffer.Normals.SetNumUninitialized(Count);
        Buffer.UV.Reserve(Count);
        Buffer.Colors.Reserve(Count);
        if (Cotton) Buffer.SurfaceUV.Reserve(Count);
        for (const auto& V:Wear.Vertices)
        {
            // UV1/2 contain velocity. Keep the wrap in UV3 and the
            // course height in UV0, stationary in the moving fabric.
            if (Cotton && V.Stitch>=0)
            {
                const auto Yarn=Harbour::WristFit::Thread(V.Stitch);
                Buffer.SurfaceUV.Emplace(Yarn.x,Yarn.y);
                Buffer.UV.Emplace(0.f,Yarn.z);
            }
            else
            {
                if (Cotton) Buffer.SurfaceUV.Add(FVector2D::ZeroVector);
                Buffer.UV.Emplace(V.U,V.V);
            }
            Buffer.Colors.Emplace(Colour(V.Tint).ToFColor(false));
        }
        if (Cotton) Material=Cotton;
        Buffer.Faces.Append(Wear.Indices.data(),int32(Wear.Indices.size()));
    }
    Harbour::WristFit Wrists;
    Wrists.Measure(Body,Binding.Mesh(),[&](int I)
    {
        const auto& V=Binding.Geometry.Points[I];
        return Vec{float(V.Y*.01),float(V.Z*.01),float(V.X*.01)};
    });
    auto Attachments=Harbour::CourtWear::Fit(Pose,Body);
    FPlayerWork::ForEach(Buffer.Points.Num(),1800,[&](int32 I)
    {
        const auto& V=Wear.Vertices[I];
        Vec Point,Normal;
        Harbour::CourtWear::Mount(V,Attachments,Point,Normal,&Wrists);
        Buffer.Points[I]=Court(Point)*100;
        Buffer.Normals[I]=Court(Normal);
    });
    if (Initial) Buffer.Build(Model,Index,Material,FLinearColor::White);
    else Buffer.UpdatePlayer(Model,Index,WriteVelocity);
    if (Detail && !Buffer.SurfaceUV.IsEmpty())
    {
        if (auto* MID=Cast<UMaterialInstanceDynamic>(Model->GetMaterial(Index)))
            MID->SetScalarParameterValue(TEXT("Moisture"),Binding.Tension.Heat);
    }
}

void FHarbourView::FBodyBinding::BindLimbs(const Harbour::BodyMesh& Source)
{
    // Negative UV3.x marks a leg. Positive values run down an arm.
    // UV1 and UV2 stay available for the previous positions.
    const int32 Count=int32(Source.Vertices.size());
    Geometry.SurfaceUV.Init(FVector2D::ZeroVector,Count);
    Geometry.Colors.Init(FColor(128,0,0,255),Count);
    ArmSites.Reserve(Count);
    Palm.Bind(Source.Vertices);
    for (int32 I=0;I<Count;++I)
    {
        const auto& V=Source.Vertices[I];
        if (V.Segment<10)
        {
            const auto Leg=Harbour::LegSurface::Site::Bind(I,V);
            LegSites.Add(Leg);
            Geometry.SurfaceUV[I]=FVector2D(-Leg.Along,Leg.Across);
            continue;
        }
        const auto Site=Harbour::ArmSurface::Site::Bind(I,V,Source.Arms);
        ArmSites.Add(Site);
        if (Harbour::GripLight::Finger(V)) Pads.Add(I);
        Geometry.SurfaceUV[I]=FVector2D(Site.Along,Site.Across);
    }
}

void FHarbourView::FBodyBinding::LightLimbs(const Harbour::Pose& Pose,const Harbour::BodyPose& Body,const Harbour::Player& Player)
{
    const Harbour::ArmSurface Light(Pose,Body,Tension,Sleeves);
    Grip.Measure(Pose,Pads,[&](int I)
    {
        const auto& P=Geometry.Points[I];
        return Harbour::Vec{float(P.Y*.01),float(P.Z*.01),float(P.X*.01)};
    });
    const auto Pack=[](float x){return uint8(FMath::RoundToInt(255.f*FMath::Clamp(x,0.f,1.f)));};
    const Harbour::LegSurface Legs(Pose,Player,Tension);
    for (const auto& Site:LegSites)
    {
        const auto& P=Geometry.Points[Site.Index];
        const auto Value=Legs.At(Site,{float(P.Y*.01),float(P.Z*.01),float(P.X*.01)});
        Geometry.Colors[Site.Index]=FColor(Pack(.5f+.5f*Site.Front),0,Pack(Value.Tension),Pack(.4f+10.f*Value.Clearance));
    }
    FPlayerWork::ForEach(ArmSites.Num(),2150,[&](int32 I)
    {
        const auto& Site=ArmSites[I];
        const auto& P=Geometry.Points[Site.Index];
        const auto& N=Geometry.Normals[Site.Index];
        const Harbour::Vec Point{float(P.Y*.01),float(P.Z*.01),float(P.X*.01)};
        const Harbour::Vec Normal{float(N.Y),float(N.Z),float(N.X)};
        auto Value=Light.At(Site,Point,Normal);
        if (Site.Side==0 && Site.Along>1.67f) Value.Shadow=Palm.Shade(Value.Shadow,Point,Normal);
        // The last byte carries distance from the moving fabric. Range
        // is -40 to +60 mm, well under half a millimetre per step.
        Geometry.Colors[Site.Index]=FColor(Pack(.5f+.5f*Site.Front),Pack(Value.Shadow),
                                           Pack(Value.Tension),Pack(.4f+10.f*Value.Clearance));
    });
}

bool FHarbourView::FitBody(UProceduralMeshComponent* Model,UMaterialInterface* Material,const Harbour::Pose& Pose,
                           const Harbour::Player& P,bool Away,bool Initial)
{
    auto& Binding=Bodies[Away?1:0];
    auto& Source=Binding.Mesh();
    auto& Buffer=Binding.Geometry;
    UMaterialInterface* Skin=nullptr;
    if (Initial)
    {
        Buffer={};
        Binding.ArmSites.Reset();
        Binding.LegSites.Reset();
        Binding.Pads.Reset();
        if (Harbour::StrokeExpression::Fitted(P.Identity) && Binding.Detail==Harbour::KitDetail::CloseUp)
            Skin=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HarbourPlayers/M_FinalistBody.M_FinalistBody"),nullptr,LOAD_NoWarn);
        const bool Limbs=Skin!=nullptr;
        if (!Skin) Skin=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HarbourPlayers/M_Athlete.M_Athlete"),nullptr,LOAD_NoWarn);
        if (!Skin) return false;
        if (Binding.Skin.Vertices.empty())
        {
            TArray<uint8> Bytes;
            const FString File=HarbourFace::PlayerDirectory()/(FString(UTF8_TO_TCHAR(P.Description().Slot))+TEXT(".skin"));
            if (!FFileHelper::LoadFileToArray(Bytes,*File) ||
                !Binding.Skin.Load({Bytes.GetData(),size_t(Bytes.Num())},P.Scale())) return false;
            const auto Colors=Harbour::KitPalette::Of(P.Identity);
            Binding.Wear.Build(Colors.Insert,Colors.Edge);
            Harbour::AtCourtDistance(Binding.Skin,Binding.SmallSkin);
            Harbour::AtCourtDistance(Binding.Wear,Binding.SmallWear);
            // The middle distance mesh can also be used by either
            // athlete in a Performance replay. Build it before the cut.
            Harbour::AtCourtDistance(Binding.Skin,Binding.TrackSkin,1.51f);
            Harbour::AtCourtDistance(Binding.Wear,Binding.TrackWear,1.44f);
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_BODY player=%d vertices=%d distant=%d shoes=%d"),
                   int32(Away),int32(Binding.Skin.Vertices.size()),int32(Binding.SmallSkin.Vertices.size()),
                   int32(Binding.SmallWear.Vertices.size()));
        }
        const auto N=int32(Source.Vertices.size());
        Buffer.Points.SetNumUninitialized(N);
        Buffer.Normals.SetNumUninitialized(N);
        Buffer.UV.Reserve(N);
        for (const auto& V:Source.Vertices) Buffer.UV.Emplace(V.U,V.V);
        if (Limbs) Binding.BindLimbs(Source);
        Buffer.Faces.Append(Source.Indices.data(),int32(Source.Indices.size()));
    }
    if (Source.Vertices.empty()) return false;
    Harbour::BodyPose Body(Pose,P);
    // Seat the fingertips using the same fitted hand at every camera
    // distance. The wristband follows the corrected joint below.
    Binding.Skin.SettleFingertips(Pose,P,Body);
    FPlayerWork::Ranges(Buffer.Points.Num(),1450,[&](int32 Begin,int32 End)
    {
        Source.SkinRange(Body,Binding.Tension,Begin,End,[&](int I,Vec Pos,Vec N)
        {
            Buffer.Points[I]=Court(Pos)*100;
            Buffer.Normals[I]=Court(N).GetSafeNormal();
        });
    });
    FitAccessories(Model,Material,Pose,Body,Away,Initial);
    if (ClosePlayer==int32(Away) || Paired)
    {
        const auto Read=[&](int I,bool Normal=false)
        {
            const auto& V=Normal ? Buffer.Normals[I] : Buffer.Points[I];
            return Harbour::Vec{float(V.Y),float(V.Z),float(V.X)};
        };
        auto& Directions=Binding.Directions;
        if (Initial || Directions.size()!=Source.Vertices.size())
            Harbour::SurfaceDirection::Bind(Directions,Source,Read);
        Buffer.Tangents.SetNum(Buffer.Points.Num());
        FPlayerWork::ForEach(Buffer.Points.Num(),2900,[&](int32 I)
        {
            const auto& Basis=Directions[I];
            Buffer.Tangents[I]=FProcMeshTangent(Court(Basis.Tangent(I,Read(I,true),Read)),Basis.Flip);
        });
    }
    else if (!Buffer.Tangents.IsEmpty()) Buffer.Tangents.Reset();
    Binding.Sleeves.Measure(Body,Binding.Tension,Source,[&](int I)
    {
        const auto& V=Buffer.Points[I];
        return Harbour::Vec{float(V.Y*.01),float(V.Z*.01),float(V.X*.01)};
    });
    if (!Binding.ArmSites.IsEmpty())
    {
        if (P.ServingStance && !Portrait)
        {
            const auto Local=Model->GetComponentTransform().InverseTransformPosition(Binding.WorldBall)*.01;
            const Harbour::Vec Centre{float(Local.Y),float(Local.Z),float(Local.X)};
            if ((Centre-Body.Parts[12].Origin).Length()<.31f)
                Binding.Palm.Measure(Centre,P.Scale(),[&](int I)
                {
                    const auto& Pos=Buffer.Points[I];
                    return Harbour::Vec{float(Pos.Y*.01),float(Pos.Z*.01),float(Pos.X*.01)};
                });
        }
        Binding.LightLimbs(Pose,Body,P);
    }
    const int32 Index=int32(Athlete.parts.size())+1;
    if (Initial)
    {
        FLinearColor Tone=PlayerLook::BodyTint(P.Identity);
        Buffer.Build(Model,Index,Skin,Tone);
    }
    else Buffer.UpdatePlayer(Model,Index,WriteVelocity);
    if (auto* Instance=Cast<UMaterialInstanceDynamic>(Model->GetMaterial(Index)))
        Instance->SetScalarParameterValue(TEXT("Exertion"),Binding.Tension.Heat);
    return true;
}

void FHarbourView::FPlayerPart::ShadeTape(const Harbour::GripLight* Grip)
{
    if (Tape.IsEmpty()) return;
    for (const auto& Site:Tape)
    {
        const float Cover=Grip ? Grip->Shadow(Site) : 0.f;
        // Grip alpha selects the matte coating on M_Carbon. The
        // untouched frame, strings and trims keep their original gloss.
        const auto Light=[Cover](float Falloff)
        {
            return uint8(FMath::RoundToInt(255.f-Falloff*Cover));
        };
        Buffer.Colors[Site.Index]=FColor(Light(177.f),Light(191.f),Light(197.f),0);
    }
}

void FHarbourView::DrawPlayer(UProceduralMeshComponent* Model,UProceduralMeshComponent* Head,const Harbour::Player& Player,bool Away,UMaterialInterface* Paint,UMaterialInterface* Skin,UMaterialInterface* Fabric,UMaterialInterface* KitMaterial,
                              const Harbour::PlayerFocus* Recorded,bool OutsideFrame,const Harbour::SolanaWarmup& Intro)
{
    // During a comparison the visiting slot shares the near baseline.
    const bool Far=Away && !Paired;
    const float Facing=(Far?180.f:0.f)+Player.Hand*FMath::RadiansToDegrees(Player.WalkYaw);
    Model->SetWorldLocationAndRotation(FVector(Player.Z*100,Player.X*100,0),FRotator(0,Facing,0));
    const float Scale=Player.Scale();
    const float Side=float(Player.Hand);
    Model->SetWorldScale3D(FVector(Scale,Scale*Side,Scale));
    Harbour::Pose Pose;
    Pose.Sample(Athlete.rig,Player);
    // The match, replay and player studies already carry a breathing
    // cycle in the recorded pose. A second wall-clock offset would pop
    // on the first frame of a stroke and drift during a paused replay.
    if (Intro.Active) Intro.Prepare(Pose,Player);
    else if (Portrait || !Player.Trunk.Active())
    {
        const float Look=FMath::Clamp((BallPosition.x-Player.X)*Side*(Far?-.077f:.077f),-.49f,.49f);
        Harbour::Settle(Pose,Player,Time+(Away?1.7f:0.f),Look);
    }
    if (Portrait && ClosePlayer==int32(Away)) Harbour::Lineup(Pose,Player,Time);
    for (int32 F:{0,1})
    {
        int32 I=(Away?2:0)+F,Foot=F?9:6;
        const auto& Basis=Pose.bone[Foot];
        const Harbour::ShoeRoll Roll(Harbour::ShoeRoll::Pitch(Basis));
        auto ContactPoint=[&](float Depth)
        {
            const auto V=Pose.joint[Foot]+Basis.Apply(Roll.Local(Depth));
            return Model->GetComponentTransform().TransformPosition(Court(V)*100.);
        };
        auto& Patch=Prints[I];
        Patch.Heel=ContactPoint(-.031f);
        Patch.Pad=ContactPoint(.105f);
        Patch.Tip=ContactPoint(.168f);
        Patch.Along=(Patch.Tip-Patch.Heel).GetSafeNormal2D();
        Patch.Scale=Scale;
    }
    auto& Expression=Expressions[Away?1:0];
    if (Head)
    {
        if (Recorded && Recorded->Initialized)
        {
            Expression.Focus=*Recorded;
            Pose.bone[3]=Recorded->Orientation();
        }
        else Expression.Focus.Track(Player,Pose,BallPosition,Tracking,Far,Portrait && ClosePlayer==int32(Away),Time,Delta);
        if (Intro.Active) Intro.Look(Expression.Focus,Pose);
        Harbour::PlayerFocus::SeatHead(Pose,Expression.Focus.Brace);
    }
    const bool Initial=Model->GetNumSections()==0;
    FloorLights.Capture(Away?1:0,Model->GetComponentTransform(),Pose);
    // The root, gaze, shoes and projected shadows stay on the same clock
    // as the visible player. Only skip skinning and vertex uploads. Build
    // the initial sections even when a point opens on a tight angle.
    if (OutsideFrame && !Initial) return;
    const bool Tailored=KitMaterial && Head;
    auto& BindingForView=Bodies[Away?1:0];
    const bool FaceDetail=Paired || ClosePlayer==int32(Away);
    const auto Detail=FaceDetail ? (CompactKit ? Harbour::KitDetail::Tracking : Harbour::KitDetail::CloseUp) :
        !Away && NearKit ? Harbour::KitDetail::Tracking : Harbour::KitDetail::Broadcast;
    const bool Rebuild=Initial || Detail!=BindingForView.Detail;
    BindingForView.Detail=Detail;
    BindingForView.Tension=Harbour::MuscleLoad::From(Pose,Player);
    double Stamp=PlayerTiming.Start();
    const bool Body=Tailored && FitBody(Model,KitMaterial,Pose,Player,Away,Rebuild);
    if (!Body) BindingForView.Sleeves={};
    PlayerTiming.Mark(Stamp,PlayerTiming.Body);
    if (Tailored)
    {
        if (Detail==Harbour::KitDetail::CloseUp) Dress(Kit,Model,KitMaterial,Pose,Away,Player,Rebuild);
        else if (Detail==Harbour::KitDetail::Tracking) Dress(RailKit,Model,KitMaterial,Pose,Away,Player,Rebuild);
        else Dress(Match,Model,KitMaterial,Pose,Away,Player,Rebuild);
    }
    PlayerTiming.Mark(Stamp,PlayerTiming.Clothing);
    if (Head)
    {
        const auto Collar = !Tailored ? Pose.joint[2] :
            Detail==Harbour::KitDetail::CloseUp ? Kit.Collar :
            Detail==Harbour::KitDetail::Tracking ? RailKit.Collar : Match.Collar;
        Expression.Animate(Head,Pose,Collar,FaceDetail,Evening);
    }
    PlayerTiming.Mark(Stamp,PlayerTiming.Face);
    auto& Parts=PlayerParts[Away?1:0];
    const auto& Flex=Rackets[Away?1:0];
    if (Initial)
    {
        const Harbour::PlayerLayers Layers{Away,Head!=nullptr,Tailored,Body};
        Parts.SetNum(int32(Athlete.parts.size()));
        int32 Total=0,Visible=0;
        std::vector<int32_t> Faces;
        for (int32 Part=0;Part<Parts.Num();++Part)
        {
            const auto& Source=Athlete.parts[Part];
            auto& Binding=Parts[Part];
            Binding={};
            FClubGeometry& Buffer=Binding.Buffer;
            Layers.Bind(Part,Source,Binding.Indices,Faces);
            const int32 Count=int32(Binding.Indices.size());
            Total+=int32(Source.vertices.size());
            Visible+=Count;
            if (!Count) continue;
            Buffer.Points.SetNumUninitialized(Count);
            Buffer.Normals.SetNumUninitialized(Count);
            Buffer.Faces.Append(Faces.data(),int32(Faces.size()));
            Buffer.UV.Reserve(Count);
            const bool Hardware=Part==4 && Body;
            if (Hardware) Buffer.SurfaceUV.Reserve(Count);
            for (int32 I:Binding.Indices)
            {
                const auto& V=Source.vertices[I];
                if (Hardware)
                {
                    // The same paint also appears on the hoop and the butt
                    // badge. Only the wrap gets a spoke and a hand shadow.
                    const auto Local=V.point-Athlete.rig.bind[16];
                    const bool Tape=V.primary==16 && Harbour::RacketCap::OnTape(Local);
                    const auto Site=Tape ? Harbour::RacketCap::Wrap(Local) : Vec{};
                    if (Tape) Binding.Tape.Emplace(Buffer.UV.Num(),Local);
                    Buffer.UV.Emplace(Tape ? 1.f : 0.f,Site.z);
                    Buffer.SurfaceUV.Emplace(Site.x,Site.y);
                }
                else if (Harbour::IsFabric(Part))
                    Buffer.UV.Emplace((V.point.x+V.point.z*.34f)*3.f,V.point.y*3.f);
                else Buffer.UV.Emplace(V.u,1.f-V.v);
            }
            if (!Binding.Tape.IsEmpty()) Buffer.Colors.Init(FColor::White,Count);
        }
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_RIG player=%d visible=%d source=%d kit=%d"),int32(Away),Visible,Total,int32(Tailored));
    }
    for (int32 Part=0;Part<Parts.Num();++Part)
    {
        auto& Binding=Parts[Part];
        FClubGeometry& Buffer=Binding.Buffer;
        if (Binding.Indices.empty()) continue;
        const auto& Source=Athlete.parts[Part];
        if (!Binding.Tape.IsEmpty() && (Rebuild || !BindingForView.Pads.IsEmpty()))
            Binding.ShadeTape(Body && !BindingForView.Pads.IsEmpty() ? &BindingForView.Grip : nullptr);
        const bool Bending=Flex.Active() && (Part==4 || Part==7 || Part==8 || Part==Harbour::StringBed::Part);
        const bool CoverCords=Part==Harbour::StringBed::Part && !InspectingStrings;
        for (int32 I=0;I<Buffer.Points.Num();++I)
        {
            Vec Pos,N;
            const auto& V=Source.vertices[Binding.Indices[I]];
            V.Transform(Athlete.rig,Pose,Pos,N);
            // Just over one pixel of coverage on the courtside camera.
            // Keep the true 1.31 mm gauge under the inspection lens.
            if (CoverCords && V.primary==16 && V.point.y-Athlete.rig.bind[16].y>.245f)
                Pos=Pos+N*.00057f;
            if (Bending && V.primary==16)
                Flex.Deform(V.point-Athlete.rig.bind[16],Pose.bone[16],Part==Harbour::StringBed::Part,Pos,N);
            Buffer.Points[I]=Court(Pos)*100;
            Buffer.Normals[I]=Court(N).GetSafeNormal();
        }
        if (Initial)
        {
            FLinearColor Tint=Colour(Source.tint);
            if (Part==6) Tint=Away ? FLinearColor(.61f,.045f,.021f) : FLinearColor(.013f,.048f,.121f);
            if (Part==11) Tint=Away ? FLinearColor(1.f,.24f,.036f) : FLinearColor(.008f,.23f,.29f);
            if (Part==12) Tint=Away ? FLinearColor(.94f,.71f,.32f) : FLinearColor(.29f,.94f,.66f);
            if (Head && Part==13) Tint=Away ? FLinearColor(.34f,.16f,.095f) : FLinearColor(.34f,.144f,.079f);
            if (Part==0 && Skin)
            {
                Tint=Head ? (Away ? FLinearColor(.60f,.52f,.48f) : FLinearColor(.54f,.43f,.38f)) : FLinearColor::White;
                Buffer.Build(Model,Part,Skin,Tint);
            }
            else
            {
                const bool Hardware=Part==4 && Body;
                const bool Cloth=Fabric && Harbour::IsFabric(Part) && !Hardware;
                auto* Finish=Hardware ? LoadObject<UMaterialInterface>(nullptr,
                    TEXT("/Game/Harbour/M_CourtGrip.M_CourtGrip"),nullptr,LOAD_NoWarn) : nullptr;
                if (Hardware && !Finish) Buffer.SurfaceUV.Reset();
                Buffer.Build(Model,Part,Finish ? Finish : (Cloth ? Fabric : Paint),Tint);
            }
        }
        else Buffer.UpdatePlayer(Model,Part,WriteVelocity);
        if (Part==4 && !Buffer.SurfaceUV.IsEmpty())
        {
            if (auto* MID=Cast<UMaterialInstanceDynamic>(Model->GetMaterial(Part)))
                MID->SetScalarParameterValue(TEXT("Moisture"),BindingForView.Tension.Heat);
        }
    }
}

void FHarbourView::SetSurface(UProceduralMeshComponent* Club,int32 Index)
{
    if (Surface==Index) return;
    Surface=Index;
    Venue.Select(Club,Index);
    for (auto& Group:Stands)
        if (auto* Mat=Group.Get()) Mat->SetScalarParameterValue(TEXT("Summer"),Index==1 ? 1.f : 0.f);
    if (CustomFloor && NetLayers[0].Part!=INDEX_NONE)
        if (auto* Net=Cast<UMaterialInstanceDynamic>(Club->GetMaterial(NetLayers[0].Part)))
            Net->SetScalarParameterValue(TEXT("ThreadCoverage"),Index==1 ? .356f : 1.f);
    if (CustomFloor)
    {
        // Swap maps on the same shader. No scene-proxy rebuild for the stands.
        struct FCourtPaint
        {
            const TCHAR* Field;
            const TCHAR* Grain;
            float Roughness,Specular,Repeat;
        };
        static const FCourtPaint Layers[]={
            {TEXT("CentreCourt"),TEXT("CourtPebble"),.68f,.24f,1.f},
            {TEXT("Terre"),TEXT("ClayGrain"),.94f,.15f,1.33f/.96f},
            {TEXT("Garden"),TEXT("GrassBlade"),.77f,.32f,1.33f/.82f}
        };
        auto Texture=[](const TCHAR* Id)
        {
            FString Path=FString::Printf(TEXT("/Game/Harbour/%s.%s"),Id,Id);
            return LoadObject<UTexture2D>(nullptr,*Path);
        };
        const auto& Layer=Layers[FMath::Clamp(Index,0,2)];
        auto* Field=Texture(Layer.Field);
        auto* Grain=Texture(Layer.Grain);
        auto* Paint=Cast<UMaterialInstanceDynamic>(Club->GetMaterial(0));
        if (Field && Grain && Paint)
        {
            Paint->SetTextureParameterValue(TEXT("PlayingField"),Field);
            Paint->SetTextureParameterValue(TEXT("Grain"),Grain);
            Paint->SetScalarParameterValue(TEXT("Roughness"),Layer.Roughness);
            Paint->SetScalarParameterValue(TEXT("Reflection"),Layer.Specular);
            Paint->SetScalarParameterValue(TEXT("Scale"),Layer.Repeat);
            Paint->SetScalarParameterValue(TEXT("LineClarity"),Index==1 ? .641f : 1.f);
            UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_COURT %s"),Layer.Field);
        }
        else UE_LOG(LogTemp,Warning,TEXT("BREAKPOINT_COURT missing layer %s"),Layer.Field);
        return;
    }
    static const FLinearColor Tints[3][2]={
        {{.018f,.075f,.122f},{.027f,.17f,.39f}},
        {{.46f,.105f,.042f},{.88f,.24f,.086f}},
        {{.067f,.23f,.078f},{.14f,.43f,.123f}}
    };
    for (int32 Part=0;Part<2;++Part)
        if (auto* M=Cast<UMaterialInstanceDynamic>(Club->GetMaterial(Part)))
            M->SetVectorParameterValue(TEXT("Color"),Tints[Index][Part]);
}
