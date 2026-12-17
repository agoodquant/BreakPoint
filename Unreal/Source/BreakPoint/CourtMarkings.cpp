#include "HarbourCourt.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
using FBatch=FClubGeometry;

void Face(FBatch& Batch,FVector A,FVector B,FVector C,FVector D,FVector Normal)
{
    const int32 I=Batch.Points.Num();
    Batch.Points.Append({A,B,C,D});
    Batch.Normals.Append({Normal,Normal,Normal,Normal});
    Batch.UV.Append({{0.,0.},{1.,0.},{1.,1.},{0.,1.}});
    if (FVector::DotProduct(FVector::CrossProduct(B-A,C-A),Normal)>0.)
        Batch.Faces.Append({I,I+2,I+1,I,I+3,I+2});
    else Batch.Faces.Append({I,I+1,I+2,I,I+2,I+3});
}

double NetTop(double Y)
{
    return 91.4+15.5*Y*Y/408300.;
}
}

void FHarbourView::BuildSurface(UProceduralMeshComponent* Club,UMaterialInterface* Material)
{
    FBatch Floor;
    Face(Floor,{-1890,-1195,0},{-1890,1195,0},{1890,1195,0},{1890,-1195,0},FVector::UpVector);
    TArray<FProcMeshTangent> Tangents;
    Tangents.Init(FProcMeshTangent(FVector(0.,1.,0.),true),4);
    Club->CreateMeshSection(0,Floor.Points,Floor.Faces,Floor.Normals,Floor.UV,{},Tangents,false);
    Club->SetMaterial(0,UMaterialInstanceDynamic::Create(Material,Club));
    CustomFloor=true;
    Surface=-1;
}

void FHarbourView::MarkCourt(UProceduralMeshComponent* Club,UMaterialInterface* Material)
{
    FBatch Tape,Binding;
    // A white folded band, a top roll and a slightly darker lower stitch.
    // Follow the exact parabolic net profile used by collision detection.
    constexpr int Segments=72;
    for (int I=0;I<Segments;++I)
    {
        double A=(I*2./Segments-1.)*638.,B=((I+1)*2./Segments-1.)*638.;
        double H=NetTop(A),K=NetTop(B);
        Face(Tape,{-.92,A,H},{-.92,B,K},{.92,B,K},{.92,A,H},FVector::UpVector);
        for (double D:{-1.,1.})
        {
            double X=.92*D;
            FVector N(D,0.,0.);
            Face(Tape,{X,A,H},{X,B,K},{X,B,K-5.8},{X,A,H-5.8},N);
            Face(Binding,{X,A,H-5.8},{X,B,K-5.8},{X,B,K-6.2},{X,A,H-6.2},N);
        }
    }
    for (double D:{-1.,1.})
    {
        double X=1.28*D;
        Face(Tape,{X,-2.5,0},{X,2.5,0},{X,2.5,91.58},{X,-2.5,91.58},FVector(D,0.,0.));
    }
    NetLayers[0].Part=5;
    NetLayers[1].Part=Club->GetNumSections();
    NetLayers[2].Part=NetLayers[1].Part+1;
    Tape.Build(Club,Club->GetNumSections(),Material,FLinearColor(.854f,.868f,.842f));
    Binding.Build(Club,Club->GetNumSections(),Material,FLinearColor(.26f,.29f,.27f));
}

void FHarbourView::FlexNet(UProceduralMeshComponent* Club,const Harbour::NetStrike& Impact)
{
    if (!NetMoving && !Impact.Active()) return;
    NetMoving=Impact.Active();
    for (FNetLayer& Layer:NetLayers)
    {
        if (Layer.Part==INDEX_NONE) continue;
        if (!Layer.Rest.Num())
        {
            const auto* Section=Club->GetProcMeshSection(Layer.Part);
            if (!Section) continue;
            for (auto& V:Section->ProcVertexBuffer)
                Layer.Rest.Add(V.Position);
            Layer.Displaced=Layer.Rest;
        }
        if (NetMoving)
        {
            for (int32 I=0;I<Layer.Rest.Num();++I)
            {
                const FVector A=Layer.Rest[I];
                const float D=Impact.Movement(float(A.Y*.01),float(A.Z*.01));
                Layer.Displaced[I]=A+FVector(100.*D,0.,-8.*FMath::Abs(D));
            }
        }
        Club->UpdateMeshSection(Layer.Part,NetMoving ? Layer.Displaced : Layer.Rest,TArray<FVector>(),
            TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
    }
}
