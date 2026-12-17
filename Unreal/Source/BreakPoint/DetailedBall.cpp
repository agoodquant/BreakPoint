#include "HarbourGameMode.h"
#include "BallCover.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Only allocate the close-up mesh on the first inspection. The gameplay
// ball and every contact query continue to use the simulation radius.
void AHarbourGameMode::UpdateBallCover(double Distance,float Compress,bool Visible,bool Secondary)
{
    auto& Detail=Secondary ? PartnerCover : FineBall;
    auto& Model=Secondary ? PartnerBall : Ball;
    const bool Macro=Visible && Distance<(Detail && Detail->IsVisible()?340.:300.);
    if (Macro && !Detail && NearFelt)
    {
        Detail=NewObject<UProceduralMeshComponent>(this);
        AddInstanceComponent(Detail);
        Detail->SetMobility(EComponentMobility::Movable);
        Detail->SetupAttachment(GetRootComponent());
        Detail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Detail->SetCanEverAffectNavigation(false);
        Detail->RegisterComponent();

        const Harbour::BallCover Mesh;
        TArray<FVector> P,N;
        TArray<int32> Faces;
        TArray<FVector2D> Tex;
        TArray<FColor> Paints;
        const int32 Num=int32(Mesh.Points.size());
        P.Reserve(Num);
        N.Reserve(Num);
        Tex.Reserve(Num);
        Paints.Reserve(Num);
        auto Convert=[](const Harbour::Vec& A){return FVector(A.z,A.x,A.y);};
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
        if (auto* Felt=Cast<UMaterialInstanceDynamic>(Detail->GetMaterial(0)))
            Felt->SetScalarParameterValue(TEXT("Compression"),Compress);
    }
}
