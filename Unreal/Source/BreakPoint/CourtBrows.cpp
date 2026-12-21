#include "CourtBrows.h"
#include "CourtGroom.h"
#include "ProceduralMeshComponent.h"

namespace
{
// Built once per fitted head. Keep a narrow band of triangles along the
// brow ridge, with enough overlap for guides on either side of a bin.
struct FBrowSurface
{
    static constexpr double Reach=.32;
    TArray<int32> Bands[32];
    TArray<float> Patch;
    const TArray<uint32>& Slots;
    TConstArrayView<FVector> Skin;

    static int32 Band(double Y) {return FMath::Clamp(FMath::FloorToInt(Y*2.)+16,0,31);}

    FBrowSurface(const FProcMeshSection& Surface,TConstArrayView<FVector> Points)
        :Slots(Surface.ProcIndexBuffer),Skin(Points)
    {
        Patch.SetNumZeroed(Skin.Num());
        for (int32 I=0;I<Slots.Num();I+=3)
        {
            const auto& A=Skin[Slots[I]];
            const auto& B=Skin[Slots[I+1]];
            const auto& C=Skin[Slots[I+2]];
            if (FMath::Max3(A.X,B.X,C.X)<6. || FMath::Max3(A.Z,B.Z,C.Z)<.6 ||
                FMath::Min3(A.Z,B.Z,C.Z)>3.9) continue;
            const double TwiceArea=FVector::CrossProduct(B-A,C-A).Size();
            if (TwiceArea<1.e-5) continue;
            for (int32 J=0;J<3;++J) Patch[Slots[I+J]]+=float(TwiceArea/6.);
            const int32 First=Band(FMath::Min3(A.Y,B.Y,C.Y)-Reach);
            const int32 Last=Band(FMath::Max3(A.Y,B.Y,C.Y)+Reach);
            for (int32 J=First;J<=Last;++J) Bands[J].Add(I);
        }
    }

    void Shade(FProcMeshSection& Surface,TConstArrayView<FCourtBrows::FKnot> Knots) const
    {
        // Integrate the projected area of each fibre into the same skin
        // channel as the scalp. This leaves a soft shadow when a hair is
        // narrower than a pixel and moves it with the underlying skin.
        TArray<float> Cover;
        Cover.SetNumZeroed(Skin.Num());
        for (int32 I=0;I<Knots.Num();++I)
        {
            if (!(I%4)) continue;
            // Half the area of a 0.1 mm wide segment at either end.
            const double Area=.005*Knots[I].Length;
            for (int32 J:{I-1,I})
            {
                const auto& K=Knots[J];
                Cover[K.A]+=float(Area*K.Weights.X);
                Cover[K.B]+=float(Area*K.Weights.Y);
                Cover[K.C]+=float(Area*K.Weights.Z);
            }
        }
        for (int32 I=0;I<Cover.Num();++I)
        {
            if (Cover[I]<=0.f) continue;
            auto& Mask=Surface.ProcVertexBuffer[I].Color.A;
            const float Opacity=Harbour::CourtGroom::BrowShade(Cover[I],Patch[I]);
            Mask=FMath::Max(Mask,uint8(FMath::RoundToInt(255.f*Opacity)));
        }
    }

    bool Project(const FVector& P,FCourtBrows::FKnot& Knot) const
    {
        int32 Nearest=INDEX_NONE;
        double Best=Reach*Reach;
        FVector Hit=FVector::ZeroVector;
        for (int32 I:Bands[Band(P.Y)])
        {
            const auto& A=Skin[Slots[I]];
            const auto& B=Skin[Slots[I+1]];
            const auto& C=Skin[Slots[I+2]];
            if (P.Z<FMath::Min3(A.Z,B.Z,C.Z)-Reach || P.Z>FMath::Max3(A.Z,B.Z,C.Z)+Reach) continue;
            const FVector Q=FMath::ClosestPointOnTriangleToPoint(P,A,B,C);
            const double D=(P-Q).SizeSquared();
            if (D<Best) {Best=D;Nearest=I;Hit=Q;}
        }
        if (Nearest==INDEX_NONE) return false;
        Knot.A=Slots[Nearest];
        Knot.B=Slots[Nearest+1];
        Knot.C=Slots[Nearest+2];
        const auto& A=Skin[Knot.A];
        const auto& B=Skin[Knot.B];
        const auto& C=Skin[Knot.C];
        Knot.Weights=FMath::ComputeBaryCentric2D(Hit,A,B,C);
        Knot.Offset=P-Hit;
        Knot.Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal(1.e-12);
        if (Knot.Normal.X<0.) Knot.Normal*=-1.;
        return true;
    }
};
}

bool FCourtBrows::Bind(FProcMeshSection& Surface,const FProcMeshSection& Hair,TConstArrayView<FVector> Skin)
{
    Knots.Reset();
    const auto& Vertices=Hair.ProcVertexBuffer;
    if (Vertices.IsEmpty() || Vertices.Num()%8) return false;
    FBrowSurface Ridge(Surface,Skin);
    Knots.Reserve(Vertices.Num()/2);
    FVector Previous=FVector::ZeroVector;
    float Tail=0.f;
    for (int32 I=0;I<Vertices.Num();I+=2)
    {
        const int32 Step=(I/2)%4;
        const FVector Half=(Vertices[I+1].Position-Vertices[I].Position)*.5;
        const FVector P=Vertices[I].Position+Half;
        auto& Knot=Knots.AddDefaulted_GetRef();
        if (!Ridge.Project(P,Knot)) {Knots.Reset();return false;}
        if (!Step) Tail=Harbour::CourtGroom::BrowTail(float(FMath::Abs(P.Y)));
        const double Height=FVector::DotProduct(Knot.Offset,Knot.Normal);
        const double Lift=Harbour::CourtGroom::BrowClearance(Height,Step,Tail);
        Knot.Offset+=Knot.Normal*(Lift-Height);
        Knot.HalfWidth=Half;
        const FVector Rest=Knot.Target(Skin);
        Knot.Length=Step ? (Rest-Previous).Size() : 0.;
        Previous=Rest;
    }
    Ridge.Shade(Surface,Knots);
    return true;
}

void FCourtBrows::Pose(TConstArrayView<FVector> Skin,TArrayView<FVector> Points) const
{
    check(Points.Num()==Knots.Num()*2);
    FVector P=FVector::ZeroVector;
    for (int32 I=0;I<Knots.Num();++I)
    {
        const auto& K=Knots[I];
        const FVector Q=K.Target(Skin);
        if (I%4==0) P=Q;
        else
        {
            // Let the fibre slide along the skin as the brow furrows.
            // The normal component controls clearance. Use the remaining
            // length along the projected tangent, without moving the root.
            const double Rise=FVector::DotProduct(Q-P,K.Normal);
            const FVector Along=Q-P-K.Normal*Rise;
            const double Span=Along.SizeSquared();
            if (Span>1.e-14)
            {
                const double Lift=FMath::Clamp(Rise,-K.Length,K.Length);
                const double Run=FMath::Max(0.,K.Length*K.Length-Lift*Lift);
                P+=K.Normal*Lift+Along*FMath::Sqrt(Run/Span);
            }
            else P+=K.Normal*(Rise<0. ? -K.Length : K.Length);
        }
        Points[I*2]=P-K.HalfWidth;
        Points[I*2+1]=P+K.HalfWidth;
    }
}
