#include "SpectatorPortrait.h"
#include "VenueModel.h"
#include "StandCast.h"

namespace
{
struct FSection
{
    double Z,Front,Back,Width,Nose,UV;
    float Light;
};

// In centimetres about the eye line. Concentrate rings at the bridge, mouth
// and jaw. The two outlying tiers reuse a subset of the same cross sections.
constexpr FSection FeaturesAt[]={
    {-11.5, 7.7, 1.1, 2.92,0., .711,.44f},
    {-10.4, 9.5,-3.1, 4.89,0., .682,.69f},
    { -8.6, 9.7,-6.2, 6.21,0., .641,.81f},
    { -7.0, 9.57,-8., 6.68,.54,.59,.89f},
    { -5.9, 9.5,-9.5, 7.11,.59,.554,.92f},
    { -4.5, 9.54,-10.,7.38,.89,.516,.79f},
    { -3.4, 9.61,-10.,7.53,2.81,.484,.91f},
    { -2.2, 9.73,-10.,7.86,2.17,.443,.95f},
    { -1.0, 9.39,-10.,8.06,1.36,.41,.85f},
    {   .4, 9.15,-10.,8.18,1.15,.372,.79f},
    {  1.7,10.08,-10.,8.32,.5,.324,1.f},
    {  3.3, 9.99,-10.,8.51,.25,.27,1.f},
    {  5.7, 9.72,-10.,8.08,.04,.199,.98f},
    {  8.4, 7.93,-9.7,6.72,0.,.121,.92f},
    { 10.3, 4.63,-5.7,4.43,0.,.07,.72f},
    { 11.6, 1.44,-2.1,1.13,0.,.05,.63f}
};
constexpr int32 High[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
constexpr int32 Medium[]={0,2,3,5,6,9,10,12,13,15};
constexpr int32 Low[]={0,3,6,9,11,13,15};

void Orient(FVenueModel& Model,int32 Start,int32 Count,int32 Sides)
{
    for (int32 J=0;J<Count;++J)
    {
        const int32 At=Start+J*Sides;
        for (int32 I=0;I<Sides;++I)
        {
            auto& Center=Model.Points[At+I];
            const FVector Along=Model.Points[At+(I+1)%Sides].Position-Model.Points[At+(I+Sides-1)%Sides].Position;
            const FVector Up=Model.Points[At+I+int32(J+1<Count)*Sides].Position-
                             Model.Points[At+I-int32(J>0)*Sides].Position;
            const FVector Normal=FVector::CrossProduct(Along,Up).GetSafeNormal();
            Center.Normal=Normal.IsNearlyZero() ? Center.Normal : Normal;
        }
    }
}
}

void FSpectatorPortrait::Features(FVenueModel& Model,EDetail Level) const
{
    constexpr int32 Steps[]={10,16,28};
    const int32 Sides=Steps[int(Level)];
    const int32* Layers=Level==EDetail::Balcony ? Low : Level==EDetail::LowerTier ? Medium : High;
    const int32 Count=Level==EDetail::Balcony ? UE_ARRAY_COUNT(Low) :
                      Level==EDetail::LowerTier ? UE_ARRAY_COUNT(Medium) : UE_ARRAY_COUNT(High);
    const double W=.50+.5*Build;
    const double Chin=.9+.041*(Style%5);
    const int32 Start=Model.Points.Num();
    for (int32 Layer=0;Layer<Count;++Layer)
    {
        const auto& R=FeaturesAt[Layers[Layer]];
        const double Jaw=FMath::Lerp(1.,Chin,FMath::SmoothStep(2.,11.,-R.Z));
        for (int32 I=0;I<Sides;++I)
        {
            const double Phi=I*UE_DOUBLE_TWO_PI/Sides;
            const double A=Phi-.445*FMath::Sin(Phi);
            const double C=FMath::Cos(A),S=FMath::Sin(A);
            const double Ears=FMath::Max(0.,-C);
            const double Width=R.Width*W*Jaw;
            const double Y=S*Width;
            const double X=(R.Front+R.Back)*.5+C*(R.Front-R.Back)*.5+
                R.Nose*FMath::Exp(-Y*Y*.445)*FMath::Max(C,0.)+.36*FMath::Max(C,0.)*FMath::Abs(S);
            const double V=R.UV+Ears*.09;
            const double U=.5+S*(.262+.045*FMath::Max(C,0.));
            const int32 Id=Model.Point(Head+FVector(X,Y,R.Z),FVector(C,S,0.),Skin*R.Light);
            // The front lies inside the fitted portrait atlas. Its sides
            // fade to a uniform tint behind the ears and under the hair.
            Model.Points[Id].Detail={U,V};
        }
        if (Layer) Model.Link(Start+(Layer-1)*Sides,Start+Layer*Sides,Sides);
    }
    Orient(Model,Start,Count,Sides);
    if (Level!=EDetail::Balcony)
        for (int Sign:{-1,1})
            Model.Ellipse(Head+FVector(-.47,8.08*W*Sign,-1.97),{1.91,1.29,3.14},Skin*.83f,7);
}

void FSpectatorPortrait::Coiffure(FVenueModel& Model,EDetail Level) const
{
    const bool Far=Level==EDetail::Balcony;
    const int32 Sides=Far?10:Level==EDetail::Official?22:14;
    const double W=.5+.50*Build;
    const double Height=Cap ? .21 : .97+.42*(Style%5);
    const bool Parted=Style%3==0;
    const int32 Base=Model.Points.Num();
    const int32 Layers=Far?4:6;
    for (int32 J=0;J<Layers;++J)
    {
        const double T=double(J)/(Layers-1);
        for (int32 I=0;I<Sides;++I)
        {
            const double A=I*UE_DOUBLE_TWO_PI/Sides;
            const double C=FMath::Cos(A),S=FMath::Sin(A);
            const double Front=FMath::SmoothStep(.12,.84,C);
            const double Back=FMath::SmoothStep(-.48,.38,-C);
            const double Hairline=FMath::Lerp(FMath::Lerp(.89,-7.,Back),6.11+.54*FMath::Cos(6*A+Style),Front);
            const double Edge=FMath::Lerp(Hairline,10.89,T);
            const double Angle=T*UE_DOUBLE_HALF_PI;
            const double Lift=FMath::Sin(Angle);
            const double Z=FMath::Lerp(Edge,11.22+Height,Lift*Lift);
            const double Tuft=(!Cap && Parted ? 1.06*S : 0.)*Front;
            const double Curl=(Style%4==0 ? .38 : .17)*FMath::Cos(7*A+J*.46);
            const double Curve=FMath::Sqrt(FMath::Max(.002,1.-FMath::Square(FMath::Max(Z-4.2,0.)/(7.02+Height))));
            const double Width=(8.73*W+.27*Height+Curl)*Curve;
            const double Depth=(10.68+.33*Height+Tuft+Curl)*Curve;
            const FVector P(Depth*C-.78*T,Width*S,Z+.58*Tuft*Lift);
            const float Value=float((.61+.53*T)*(.94+.18*Curl));
            Model.Point(Head+P,FVector(C,S,Lift),Hair*Value);
        }
        if (J) Model.Link(Base+(J-1)*Sides,Base+J*Sides,Sides);
    }
    Orient(Model,Base,Layers,Sides);
    if (LongHair)
    {
        Model.Ellipse(Head+FVector(-8.,0.,-6.91),{6.29,9.01,16.34},Hair*.78f,Far?6:10);
        if (!Far)
            for (int D:{-1,1})
                Model.Ellipse(Head+FVector(-2.4,D*8.27,-8.91),{7.1,2.67,13.66},Hair*.87f,8);
    }
    else if (!Far && Style%7==5)
        Model.Ellipse(Head+FVector(-10.25,0.,7.21),{6.3,5.8,6.11},Hair*.85f,9);
}

void FSpectatorPortrait::Accessories(FVenueModel& Model,EDetail Level) const
{
    const bool Far=Level==EDetail::Balcony;
    const bool Crew=Level==EDetail::Official;
    if (Cap || (!Far && LongHair && Style%3==0))
    {
        const int32 Sides=Far?9:Crew?28:15;
        const bool Brim=!Cap;
        const int32 Crown=Model.Points.Num();
        Model.Form(Head,Trim,Sides,{{2.21,11.16,8.99,.23,0,.47f},{2.68,11.64,9.27,.16},
            {4.02,11.81,9.53,.03},{8.12,10.82,9.01,-.13},{10.89,8.74,7.69,-.63},
            {12.49,5.21,4.38,-1.},{13.18,.16,.13,-1.}});
        if (!Far)
        {
            for (int32 I=Crown;I<Model.Points.Num();++I)
            {
                const double A=(I-Crown)%Sides*UE_DOUBLE_TWO_PI/Sides;
                const float Darkness=float(.934-.069*FMath::Cos(6.*A));
                auto& V=Model.Points[I];
                V.Shade.R*=Darkness; V.Shade.G*=Darkness; V.Shade.B*=Darkness;
            }
            Model.Ellipse(Head+FVector(-1.,0,13.13),{.62,.72,.43},Trim*.72f,7);
        }
        if (Brim)
            Model.Ellipse(Head+FVector(.27,0,2.63),{14.76,13.37,.39},Trim,Sides);
        else
        {
            // Curved bill. Both sides share a rolled edge so the underside
            // stays visible from the low angle of the umpire camera.
            const int32 Bill=Model.Points.Num();
            const int32 N=Far?6:Crew?16:9;
            constexpr int32 Section=6;
            for (int32 I=0;I<=N;++I)
            {
                const double U=I*2./N-1.;
                const double Root=10.7-5.1*U*U;
                const double End=18.46-10.89*U*U;
                const double Z=3.41-1.06*U*U;
                for (int32 J=0;J<Section;++J)
                {
                    const double T=J==0 || J==5 ? 0. : J==1 || J==4 ? .85 : 1.;
                    const double Sign=J<3?1.:-1.;
                    FVector P(FMath::Lerp(Root,End,T),8.37*U,Z-.67*T+Sign*.154);
                    FVector Normal(.08,Sign*.22*U,Sign);
                    Model.Point(Head+P,Normal,Trim*(J<3 ? 1.f : .49f));
                }
                if (I) Model.Link(Bill+(I-1)*Section,Bill+I*Section,Section);
            }
        }
        if (Crew)
        {
            const FLinearColor White(.79f,.89f,.89f);
            for (int32 D:{-1,0,1})
                Model.Limb(Head+FVector(11.81,D*1.1,5.24),Head+FVector(11.29,D*1.1+.72,7.32),.31,.29,White,7);
        }
    }
    if (Crew && !Cap)
    {
        const FLinearColor Hardware(.015f,.023f,.038f);
        Model.Ellipse(Head+FVector(.5,-8.56,-1.52),{2.24,1.17,2.46},Hardware,13);
        Model.Limb(Head+FVector(1.,-9.4,-1.72),Head+FVector(7.,-8.45,-5.21),.17,.19,Hardware,7);
        Model.Limb(Head+FVector(7.,-8.45,-5.21),Head+FVector(12.36,-4.15,-6.14),.21,.19,Hardware,7);
        Model.Ellipse(Head+FVector(12.43,-3.76,-6.11),{.61,.93,.67},Hardware,11);
    }
    if (Shades)
    {
        const auto Lens=FLinearColor(.014f,.021f,.031f);
        for (int D:{-1,1})
        {
            Model.Ellipse(Head+FVector(9.67,3.47*D,.18),{1.17,3.16,2.12},Lens,Far?6:10);
            if (!Far) Model.Limb(Head+FVector(9.19,6.24*D,1.29),Head+FVector(0.,8.3*D,1.07),.37,.29,Lens,5);
        }
        if (!Far) Model.Limb(Head+FVector(10.64,-1.8,.81),Head+FVector(10.64,1.8,.81),.36,.37,Lens,5);
    }
}

void FSpectatorPortrait::Append(FVenueModel& Model,EDetail Level) const
{
    if (Fitted)
        Fitted->Append(Model,Head,Level==EDetail::Official,.5+.5*Build,Hair,Cap,Level==EDetail::Balcony);
    else Features(Model,Level);
    if (!Fitted || (Level!=EDetail::Official && !Cap && (LongHair || Style%5<2)))
        Coiffure(Model,Level);
    Accessories(Model,Level);
}
