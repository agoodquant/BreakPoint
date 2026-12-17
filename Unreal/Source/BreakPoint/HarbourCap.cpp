#include "HarbourFace.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
// The cap is constructed once in head-local centimetres. The textured upper
// and dark underside of the visor have their own normals and a bound edge.
struct FCapFabric
{
    TArray<FVector> P,N;
    TArray<FVector2D> UV;
    TArray<int32> Indices;

    template<class Shape>
    void Patch(int32 Across,int32 Along,Shape Sample,double RepeatU,double RepeatV,bool Reverse=false)
    {
        const int32 Base=P.Num(),Stride=Across+1;
        for (int32 J=0;J<=Along;++J)
        for (int32 I=0;I<=Across;++I)
        {
            double U=double(I)/Across,V=double(J)/Along;
            FVector DU=Sample(FMath::Min(1.,U+.001),V)-Sample(FMath::Max(0.,U-.001),V);
            FVector DV=Sample(U,FMath::Min(1.,V+.001))-Sample(U,FMath::Max(0.,V-.001));
            FVector Normal=FVector::CrossProduct(DU,DV).GetSafeNormal(1.e-16);
            P.Add(Sample(U,V));
            N.Add(Reverse ? -Normal : Normal);
            UV.Emplace(RepeatU*U,RepeatV*V);
            if (I==Across || J==Along) continue;
            int32 A=Base+I+J*Stride,B=A+1,C=A+Stride,D=C+1;
            if (Reverse) Indices.Append({A,B,C,C,B,D});
            else Indices.Append({A,C,B,C,D,B});
        }
    }
    void Finish(UProceduralMeshComponent* Mesh,int32 Index,UMaterialInterface* Fabric,FLinearColor Color)
    {
        Mesh->CreateMeshSection(Index,P,Indices,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        auto* Mat=UMaterialInstanceDynamic::Create(Fabric,Mesh);
        Mat->SetVectorParameterValue(TEXT("Color"),Color);
        Mesh->SetMaterial(Index,Mat);
    }
};
}

void HarbourFace::AddCap(UProceduralMeshComponent* Head,UMaterialInterface* Fabric)
{
    FCapFabric Shell,Trim,Lining,Thread;
    auto Crown=[](double Theta,double H)
    {
        const double C=FMath::Cos(Theta),S=FMath::Sin(Theta);
        const double Radius=FMath::Pow(FMath::Max(.00001,1.-FMath::Pow(H,2.48)),.50);
        const double Panel=.11*FMath::Cos(6.*Theta)+.03*FMath::Sin(13.*Theta+H*7.);
        const double Hem=2.48+1.52*C+.52*C*C;
        return FVector(.46-1.35*H+Radius*C*(11.35+Panel),Radius*S*(8.97+Panel),Hem+(13.70-Hem)*H);
    };
    Shell.Patch(112,32,[&](double U,double V){ return Crown(2.*UE_DOUBLE_PI*U,V); },1.72,.47);
    Trim.Patch(112,2,[&](double U,double V){
        const double A=2.*UE_DOUBLE_PI*U;
        return Crown(A,.021*V)+FVector(.03*FMath::Cos(A),.03*FMath::Sin(A),0);
    },1.6,.018);
    // Fold the lower edge inwards so the cap seats on the temples.
    Shell.Patch(112,4,[&](double U,double V)
    {
        FVector Edge=Crown(2.*UE_DOUBLE_PI*U,0.);
        Edge.X*=1.-.19*V;
        Edge.Y*=1.-.20*V;
        Edge.Z-=.56*FMath::Sin(1.6*V);
        return Edge;
    },1.6,.05,true);
    for (int32 Panel=0;Panel<6;++Panel)
    {
        Thread.Patch(6,32,[&](double U,double V)
        {
            const double A=(Panel+.5)*UE_DOUBLE_PI/3.+(U-.5)*.025;
            const double Ridge=.055*FMath::Sin(UE_DOUBLE_PI*U);
            return Crown(A,V)+FVector(FMath::Cos(A),FMath::Sin(A),V)*Ridge;
        },.018,.45);
    }
    auto Visor=[](double U,double V)
    {
        const double Q=2.*U-1.,A=1.185*Q;
        const double Width=FMath::Sin(A);
        const double Extent=FMath::Sqrt(FMath::Max(0.,1.-FMath::Pow(FMath::Abs(Q),4.)));
        return FVector(.40+11.*FMath::Cos(A)+V*(.95+7.1*Extent),
            Width*(8.94+.95*V),4.66-2.06*Width*Width-.53*V-.33*V*V);
    };
    Shell.Patch(96,12,Visor,.55,.27,true);
    Lining.Patch(96,8,[&](double U,double V){ return Visor(U,V)-FVector(0,0,.34); },.55,.27);
    Trim.Patch(96,3,[&](double U,double V){ return Visor(U,1.)-FVector(0,0,.34*V); },.55,.024,true);
    // Tonal topstitching and the embroidered club mark.
    for (double Row : {.80,.90})
        Thread.Patch(96,1,[&](double U,double V){ return Visor(U,Row+.009*V)+FVector(0,0,.035); },.70,.02,true);
    FCapFabric Crest;
    for (int32 Bar=-1;Bar<=1;++Bar)
        Crest.Patch(3,10,[&](double U,double V)
        {
            const double A=Bar*.083+(U-.5)*.036+(V-.5)*.093;
            return Crown(A,.205+.205*V)+FVector(.11,0,0);
        },.032,.07);
    const int32 Start=Head->GetNumSections();
    Shell.Finish(Head,Start,Fabric,FLinearColor(.009f,.024f,.053f));
    Lining.Finish(Head,Start+1,Fabric,FLinearColor(.006f,.018f,.022f));
    Trim.Finish(Head,Start+2,Fabric,FLinearColor(.019f,.32f,.37f));
    Thread.Finish(Head,Start+3,Fabric,FLinearColor(.030f,.055f,.082f));
    Crest.Finish(Head,Start+4,Fabric,FLinearColor(.88f,.90f,.84f));
}
