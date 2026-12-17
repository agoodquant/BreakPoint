#include "HarbourCourt.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// A fixed mesh handles a ball imprint and two skids. No ticking particle actors
// are needed. Position, spin, braking speed and elapsed time drive the effect.
void FHarbourView::Disturbance(UProceduralMeshComponent* Floor,const Harbour::CourtMotion& Response,
                               const FVector& Eye,bool Night,bool Second)
{
    // Section 0 is contact shading, 2 is the floodlight shadow pass.
    const int32 Layer=Second ? 3 : 1;
    bool& DustVisible=Dust[Second ? 1 : 0];
    auto& Scuffs=Marks[Second ? 1 : 0];
    if (!Paired && Dust[1])
    {
        Floor->SetMeshSectionVisible(3,false);
        Dust[1]=false;
    }
    const bool Clay=Surface==1;
    const auto& Hit=Response.Landing;
    const bool Active=Surface>0 && ((Hit.Age<3.f && Hit.Energy>.18f) ||
        Response.Shoes[0].Age<4.f || Response.Shoes[1].Age<4.f);
    if (Active!=DustVisible && Floor->GetNumSections()>Layer) Floor->SetMeshSectionVisible(Layer,Active);
    DustVisible=Active;
    if (!Active) return;
    // Section 2 may already hold shadows on a hard court.
    const bool Initial=Scuffs.Points.IsEmpty();
    const FLinearColor Particle=Clay ? FLinearColor(.753f,.229f,.074f) : FLinearColor(.241f,.35f,.076f);
    const FLinearColor Soil=Clay ? FLinearColor(.303f,.063f,.017f) : FLinearColor(.143f,.103f,.028f);
    const float Light=Night ? .64f : 1.f;
    int32 At=0;
    constexpr int32 Sides=8,Grains=28,Streaks=9,N=(1+Sides)*(Grains+Streaks)*3;
    if (Initial)
    {
        Scuffs.Points.SetNumUninitialized(N);
        Scuffs.Colors.SetNumUninitialized(N);
        Scuffs.Normals.Init(FVector::UpVector,N);
        Scuffs.UV.Init(FVector2D::ZeroVector,N);
        Scuffs.Faces.Reset();
    }
    auto Disc=[&](FVector C,FVector A,FVector B,FLinearColor Hue,float Alpha)
    {
        const int32 Origin=At;
        FColor Ink=(Hue*Light).ToFColor(false);
        Ink.A=uint8(255*FMath::Clamp(Alpha,0.f,1.f));
        Scuffs.Points[At]=C;
        Scuffs.Colors[At++]=Ink;
        Ink.A=0;
        for (int32 K=0;K<Sides;++K)
        {
            const double Angle=UE_DOUBLE_TWO_PI*K/Sides;
            Scuffs.Points[At]=C+A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
            Scuffs.Colors[At++]=Ink;
            if (Initial) Scuffs.Faces.Append({Origin,Origin+1+K,Origin+1+(K+1)%Sides});
        }
    };

    auto Scatter=[&](const auto& V,bool Shoe,int32 Seed)
    {
        FRandomStream Random(Seed);
        const FVector P=Shoe ? FVector(V.Z*100,V.X*100,.30) :
            FVector(Hit.CentreZ()*100,Hit.CentreX()*100,.30);
        const FVector Vel=FVector(V.Vz,V.Vx,0);
        const FVector Along=Vel.IsNearlyZero()?FVector(1,0,0):Vel.GetSafeNormal();
        const FVector Side(-Along.Y,Along.X,0.);
        const double T=FMath::Min(.72,double(V.Age));
        const float Weight=V.Energy;
        const auto Trace=Hit.Print.At(1.f);
        const double Radius=Shoe ? 7.83 : Hit.Print.At(.5f).Radius*100.;
        const double Length=Shoe ? 14.+25.*Weight : Radius+.5*FVector2D(Trace.X,Trace.Z).Size()*100;
        const float Life=Shoe ? 4.f : 3.f;
        const float Fade=1.f-FMath::SmoothStep(Life*.42f,Life,V.Age);
        const float Strength=Weight*Fade*(Clay ? .712f : .32f);
        // Dark trough flanked by a ridge of loose surface material.
        for (int32 K=0;K<Streaks;++K)
        {
            const double Lateral=K==0 ? 0. : K==1 ? .87 : K==2 ? -.87 : Random.FRandRange(-1.f,1.f);
            const double Forward=K==0 ? (Shoe?.34:0.) : Random.FRandRange(-.46f,.84f);
            const double H=K==0 ? Radius : Radius*Random.FRandRange(.14f,.42f);
            const double W=K==0 ? Length : Length*Random.FRandRange(.32f,.89f);
            const FVector C=P+Along*(Length*Forward)+Side*(Radius*Lateral);
            Disc(C,Along*W,Side*H,K==1 || K==2 ? Particle : Soil,Strength*(K==0?1.f:.69f));
        }
        const FVector Sight=(Eye-P).GetSafeNormal();
        const FVector Right=FVector::CrossProduct(FVector::UpVector,Sight).GetSafeNormal();
        const FVector Up=FVector::CrossProduct(Sight,Right);
        for (int32 K=0;K<Grains;++K)
        {
            const bool Powder=Clay && K<10;
            const double Drag=Powder?5.7:2.13;
            const double Spread=Random.FRandRange(-.97f,.97f);
            const double Speed=(Shoe?142.:88.)*Weight;
            const double SpeedUp=Speed*Random.FRandRange(.24f,1.25f);
            const double Drift=(1.-FMath::Exp(-Drag*T))/Drag;
            const double Forward=Speed*Random.FRandRange(.72f,2.35f);
            const double Z=Powder ? Drift*SpeedUp : T*(SpeedUp-490.5*T);
            const double X=Drift*Forward+Length*Random.FRandRange(-.4f,.9f);
            const double Y=Spread*(Radius+Drift*Speed*.77);
            const float Age=V.Age;
            const float Fog=Powder ? 1.f-FMath::SmoothStep(.017f,.58f,Age) :
                (Z>0 ? 1.f-FMath::SmoothStep(.04f,.26f,Age) : 0.f);
            const float FadeIn=FMath::SmoothStep(0.f,.019f,Age);
            const double Size=(Powder ? 5.1+44.*T : Random.FRandRange(.31f,1.30f))*(Shoe?1.:.62);
            const FVector Center=P+Along*X+Side*Y+FVector::UpVector*FMath::Max(.28,Z);
            Disc(Center,Right*Size,Up*Size*(Powder?.81:1.31),Particle*Random.FRandRange(.57f,1.41f),
                 Weight*Fog*FadeIn*(Powder?.25f:.92f));
        }
    };
    Scatter(Hit,false,913);
    Scatter(Response.Shoes[0],true,543);
    Scatter(Response.Shoes[1],true,657);
    check(At==N);
    if (Initial)
    {
        auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Topsoil.M_Topsoil"));
        if (!Mat) return;
        Floor->CreateMeshSection(Layer,Scuffs.Points,Scuffs.Faces,Scuffs.Normals,Scuffs.UV,Scuffs.Colors,{},false);
        Floor->SetMaterial(Layer,Mat);
    }
    else Floor->UpdateMeshSection(Layer,Scuffs.Points,Scuffs.Normals,Scuffs.UV,Scuffs.Colors,{});
}
