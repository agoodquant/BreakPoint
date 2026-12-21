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

// The closed and half-closed surfaces already include the moving fold
// and its normals. The remaining error comes from fitting a different
// eye opening and from adding a lifted cheek to a closing upper lid.
void FCourtLids::FitContact(const FProcMeshSection& Surface)
{
    Contact.Reset();
    const auto& Mesh=Surface.ProcVertexBuffer;
    for (int32 I=0;I<Mesh.Num();++I)
    {
        const auto& P=Mesh[I].Position;
        const auto& UV=Mesh[I].UV0;
        const double S=FMath::Abs(UV.X-.5);
        if (P.X<7.9 || S<.083 || S>.164 || UV.Y<.335 || UV.Y>.428) continue;
        const double D=FMath::Square(S-.121);
        const bool Upper=UV.Y<.38;
        const double Margin=Upper ? .37231+1.94*D : .38816-.86*D;
        const double Weight=FMath::SmoothStep(.083,.097,S)*(1.-FMath::SmoothStep(.15,.164,S))*
            (1.-FMath::SmoothStep(.0035,.029,FMath::Abs(UV.Y-Margin)));
        if (Weight>0.) Contact.Add({I,Weight*(Upper ? .79 : -.21)});
    }
}

void FCourtLids::Seal(TArray<FVector>& Skin,double Shut) const
{
    if (Shut<.48 || Contact.IsEmpty()) return;
    const double Amount=FMath::SmoothStep(.48,.89,Shut);
    // Interpolate one measured correction per column. Read the entire
    // unmodified aperture before displacing either of its two margins.
    constexpr int32 Count=25;
    constexpr double Begin=1.91,Step=.1025;
    FVector Delta[2][Count]{};
    for (int32 Side=0;Side<2;++Side)
    {
        const auto& Lid=Eyes[Side];
        if (Lid.Upper.Indices.Num()<8 || Lid.Lower.Indices.Num()<8) continue;
        for (int32 I=0;I<Count;++I)
        {
            const double Y=Begin+I*Step;
            const FVector Gap=Lid.Upper.Sample(Y,Skin)-Lid.Lower.Sample(Y,Skin);
            // Keep the upper margin just in front of the lower one.
            // Leave room for the remaining aperture until full closure.
            const double Cap=1.29*(1.-Shut)-.012;
            const double Z=FMath::Clamp(Gap.Z,-.016,Cap)-Gap.Z;
            const double X=FMath::Clamp(Gap.X,.018,.062)-Gap.X;
            Delta[Side][I]=FVector(X*FMath::SmoothStep(.82,.995,Shut),0.,Z)*Amount;
        }
    }
    for (const auto& Point:Contact)
    {
        FVector& P=Skin[Point.Index];
        const double Column=FMath::Clamp((FMath::Abs(P.Y)-Begin)/Step,0.,double(Count-1));
        const int32 I=FMath::Min(Count-2,FMath::FloorToInt(Column));
        const auto& D=Delta[int32(P.Y>0.)];
        P+=FMath::Lerp(D[I],D[I+1],Column-I)*Point.Weight;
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
    if (Fitted) FitContact(*Surface);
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
    const double SeamHeight=Bottom+.263*Opening;
    // The upper lid travels farther. A small overlap at the lash line
    // closes the slit, including for deep-set and asymmetric eyes.
    const double Travel=(SeamHeight-Rim)*1.085;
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
