#include "HarbourCourt.h"
#include "Flight.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Small, soft ambient contact prints under each shoe. A separate projected
// ball shadow makes the height legible even against a very bright surface.
// The sun still draws the directional shadow for each object independently.
void FHarbourView::Contact(UProceduralMeshComponent* Ground,const Harbour::BallMotion& Ball,
                           const Harbour::BallMotion* Partner)
{
    if (!Ground) return;
    constexpr int32 Count=16,Layers=4,PrintCount=4*3+2+2;
    const bool Initial=Ground->GetNumSections()==0;
    FClubGeometry& Buffer=GroundShades;
    int32 Index=0;
    if (Initial)
    {
        Buffer.Points.SetNumUninitialized(PrintCount*(Layers*Count+1));
        Buffer.Colors.SetNumUninitialized(Buffer.Points.Num());
        Buffer.Normals.Init(FVector::UpVector,Buffer.Points.Num());
        Buffer.UV.Init(FVector2D::ZeroVector,Buffer.Points.Num());
    }
    auto Soft=[&](FVector P,FVector U,FVector V,double Strength)
    {
        int32 Center=Index;
        P.Z=.35+.006*Center/65.;
        Buffer.Points[Index]=P;
        Buffer.Colors[Index++]=FColor(0,0,0,uint8(255.*Strength));
        for (int32 Layer=1;Layer<=Layers;++Layer)
        {
            const double R=double(Layer)/Layers;
            const double Shade=Strength*FMath::Square(1.-R*R);
            const int32 Row=Index;
            for (int32 I=0;I<Count;++I)
            {
                const double A=UE_DOUBLE_TWO_PI*I/Count;
                Buffer.Points[Index]=P+(U*FMath::Cos(A)+V*FMath::Sin(A))*R;
                Buffer.Colors[Index++]=FColor(0,0,0,uint8(255.*Shade));
                if (Initial)
                {
                    const int32 A1=Row+I,B1=Row+(I+1)%Count;
                    if (Layer==1) Buffer.Faces.Append({Center,B1,A1});
                    else Buffer.Faces.Append({A1-Count,B1,A1,A1-Count,B1-Count,B1});
                }
            }
        }
    };
    for (int32 I:{0,1})
    {
        double Total=0.;
        FVector Center=FVector::ZeroVector;
        for (int32 F:{0,1})
        {
            const auto& Patch=Prints[2*I+F];
            const FVector Along=Patch.Along;
            const FVector Across(-Along.Y,Along.X,0.);
            Center+=(Patch.Heel+Patch.Tip)*.25;
            Total+=FMath::Min3(Patch.Heel.Z,Patch.Pad.Z,Patch.Tip.Z);
            // Separate the three contact areas. A lifted heel loses its
            // shadow first, while the forefoot remains planted on a push.
            auto Tread=[&](FVector P,double Length,double Width,double Strength)
            {
                const double Height=FMath::Max(0.,P.Z-.1);
                const double Spread=Patch.Scale*(1.+Height*.073);
                Soft(P,Along*(Length*Spread),Across*(Width*Spread),
                     Strength*FMath::Exp(-Height*.236));
            };
            Tread(Patch.Heel,10.8,7.16,.71);
            Tread(Patch.Pad,12.9,8.89,.63);
            Tread(Patch.Tip,7.86,7.93,.48);
        }
        Soft(Center,{60.,0.,0.},{0.,53.,0.},.25*FMath::Exp(-.024*Total));
    }
    for (const auto* Feed : {&Ball,Partner})
    {
        if (!Feed)
        {
            Soft({0.,0.,0.},{1.,0.,0.},{0.,1.,0.},0.);
            continue;
        }
        const double Height=FMath::Max(0.,double(Feed->Y-Harbour::BallMotion::Radius));
        const double R=5.72+2.55*FMath::Min(Height,2.7);
        Soft({Feed->Z*100.,Feed->X*100.,0.},{R,0.,0.},{0.,R,0.},.31+.51*FMath::Exp(-Height*1.45));
    }
    check(Index==Buffer.Points.Num());
    if (Initial)
    {
        Ground->SetCastShadow(false);
        UMaterialInterface* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Contact.M_Contact"));
        if (!Base) return;
        Ground->CreateMeshSection(0,Buffer.Points,Buffer.Faces,Buffer.Normals,Buffer.UV,Buffer.Colors,{},false);
        Ground->SetMaterial(0,Base);
    }
    else Ground->UpdateMeshSection(0,Buffer.Points,Buffer.Normals,Buffer.UV,Buffer.Colors,{});
}
