#include "CourtLids.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

FVector FCourtLids::Edge::Sample(double Y,TConstArrayView<FVector> Positions) const
{
    int32 At=0;
    while (At+1<Indices.Num() && FMath::Abs(Positions[Indices[At+1]].Y)<Y) ++At;
    const FVector A=Positions[Indices[At]];
    if (At+1>=Indices.Num()) return A;
    const FVector B=Positions[Indices[At+1]];
    const double T=FMath::Clamp((Y-FMath::Abs(A.Y))/FMath::Max(.0001,FMath::Abs(B.Y)-FMath::Abs(A.Y)),0.,1.);
    return FMath::Lerp(A,B,T);
}

void FCourtLids::Bind(UProceduralMeshComponent* Head,int32 Face)
{
    auto* Surface=Head->GetProcMeshSection(Face);
    if (!Surface) return;
    const auto& Mesh=Surface->ProcVertexBuffer;
    TArray<FVector> Rest;
    Rest.Reserve(Mesh.Num());
    // Follow the upper and lower lid margins on the fitted face UV atlas.
    // Keep a little distance from the medial corner and the tear duct.
    for (const auto& V:Mesh)
    {
        const int32 I=Rest.Add(V.Position);
        const double S=FMath::Abs(.5-V.UV0.X),Y=V.UV0.Y;
        if (S<.091 || S>.1547 || V.Position.X<8.24 ||
            FMath::Abs(FMath::Abs(V.Position.Y)-3.14)>1.57) continue;
        auto& Eye=Eyes[int32(V.Position.Y>0)];
        const double Curve=FMath::Square(S-.121);
        if (FMath::Abs(Y-(.37231+1.94*Curve))<.00076)
            Eye.Upper.Indices.Add(I);
        if (FMath::Abs(Y-(.38816-.86*Curve))<.00066)
            Eye.Lower.Indices.Add(I);
    }
    FRandomStream Variety(450033);
    for (auto& Eye:Eyes)
    {
        for (auto* EdgePtr:{&Eye.Upper,&Eye.Lower})
        {
            auto& Rim=EdgePtr->Indices;
            Rim.Sort([&Rest](int32 I,int32 J){return FMath::Abs(Rest[I].Y)<FMath::Abs(Rest[J].Y);});
            if (Rim.Num()<8) continue;
            const bool Top=EdgePtr==&Eye.Upper;
            // Each little tapered lock has a permanent pair of roots on
            // the edge. It follows the lid, independent of iris rotation.
            for (int32 K=1;K<Rim.Num();++K)
            {
                const int32 A=Rim[K-1],B=Rim[K];
                const double Gap=FMath::Abs(Rest[B].Y-Rest[A].Y);
                if (Gap>.354) continue;
                const int32 Count=FMath::Clamp(FMath::RoundToInt(Gap*(Top?31.:15.)),0,8);
                for (int32 J=0;J<Count;++J)
                {
                    const double T=(J+Variety.FRandRange(.07f,.94f))/Count;
                    const FVector P=FMath::Lerp(Rest[A],Rest[B],T);
                    const double Extent=FMath::Clamp((FMath::Abs(P.Y)-1.98)/2.46,0.,1.);
                    const double Size=(Top?.487:.203)*Variety.FRandRange(.68f,1.16f)*
                        (.44+.56*FMath::Sin(Extent*2.75));
                    Roots.Add({A,B,T,FMath::Sign(P.Y),Size,
                        .46*Extent+Variety.FRandRange(-.12f,.12f),Variety.FRandRange(.71f,1.14f),
                        (Top?.011:.007)*Variety.FRandRange(.73f,1.23f),Top});
                }
            }
        }
    }
    if (Roots.IsEmpty()) return;
    auto* Brush=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HarbourPlayers/M_Hair.M_Hair"),nullptr,LOAD_NoWarn);
    if (!Brush) return;
    TArray<int32> Tris;
    TArray<FColor> Pigment;
    for (int32 Index=0;Index<Roots.Num();++Index)
    {
        const int32 Base=Pigment.Num();
        const uint8 Brown=uint8(Variety.RandRange(4,12));
        for (int I=0;I<8;++I) Pigment.Add(FColor(Brown,uint8(Brown*.69f),uint8(Brown*.47f),255));
        for (int J=Base;J<Base+6;J+=2)
        {
            Tris.Add(J);Tris.Add(J+1);Tris.Add(J+2);
            Tris.Add(J+2);Tris.Add(J+1);Tris.Add(J+3);
        }
    }
    Points.SetNumUninitialized(Pigment.Num());
    Normals.SetNumUninitialized(Pigment.Num());
    Pose(Rest,0.);
    Section=Head->GetNumSections();
    Head->CreateMeshSection(Section,Points,Tris,Normals,TArray<FVector2D>(),Pigment,TArray<FProcMeshTangent>(),false);
    Head->SetMaterial(Section,Brush);
}

FVector FCourtLids::CloseAt(const FVector& Rest,TConstArrayView<FVector> Skin) const
{
    const double Y=FMath::Abs(Rest.Y);
    const double D=FMath::Abs(Y-3.14);
    if (Rest.X<8.11 || D>1.68 || Rest.Z< -1.25 || Rest.Z>1.97) return FVector::ZeroVector;
    const auto& Eye=Eyes[int32(Rest.Y>0)];
    const bool Bound=Eye.Upper.Indices.Num()>=8 && Eye.Lower.Indices.Num()>=8;
    const double Top=Bound ? Eye.Upper.Sample(Y,Skin).Z : .745;
    const double Bottom=Bound ? Eye.Lower.Sample(Y,Skin).Z : -.223;
    const double Opening=FMath::Clamp(Top-Bottom,.09,1.29);
    const double Rim=FMath::Clamp(Rest.Z,Bottom,Bottom+Opening);
    const double Contact=Bottom+.263*Opening;
    // The upper lid travels farther. A small overlap at the lash line
    // closes the slit, including for deep-set and asymmetric eyes.
    const double Travel=(Contact-Rim)*1.085;
    const double Upper=FMath::SmoothStep(.1,.78,(Rim-Bottom)/Opening);
    const double Mask=FMath::SmoothStep(8.11,8.695,Rest.X)*(1.-FMath::SmoothStep(1.13,1.61,D))*
        (1.-FMath::SmoothStep(.02,1.02,FMath::Abs(Rest.Z-Rim)));
    return FVector(.165-.112*Upper,0.,Travel)*Mask;
}

void FCourtLids::Pose(TConstArrayView<FVector> Skin,double Closure)
{
    int32 V=0;
    for (const auto& Hair:Roots)
    {
        const FVector Base=FMath::Lerp(Skin[Hair.A],Skin[Hair.B],Hair.Fraction);
        const double Pitch=Hair.Top ? -.235-.96*Closure : -.70;
        const double Curl=(Hair.Top?.50:-.216)*Hair.Curl;
        for (int32 I=0;I<=3;++I)
        {
            const double T=I/3.;
            const FVector Tangent(1.,Hair.Side*Hair.Slant,Pitch+Curl*T);
            const FVector P=Base+Tangent*(Hair.Size*T)+FVector(-.017,0.,Hair.Top?.006:-.005);
            const FVector Width=FVector(-Hair.Side*Hair.Slant,1.,.13)*Hair.Width*(1.-.94*T);
            const FVector N=FVector::CrossProduct(Tangent,Width).GetSafeNormal();
            Normals[V]=Normals[V+1]=N;
            Points[V++]=P-Width;
            Points[V++]=P+Width;
        }
    }
}

void FCourtLids::Update(UProceduralMeshComponent* Head,TConstArrayView<FVector> Skin,double Closure)
{
    if (Section==INDEX_NONE) return;
    Pose(Skin,Closure);
    Head->UpdateMeshSection(Section,Points,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
}
