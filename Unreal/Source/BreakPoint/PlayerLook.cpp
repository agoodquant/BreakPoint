#include "PlayerLook.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
using EStyle=Harbour::Haircut;
struct FTufts
{
    TArray<FVector> Points,Normals;
    TArray<int32> Triangles;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    int32 Add(FVector P,FVector N,FLinearColor Color)
    {
        int32 Index=Points.Add(P);
        Normals.Add(N.GetSafeNormal());
        UV.Add({(P.X+P.Y)*.072,P.Z*.085});
        Colors.Add(Color.ToFColor(false));
        return Index;
    }
    void Triangle(int32 A,int32 B,int32 C)
    {
        if (FVector::DotProduct(FVector::CrossProduct(Points[B]-Points[A],Points[C]-Points[A]),Normals[A])>0)
            Swap(B,C);
        Triangles.Append({A,B,C});
    }
    void Finish(UProceduralMeshComponent* Head,UMaterialInterface* Parent)
    {
        if (Triangles.IsEmpty()) return;
        const auto Section=Head->GetNumSections();
        Head->CreateMeshSection(Section,Points,Triangles,Normals,UV,Colors,{},false);
        auto* Material=UMaterialInstanceDynamic::Create(Parent,Head);
        Material->SetVectorParameterValue(TEXT("Color"),FLinearColor::White);
        Head->SetMaterial(Section,Material);
    }
};

double Hairline(FVector P)
{
    const double S=FMath::Abs(P.Y);
    double Cut=-4.74+6.61*FMath::SmoothStep(-8.3,-1.9,P.X)+
         4.71*FMath::SmoothStep(2.47,8.31,P.X);
    Cut-=3.12*FMath::Exp(-FMath::Square((P.X-2.18)*.95))*FMath::SmoothStep(6.5,7.8,S);
    Cut-=.69*FMath::Exp(-FMath::Square(.36*S))*FMath::SmoothStep(6.5,8.5,P.X);
    return Cut+.18*FMath::Sin(.57*P.Y+1.2*P.X);
}

void Scalp(const FProcMeshSection& Skin,FTufts& Out,const Harbour::PlayerProfile& Info)
{
    const bool Long=Info.Hair==EStyle::Sweep;
    const bool Curls=Info.Hair==EStyle::Curl;
    const bool Cap=Info.Hair==EStyle::Cap;
    const bool Band=Info.Hair==EStyle::Band;
    FRandomStream Rand(542+24*Info.Serve+Info.Speed);
    const auto Shade=PlayerLook::Color(Info.HairColor);
    TArray<int32> Remap;
    Remap.Init(INDEX_NONE,Skin.ProcVertexBuffer.Num());
    for (int32 I=0;I<Remap.Num();++I)
    {
        const auto& V=Skin.ProcVertexBuffer[I];
        const FVector P=V.Position;
        const double Edge=P.Z-Hairline(P)+(Band?1.35:0.);
        if (Edge<-.72 || (Cap && P.Z>6.) ||
            (P.X<1.55 && P.X>-4.4 && P.Z<1.84 && FMath::Abs(P.Y)>7.5)) continue;
        FVector N=V.Normal;
        const double Blend=FMath::SmoothStep(-.29,1.47,Edge);
        const double Volume=FMath::SmoothStep(1.,10.,P.Z);
        const double Ridge=FMath::Sin(P.Y*3.12+P.X*1.86+FMath::Cos(P.Z*2.1));
        const double Top=Cap?.08:Long?2.14:Curls?1.71:Band?.41:.26;
        const double Length=(Cap ? .086 : .211+Volume*Top)*(1+.141*Ridge);
        const FVector Flow=Long ? FVector(-.76,-.93,.31)*Volume : FVector::ZeroVector;
        const FVector Q=P+N*(-.12+Blend*(Length+.12))+Flow*Blend;
        const float Detail=Rand.FRandRange(.58f,1.28f);
        Remap[I]=Out.Add(Q,N,Shade*Detail);
    }
    const auto& Index=Skin.ProcIndexBuffer;
    for (int32 I=0;I<Index.Num();I+=3)
    {
        int32 A=Remap[Index[I]],B=Remap[Index[I+1]],C=Remap[Index[I+2]];
        if (A<0 || B<0 || C<0) continue;
        Out.Triangle(A,B,C);
        if (Cap) continue;
        const FVector P=Out.Points[A],U=Out.Points[B]-P,V=Out.Points[C]-P;
        const double Area=.5*FVector::CrossProduct(U,V).Size();
        const int32 Count=FMath::Min(22,int32(Area*(Long ? 5.9 : Curls ? 8.3 : 4.2)+Rand.FRand()));
        const FVector N=Out.Normals[A];
        const FLinearColor Base=Out.Colors[A].ReinterpretAsLinear();
        for (int32 K=0;K<Count;++K)
        {
            double X=Rand.FRand(),Y=Rand.FRand();
            if (X+Y>1.) { X=1.-X; Y=1.-Y; }
            FVector Root=P+U*X+V*Y;
            const double Lift=FMath::SmoothStep(1.,9.,Root.Z);
            const double Strength=FMath::SmoothStep(0.,1.4,Root.Z-Hairline(Root));
            if (Strength<=.025) continue;
            const double Length=Rand.FRandRange(.59f,1.07f)*Strength*(.73+Lift*(Long?1.84:Curls?1.1:.54));
            const FVector D=FVector(-.55-.79*Lift,Long ? -.83*Lift : .34*FMath::Sin(.62*Root.X),-1.+Lift)+
                            Rand.VRand()*(Curls?.82:.20);
            const FVector Across=FVector::CrossProduct(D,N).GetSafeNormal();
            const FVector Direction=FVector::CrossProduct(N,Across)*Length;
            const FVector Curl=Across*(Curls?.33*Length:.06);
            const FVector Mid=Root+Direction*.53+N*Length*(Curls?.388:.19)+Curl;
            const FVector Tip=Root+Direction+N*Length*.12;
            const FVector Width=Across*Rand.FRandRange(.067f,.194f);
            FVector SweepNormal=N+Across*.27;
            const FLinearColor Highlight=Base*Rand.FRandRange(.88f,1.84f);
            int32 First=Out.Add(Root-Width-N*.05,N,Base*.55f);
            Out.Add(Root+Width-N*.05,SweepNormal,Base*.73f);
            Out.Add(Mid-Width*.72,N-Across*.23,Highlight*.81f);
            Out.Add(Mid+Width*.65,SweepNormal,Highlight);
            Out.Add(Tip,N+Direction*.29,Base*1.1f);
            Out.Triangle(First,First+1,First+2);
            Out.Triangle(First+1,First+3,First+2);
            Out.Triangle(First+2,First+3,First+4);
        }
    }
}

// Project fine accessories onto each individual forehead. A small cache of
// triangles around the brows and temples keeps the fitting cost out of play.
struct FForehead
{
    struct FFacet { FVector A,U,V,Normal; double Plane; };
    TArray<FFacet> Triangles;
    explicit FForehead(const FProcMeshSection& Surface,bool Full)
    {
        const auto& Faces=Surface.ProcIndexBuffer;
        auto Vertex=[&](int32 I){return FVector(Surface.ProcVertexBuffer[Faces[I]].Position);};
        for (int32 I=0;I<Faces.Num();I+=3)
        {
            FVector A=Vertex(I),B=Vertex(I+1),C=Vertex(I+2);
            if (FMath::Max3(A.Z,B.Z,C.Z)<.95 || FMath::Min3(A.Z,B.Z,C.Z)>(Full?8.2:3.1)) continue;
            if (!Full && FMath::Max3(A.X,B.X,C.X)<4.2) continue;
            FVector U=B-A,V=C-A,N=FVector::CrossProduct(U,V);
            Triangles.Add(FFacet{A,U,V,N,FVector::DotProduct(A,N)});
        }
    }
    double Distance(FVector Origin,FVector Ray,double Min) const
    {
        double Hit=Min;
        for (const auto& Face:Triangles)
        {
            const double Divisor=FVector::DotProduct(Face.Normal,Ray);
            if (FMath::Abs(Divisor)<1.e-7) continue;
            const double T=(Face.Plane-FVector::DotProduct(Face.Normal,Origin))/Divisor;
            if (T<=Hit || T>15.) continue;
            FVector R=Origin+Ray*T-Face.A;
            const double U=FVector::DotProduct(FVector::CrossProduct(R,Face.V),Face.Normal);
            if (U<0) continue;
            const double V=FVector::DotProduct(FVector::CrossProduct(Face.U,R),Face.Normal);
            if (V>=0 && U+V<=Face.Normal.SizeSquared()) Hit=T;
        }
        return Hit;
    }
};

void Brows(const FForehead& Face,FTufts& Out,const Harbour::PlayerProfile& Info)
{
    FRandomStream Seeds(977+Info.Speed);
    const FLinearColor Tint=PlayerLook::Color(Info.HairColor);
    for (int Side : {-1,1})
    {
        constexpr int Count=52;
        FVector Shape[Count+1];
        for (int I=0;I<=Count;++I)
        {
            const double T=double(I)/Count;
            const double Y=Side*(1.27+4.36*T);
            const double Z=1.77+.49*FMath::Sin(T*2.88)-1.02*FMath::Pow(T,5.);
            Shape[I]=FVector(0.,Y,Z);
            Shape[I].X=.046+Face.Distance(Shape[I],FVector::ForwardVector,4.2);
        }
        for (int I=0;I<Count;++I)
        {
            double T=double(I)/Count;
            const double Density=.41*FMath::SmoothStep(0.,.11,T)*(1.-.83*T*T);
            const FVector N=FVector(1.,Side*T*.65,.08).GetSafeNormal();
            FVector Along=Shape[I+1]-Shape[I];
            for (int J=0;J<9;++J)
            {
                double Alt=Seeds.FRandRange(-.52f,.52f);
                FVector Start=Shape[I]+Along*Seeds.FRand()+FVector(.02,0.,Alt*Density);
                FVector End=Start+Along*Seeds.FRandRange(2.7f,4.8f)+
                            FVector(0,0,Seeds.FRandRange(.012f,.11f)+.135-.26*T);
                const auto Shade=Tint*Seeds.FRandRange(.39f,1.62f);
                int32 A=Out.Add(Start,N,Shade);
                Out.Add(Start+FVector(0,0,Seeds.FRandRange(.026f,.075f)),N,Shade);
                Out.Add(End,N,Shade*1.22f);
                Out.Triangle(A,A+1,A+2);
            }
        }
    }
}

void Sweatband(const FForehead& Face,FTufts& Out,const Harbour::PlayerProfile& Info)
{
    constexpr int Segments=84;
    const auto Shade=PlayerLook::Color(Info.Shirt);
    const auto Stripe=PlayerLook::Color(Info.Trim);
    constexpr double Height[]={0.,.025,.059,.097,.114,.25,.43,.55,.68,.84,.927,.977,1.};
    const int32 Stride=UE_ARRAY_COUNT(Height);
    for (int I=0;I<=Segments;++I)
    {
        const double A=2.*UE_DOUBLE_PI*I/Segments;
        const FVector Radial(FMath::Cos(A),FMath::Sin(A),0);
        for (int J=0;J<Stride;++J)
        {
            const double H=Height[J];
            const double Z=2.57+1.17*Radial.X+.116*FMath::Sin(4*A)+H*2.84;
            const FVector Origin(0,0,Z);
            double Fit=Face.Distance(Origin,Radial,7.06);
            const double Edge=FMath::SmoothStep(0.,.08,FMath::Min(H,1.-H));
            const double Rib=.05*FMath::Cos(23*H+1.43*FMath::Sin(6*A));
            const double Seam=FMath::SmoothStep(7.1,10.,Fit);
            // A rolled edge, narrow piping and several shallow folds.
            const FVector P=Origin+Radial*(Fit+.21+(.55+Rib-.13*Seam)*Edge+.67*H*H);
            const bool Logo=(I==0 || I==2 || I==82 || I==84) && J>=6 && J<=8;
            auto Tint=Logo ? FLinearColor::White : (J==2 || J==3) ? Stripe : Shade;
            const FVector N=Radial+FVector(0.,0.,.75*(H-.5)*(1.-Edge)-.18*FMath::Sin(23*H));
            int32 K=Out.Add(P,N,Tint*float(.78+.22*Edge));
            if (J==0 || I==0) continue;
            Out.Triangle(K-Stride-1,K-1,K);
            Out.Triangle(K-Stride-1,K,K-Stride);
        }
    }
}
}

int32 PlayerLook::Groom(UProceduralMeshComponent* Head,int32 Skin,int32 Identity,UMaterialInterface* Fabric)
{
    if (!Head || Skin==INDEX_NONE || !Fabric) return INDEX_NONE;
    const auto& Info=Harbour::Profile(Identity);
    const int32 Section=Strands(Head,Skin,Identity);
    const bool Band=Info.Hair==EStyle::Band;
    if (Section!=INDEX_NONE && !Band) return Section;
    auto* Surface=Head->GetProcMeshSection(Skin);
    if (!Surface) return INDEX_NONE;
    FTufts Mesh;
    FForehead Brow(*Surface,Band);
    if (Section==INDEX_NONE)
    {
        Scalp(*Surface,Mesh,Info);
        Brows(Brow,Mesh,Info);
    }
    if (Band) Sweatband(Brow,Mesh,Info);
    Mesh.Finish(Head,Fabric);
    return Section;
}
