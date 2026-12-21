#include "HarbourGameMode.h"
#include "BallCover.h"
#include "HarbourCourt.h"
#include "RacketFlex.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Only allocate the close-up mesh on the first inspection. The gameplay
// ball and every contact query continue to use the simulation radius.
void AHarbourGameMode::UpdateBallCover(double Distance,float Compress,bool Visible,bool Secondary,
                                        const Harbour::BallPocket* Pocket,float HorizontalFov)
{
    auto& Detail=Secondary ? PartnerCover : FineBall;
    auto& Model=Secondary ? PartnerBall : Ball;
    const bool Macro=Visible && Harbour::BallCover::Resolved(Distance,HorizontalFov,Detail && Detail->IsVisible());
    auto Original=[]()->const Harbour::BallCover&
    {
        static const Harbour::BallCover Mesh;
        return Mesh;
    };
    auto Convert=[](const Harbour::Vec& A){return FVector(A.z,A.x,A.y);};
    if (Macro && !Detail && NearFelt)
    {
        Detail=NewObject<UProceduralMeshComponent>(this);
        AddInstanceComponent(Detail);
        Detail->SetMobility(EComponentMobility::Movable);
        Detail->SetupAttachment(GetRootComponent());
        Detail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Detail->SetCanEverAffectNavigation(false);
        Detail->RegisterComponent();

        const auto& Mesh=Original();
        TArray<FVector> P,N;
        TArray<int32> Faces;
        TArray<FVector2D> Tex;
        TArray<FColor> Paints;
        const int32 Num=int32(Mesh.Points.size());
        P.Reserve(Num);
        N.Reserve(Num);
        Tex.Reserve(Num);
        Paints.Reserve(Num);
        for (const auto& V:Mesh.Points)
        {
            P.Add(Convert(V.Position)*100.);
            N.Add(Convert(V.Normal));
            Tex.Emplace(V.U,V.V);
            Paints.Emplace(uint8(V.Seam*255),uint8(V.Shade*255),uint8(V.Strand*255),255);
        }
        Faces.Append(Mesh.Indices.data(),int32(Mesh.Indices.size()));
        Detail->CreateMeshSection(0,P,Faces,N,Tex,Paints,{},false);
        Detail->CreateDynamicMaterialInstance(0,NearFelt);
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_FELT %d vertices %d triangles"),Num,Faces.Num()/3);
    }
    const bool Show=Macro && Detail;
    Model->SetVisibility(Visible && !Show);
    if (!Detail) return;
    Detail->SetVisibility(Show);
    if (Show)
    {
        Detail->SetWorldLocationAndRotation(Model->GetComponentLocation(),Model->GetComponentQuat());
        const bool Deform=Pocket && Pocket->Compression>0;
        bool& Restore=Squeezed[Secondary?1:0];
        if (Deform || Restore)
        {
            // Use the inverse ball rotation so the seam can keep turning
            // independently of the direction of pressure. Restore from
            // the immutable mesh on release, even after a replay seek.
            const auto& Points=Original().Points;
            const FVector Local=Deform ? Model->GetComponentQuat().UnrotateVector(Convert(Pocket->Axis))
                                       : FVector::ZeroVector;
            const Harbour::Vec Axis{float(Local.Y),float(Local.Z),float(Local.X)};
            TArray<FVector> Positions,Normals;
            TArray<FColor> Pile;
            Positions.Reserve(int32(Points.size()));
            Normals.Reserve(int32(Points.size()));
            Pile.Reserve(int32(Points.size()));
            for (const auto& V:Points)
            {
                auto P=V.Position,N=V.Normal;
                float Shade=V.Shade;
                if (Deform)
                {
                    // The pocket cuts off light reaching the trapped nap.
                    const float D=-P.Dot(Axis)/Harbour::BallMotion::Radius;
                    Shade*=1.f-1.97f*Pocket->Compression*Harbour::Ease(.31f,.989f,D);
                }
                if (Deform) Pocket->Shape(Axis,P,N);
                Positions.Add(Convert(P)*100.);
                Normals.Add(Convert(N));
                Pile.Emplace(uint8(V.Seam*255),uint8(Shade*255),uint8(V.Strand*255),255);
            }
            Detail->UpdateMeshSection(0,Positions,Normals,{},Pile,{});
            Restore=Deform;
        }
        if (auto* Felt=Cast<UMaterialInstanceDynamic>(Detail->GetMaterial(0)))
        {
            Felt->SetScalarParameterValue(TEXT("Compression"),Compress);
            const bool WasHeld=HandTint[int(Secondary)];
            bool Held=false;
            for (int32 I=0;I<2;++I)
            {
                // In the comparison studio each player owns a separate
                // ball. In a match both players share the main ball.
                if ((View->Paired && I==1)!=Secondary) continue;
                const auto& Palm=View->Bodies[I].Palm;
                if (!Palm.Active || !Bodies[I]) continue;
                const auto& Frame=Bodies[I]->GetComponentTransform();
                static const FName PadNames[]={TEXT("Pad0"),TEXT("Pad1"),TEXT("Pad2"),TEXT("Pad3"),
                    TEXT("Pad4"),TEXT("Pad5"),TEXT("Pad6"),TEXT("Pad7"),
                    TEXT("Pad8"),TEXT("Pad9"),TEXT("Pad10"),TEXT("Pad11")};
                static_assert(UE_ARRAY_COUNT(PadNames)==Harbour::PalmLight::Count);
                for (int32 J=0;J<Harbour::PalmLight::Count;++J)
                {
                    const auto Off=Frame.TransformVector(Convert(Palm.Pads[J])*100.);
                    Felt->SetVectorParameterValue(PadNames[J],FLinearColor(float(Off.X),float(Off.Y),float(Off.Z)));
                }
                Held=true;
                break;
            }
            if (Held!=WasHeld) Felt->SetScalarParameterValue(TEXT("InHand"),Held ? 1.f : 0.f);
            HandTint[int(Secondary)]=Held;
        }
    }
}
