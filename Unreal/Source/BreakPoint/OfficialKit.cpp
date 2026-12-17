#include "OfficialKit.h"
#include "VenueModel.h"

namespace
{
// Construct around the full circumference before computing area normals.
// This keeps the fold crossing the side seam continuous under the key light.
template<int32 Along,int32 Around,typename F>
void Tailor(FVenueModel& Model,FLinearColor Color,F&& Sample)
{
    const auto Begin=Model.Points.Num();
    auto Index=[Begin](int32 J,int32 I)
    {
        return Begin+FMath::Clamp(J,0,Along)*Around+(I+Around)%Around;
    };
    for (int32 J=0;J<=Along;++J)
    {
        for (int32 I=0;I<Around;++I)
        {
            const double Angle=UE_DOUBLE_TWO_PI*I/Around;
            float Light=1.f;
            FVector P=Sample(double(J)/Along,Angle,Light);
            Model.Point(P,FVector::UpVector,Color*Light);
        }
        if (J) Model.Link(Index(J-1,0),Index(J,0),Around);
    }
    auto Get=[&](int32 J,int32 I){return Model.Points[Index(J,I)].Position;};
    for (int32 J=0;J<=Along;++J)
    for (int32 I=0;I<Around;++I)
    {
        const auto AlongRow=Get(J,I+1)-Get(J,I-1);
        const auto AcrossRow=Get(J+1,I)-Get(J-1,I);
        Model.Points[Index(J,I)].Normal=FVector::CrossProduct(AlongRow,AcrossRow).GetSafeNormal();
    }
}
}

void FOfficialKit::Jersey(FVenueModel& Model,FVector Hip,double Lean,double Build,FLinearColor Dye)
{
    Tailor<42,34>(Model,Dye,[&](double T,double A,float& Light)
    {
        const double C=FMath::Cos(A),S=FMath::Sin(A);
        const double Shoulder=FMath::SmoothStep(.32,.80,T);
        const double Collar=FMath::SmoothStep(.81,1.,T);
        const double Bottom=1.-FMath::SmoothStep(.02,.46,T);
        const double Slack=FMath::Sin(A*7.+T*6.)+.36*FMath::Cos(13.*A-3.*T);
        const double Wave=FMath::Sin(69.*T+5.*A+2.18*Slack);
        const double Fold=(.42*Slack+.46*Wave*Bottom+.24*FMath::Sin(37.*T-5.*A))*(1.-Collar);
        const double Seam=FMath::Pow(FMath::Abs(S),92.);
        Light=float((.61+.39*FMath::SmoothStep(.04,.39,T))*(1.-.26*Collar)
              *(1.+.055*Wave*Bottom-.17*Seam-.35*FMath::SmoothStep(.81,.98,FMath::Abs(S))*Shoulder));
        const double Waist=1.-FMath::SmoothStep(0.,.16,T);
        const double Width=FMath::Lerp((16.73+4.25*Shoulder-.92*Waist)*Build,7.87,Collar);
        const double Depth=FMath::Lerp(13.8+1.08*FMath::Sin(T*UE_DOUBLE_PI)-1.66*Shoulder-1.75*Waist,6.91,Collar);
        const double Bend=FMath::SmoothStep(-.12,.93,T);
        return Hip+FVector(C*(Depth+Fold)+Lean*Bend,S*(Width+Fold),
                           -1.28+54.85*T-.64*FMath::Abs(S)*Shoulder+Bottom*.27*Wave);
    });
}

void FOfficialKit::Waist(FVenueModel& Model,FVector Hip,FLinearColor Trouser)
{
    Model.Form(Hip,Trouser,26,{{-9.,5.8,7.2,0.,0.,.45f},{-6.8,11.83,14.89,0,0,.63f},
        {-.6,13.9,17.62},{3.64,13.76,17.53},{5.2,13.,16.1,0.,0.,.66f}});
    const FLinearColor Leather(.021f,.026f,.037f);
    Model.Form(Hip,Leather,26,{{1.68,14.11,17.62},{2.03,14.33,17.91},
        {4.36,14.22,17.77},{4.72,13.55,17.36}});
    Model.Box(Hip+FVector(14.36,0,3.2),{.85,4.56,3.06},FLinearColor(.211f,.238f,.24f));
    Model.Box(Hip+FVector(14.83,0,3.2),{.23,3.97,2.43},Leather);
    for (int Side:{-1,1})
    {
        Model.Limb(Hip+FVector(12.79,7.3*Side,1.),Hip+FVector(13.,7.1*Side,5.14),.81,.79,Trouser);
    }
}

void FOfficialKit::Leg(FVenueModel& Model,FVector Hip,FVector Knee,FVector Ankle,int32 Side,FLinearColor Trouser)
{
    // Rotate the ring normal through the knee. The inside of a bent leg
    // bunches up while the front of the knee stretches smooth.
    const FVector Lower=(Knee-Ankle).GetSafeNormal(),Upper=(Hip-Knee).GetSafeNormal();
    const double Bend=FMath::Clamp(1.-FVector::DotProduct(Lower,Upper),.15,1.);
    Tailor<50,26>(Model,Trouser,[&](double T,double A,float& Light)
    {
        const double C=FMath::Cos(A),S=FMath::Sin(A);
        const double K=FMath::SmoothStep(.357,.651,T);
        const FVector Center=T<.5?FMath::Lerp(Ankle,Knee,T*2.):FMath::Lerp(Knee,Hip,2.*T-1.);
        const FVector Axis=FMath::Lerp(Lower,Upper,K).GetSafeNormal();
        const FVector Forward=FVector::CrossProduct(FVector::RightVector,Axis).GetSafeNormal();
        const FVector Across=FVector::CrossProduct(Axis,Forward);
        const double Calf=FMath::SmoothStep(.03,.38,T);
        const double Thigh=FMath::SmoothStep(.494,.91,T);
        const double Under=FMath::Exp(-FMath::Square((T-.473)/.132));
        const double Cuff=1.-FMath::SmoothStep(.022,.227,T);
        const double Fold=FMath::Sin(98.*T+3.75*A*Side+1.91*FMath::Sin(A*4.+5.*T));
        const double Stress=(.74*Cuff+Under*(.31+.43*Bend)*(1.-.87*C));
        const double Crease=FMath::Pow(FMath::Abs(C),81.);
        const double Ripple=.33*FMath::Cos(7*A+4*T)+.27*Crease+Stress*Fold;
        const double Width=5.64+1.67*Calf+2.39*Thigh+Ripple;
        const double Depth=5.83+1.88*Calf+3.33*Thigh+.84*Under+Ripple;
        const double Shade=(1.-.25*Cuff-.27*Under*FMath::Max(0.,-C)-.26*Thigh*FMath::Max(0.,-S*Side));
        Light=float((.91+.088*Stress*Fold-.09*FMath::Pow(FMath::Abs(S),106.))*Shade);
        return Center+Across*(Width*S)+Forward*(Depth*C)+Axis*(-1.64*Cuff+2.67*Thigh);
    });
}

void FOfficialKit::Trainer(FVenueModel& Model,FVector Ankle,int32 Side,bool White)
{
    const FLinearColor Sole=White?FLinearColor(.47f,.461f,.453f):FLinearColor(.024f,.031f,.044f);
    const FLinearColor Upper=White?FLinearColor(.74f,.695f,.63f):FLinearColor(.047f,.054f,.081f);
    const FLinearColor Lace=White?FLinearColor(.52f,.493f,.455f):FLinearColor(.12f,.126f,.163f);
    const FLinearColor Lining=White?FLinearColor(.13f,.23f,.225f):FLinearColor(.013f,.018f,.025f);
    const int32 First=Model.Points.Num();
    Model.Form(Ankle,Sole,21,{{-7.98,12.3,4.55,5.86,0,.51f},{-7.83,13.11,5.13,5.85,0,.68f},
        {-6.73,13.52,5.32,5.86},{-5.54,13.68,5.32,5.83},{-5.16,13.29,5.16,5.83}});
    Model.Form(Ankle,Upper,22,{{-5.41,13.45,5.29,5.8},{-4.36,13.07,5.32,5.7},{-2.9,12.02,5.23,5.26},
        {-2.04,9.84,5.03,3.18},{-.084,7.95,4.84,1.76},{1.41,6.26,4.55,.36},{3.42,5.33,4.01,-.11}});
    for (int32 I=0;I<5;++I)
    {
        const FVector C=Ankle+FVector(5.+I*1.24,0.,2.19-I*.87);
        Model.Limb(C+FVector(.3,-2.71,-.53),C+FVector(-.4,2.71,-.24),.24,.29,Lace,6);
    }
    Model.Limb(Ankle+FVector(1.,4.81*Side,.41),Ankle+FVector(7.12,5.15*Side,-4.61),.49,.28,Lining);
    const FQuat Out(FVector::UpVector,Side*.174);
    for (int32 I=First;I<Model.Points.Num();++I)
    {
        auto& V=Model.Points[I];
        V.Position=Ankle+Out.RotateVector(V.Position-Ankle);
        V.Normal=Out.RotateVector(V.Normal);
    }
}
