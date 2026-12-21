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

namespace
{
// Accumulate a face normal weighted by the sine of each corner angle.
// Weighting by area alone would favour the long triangles over the
// much smaller ones that turn in at the lashes.
void AccumulateLid(TArray<FVector>& Sums,const TArray<FVector>& Shape,int32 I,int32 J,int32 K)
{
    const FVector A=Shape[J]-Shape[I],B=Shape[K]-Shape[J],C=Shape[I]-Shape[K];
    const FVector N=FVector::CrossProduct(A,B);
    const double U=A.SizeSquared(),V=B.SizeSquared(),W=C.SizeSquared();
    if (FMath::Min3(U,V,W)<1.e-12) return;
    Sums[I]+=N/FMath::Sqrt(U*W);
    Sums[J]+=N/FMath::Sqrt(U*V);
    Sums[K]+=N/FMath::Sqrt(V*W);
}
}

void FCourtLids::FitNormals(const FProcMeshSection& Surface,const TArray<FVector>& Rest)
{
    // A blink is applied outside the expression rig. Measure the change in
    // the upper fold once on the full face, before the skin is partitioned.
    const auto& Mesh=Surface.ProcVertexBuffer;
    const auto& Tris=Surface.ProcIndexBuffer;
    TArray<FVector> Closed=Rest,OpenSlope,ClosedSlope;
    TArray<float> Amount,Curve;
    Amount.Init(0.f,Rest.Num());
    Curve.Init(0.f,Rest.Num());
    OpenSlope.Init(FVector::ZeroVector,Rest.Num());
    ClosedSlope.Init(FVector::ZeroVector,Rest.Num());
    for (int32 I=0;I<Rest.Num();++I)
    {
        const auto& P=Rest[I];
        const double D=FMath::Abs(FMath::Abs(P.Y)-3.14);
        if (P.X<8.11 || D>1.68 || P.Z< -1.25 || P.Z>1.97) continue;
        const FVector Travel=CloseAt(P,Rest);
        Closed[I]+=Travel;
        // Use the same UV rim as the lashes. Stop before the brow and
        // feather out at each canthus so the tear duct keeps its shape.
        const auto& UV=Mesh[I].UV0;
        const double S=FMath::Abs(UV.X-.5);
        const double Height=.37231+1.94*FMath::Square(S-.121)-UV.Y;
        if (S<.084 || S>.161 || Height<-.001 || Height>.054) continue;
        Amount[I]=float((1.-FMath::SmoothStep(.64,1.39,D))*FMath::SmoothStep(8.25,9.07,P.X)*
                        FMath::SmoothStep(.015,.335,-Travel.Z));
        Curve[I]=float(FMath::SmoothStep(-.0009,.002,Height)*(1.-FMath::SmoothStep(.014,.022,Height)));
    }
    for (int32 T=0;T+2<Tris.Num();T+=3)
    {
        const int32 I=Tris[T],J=Tris[T+1],K=Tris[T+2];
        if (Amount[I]+Amount[J]+Amount[K]<=0) continue;
        AccumulateLid(OpenSlope,Rest,I,J,K);
        AccumulateLid(ClosedSlope,Closed,I,J,K);
    }
    Folds.Reset();
    for (int32 I=0;I<Rest.Num();++I)
    {
        if (Amount[I]<=0.f) continue;
        FVector A=OpenSlope[I],B=ClosedSlope[I];
        if (!A.Normalize() || !B.Normalize()) continue;
        const auto& N=Mesh[I].Normal;
        if (FVector::DotProduct(A,N)<0) A*=-1.;
        if (FVector::DotProduct(B,N)<0) B*=-1.;
        // At full closure the thin sheet over the cornea follows the
        // globe. Round off the facets here, retaining the scan's fold
        // nearer the brow and its sharp turn at the lash line.
        const FVector Axis(8.25,FMath::Sign(Closed[I].Y)*3.14,.48);
        const FVector Radial=(Closed[I]-Axis).GetSafeNormal();
        const FVector Shift=FMath::Lerp(B-A,Radial-N,.76*Curve[I])*Amount[I];
        if (!Shift.IsNearlyZero()) Folds.Add({I,Shift});
    }
}

void FCourtLids::Light(TArray<FVector>& SkinNormals,float Blink) const
{
    // Retain the scan's fine detail and the brow and cheek contributions
    // already accumulated by the facial rig. Only add the blink component.
    if (Blink<=.05f) return;
    const double Weight=FMath::SmoothStep(.05f,.95f,Blink);
    for (const auto& F:Folds)
    {
        FVector& N=SkinNormals[F.Index];
        N=(N+F.Shift*Weight).GetSafeNormal(UE_SMALL_NUMBER,N);
    }
}

void FCourtLids::Root::Shape()
{
    const double RootPitch=Top ? -.109+.077*Slant : -.597;
    const double Turn=(Top?.906:-.373)*Curl;
    FVector Centre=FVector::ZeroVector;
    const auto Direction=[&](double T)
    {
        const double Angle=RootPitch+Turn*T;
        return FVector(FMath::Cos(Angle),Side*Slant,FMath::Sin(Angle)).GetSafeNormal();
    };
    for (int32 I=0;I<=3;++I)
    {
        const double T=I/3.;
        if (I) Centre+=Direction((I-.5)/3.)*(Size/3.);
        const FVector Axis=Direction(T);
        const FVector Across=(FVector::RightVector-Axis*Axis.Y).GetSafeNormal();
        Knots[I]={Centre,Across*(Width*(1.-.921*T)),FVector::CrossProduct(Axis,Across)};
    }
}

void FCourtLids::Bind(UProceduralMeshComponent* Head,int32 Face,bool Fitted)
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
                    const double Size=(Top?.582:.237)*Variety.FRandRange(.674f,1.16f)*
                        (.44+.56*FMath::Sin(Extent*2.75));
                    Roots.Add({A,B,T,FMath::Sign(P.Y),Size,
                        .58*Extent+Variety.FRandRange(-.16f,.16f),Variety.FRandRange(.68f,1.22f),
                        (Top?.0144:.0084)*Variety.FRandRange(.746f,1.218f),Top});
                    Roots.Last().Shape();
                }
            }
        }
    }
    if (Fitted) FitNormals(*Surface,Rest);
    if (Roots.IsEmpty()) return;
    auto* Brush=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HarbourPlayers/M_Hair.M_Hair"),nullptr,LOAD_NoWarn);
    if (!Brush) return;
    TArray<int32> Tris;
    TArray<FColor> Pigment;
    for (int32 Index=0;Index<Roots.Num();++Index)
    {
        const int32 Base=Pigment.Num();
        const uint8 Brown=uint8(Variety.RandRange(2,8));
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
    double S[2],C[2];
    FMath::SinCos(&S[0],&C[0],.172*Closure);
    FMath::SinCos(&S[1],&C[1],-1.084*Closure);
    // Each curved shaft was integrated in lid coordinates. Changing the
    // blink rotates that curve about its root without stretching the tip.
    int32 First=0;
    for (const auto& Hair:Roots)
    {
        const FVector Join=FMath::Lerp(Skin[Hair.A],Skin[Hair.B],Hair.Fraction);
        const FVector EdgeDir=(Skin[Hair.B]-Skin[Hair.A]).GetSafeNormal()*Hair.Side;
        // Follow the arch on the outer corner. A little of the nominal
        // eye axis remains where adjacent rim vertices nearly coincide.
        const FVector Across=(FVector::RightVector+EdgeDir*.527).GetSafeNormal();
        const FVector Forward=FVector::CrossProduct(Across,FVector::UpVector).GetSafeNormal();
        const FVector Rise=FVector::CrossProduct(Forward,Across).GetSafeNormal();
        const int32 Blink=int32(Hair.Top);
        const FVector X=Forward*C[Blink]+Rise*S[Blink];
        const FVector Z=Rise*C[Blink]-Forward*S[Blink];
        const auto World=[&](const FVector& V) {return X*V.X+Across*V.Y+Z*V.Z;};
        const FVector Anchor=Join-Forward*.012+Rise*(Hair.Top?.011:-.007);
        for (int32 J=0;J<=3;++J)
        {
            const auto& Bend=Hair.Knots[J];
            const FVector Centre=Anchor+World(Bend.Point);
            const FVector Width=World(Bend.Width);
            Normals[First]=Normals[First+1]=World(Bend.Normal);
            Points[First++]=Centre-Width;
            Points[First++]=Centre+Width;
        }
    }
}

void FCourtLids::Update(UProceduralMeshComponent* Head,TConstArrayView<FVector> Skin,double Closure)
{
    if (Section==INDEX_NONE) return;
    Pose(Skin,Closure);
    Head->UpdateMeshSection(Section,Points,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
}
