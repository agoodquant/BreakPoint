#include "HarbourCourt.h"
#include "VenueModel.h"
#include "SpectatorPortrait.h"
#include "SolanaLens.h"
#include "StandCast.h"
#include "OfficialKit.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
FLinearColor Dye(uint32 RGB)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB)));
}

enum class ERole { Spectator, Chair, Judge, Runner };

struct FMember : FVenueModel
{
    FLinearColor Skin,Hair,Shirt,Lower,Trim;
    bool Cap=false,Shades=false,LongHair=false;
    double Build=1.;
    int32 Style=0;
    int32 Rings=8;
    ERole Role=ERole::Spectator;
    FVector Head{};
    const FStandFace* Portrait=nullptr;

    void Complexion(int32 First)
    {
        if (!Portrait) return;
        // Sample a clean cheek patch with a continuous local gradient for
        // arms, hands and neck. No UVs from the eyelids or mouth on a wrist.
        for (int32 I=First;I<Points.Num();++I)
        {
            auto& V=Points[I];
            V.Detail={-3.643+V.Normal.Y*.021,.456+.032*V.Normal.X};
        }
    }


    void Face(bool Upper=false)
    {
        using Detail=FSpectatorPortrait::EDetail;
        FSpectatorPortrait Profile{Head,Skin,Hair,Role==ERole::Spectator?Trim:Dye(0x142e52),
                                   Build,Style,Cap,Shades,LongHair,Portrait};
        Profile.Append(*this,Upper ? Detail::Balcony : Role==ERole::Spectator ? Detail::LowerTier : Detail::Official);
    }

    void Fabric(int32 First,FVector Hip)
    {
        // The fourth UV set is independent of the animation. Coordinates
        // above 1 identify a sports shirt and preserve the weave when leaning.
        const double Lane=Role==ERole::Spectator ? 2. : 4.;
        for (int32 I=First;I<Points.Num();++I)
        {
            const auto P=Points[I].Position-Hip;
            Points[I].Detail={Lane+P.Y*.018,FMath::Clamp(P.Z/54.,0.,1.)};
        }
    }

    void Top(FVector Hip,double Lean)
    {
        const int32 Jersey=Points.Num();
        const double Mass=Build;
        if (Role!=ERole::Spectator)
            FOfficialKit::Jersey(*this,Hip,Lean,Mass,Shirt);
        else Form(Hip,Shirt,Rings+1,{
            {-4,11.6*Mass,16.9*Mass,0,0,.48f},{4.,14.41*Mass,17.63*Mass,2,0,.54f},
            {16.,13.41*Mass,16.27*Mass,.43*Lean,0,.89f},{32,14.48,19.52*Mass,.79*Lean},
            {45.,12.02,20.89*Mass,Lean,0,.86f},{50.9,9.3,16.7*Mass,Lean+.1,0,.87f},
            {53.54,7.1,8.2,Lean+.18,0,.68f}});
        Fabric(Jersey,Hip);
        const int32 NeckStart=Points.Num();
        Form(Hip+FVector(Lean,0,51.35),Skin,Rings,
            {{-3.,6.,6.,0,0,.42f},{4.,6.25,5.95,1.,0,.59f},{12.,6.43,6.1,3,0,.73f}});
        Complexion(NeckStart);
        Head=Hip+FVector(Lean+4.2,0,68.08);
        if (Role!=ERole::Spectator)
            Polo(Hip+FVector(Lean,0,0));
        else if (Style%3==1)
        {
            Form(Hip+FVector(Lean,0,51.9),Trim,10,{{-1.,9.2,8.9},{2.,8.2,8.25},{3.3,7.21,7.25}});
            Limb(Hip+FVector(Lean+10,0,50),Hip+FVector(Lean+12.91,0,41),1.28,1.,Trim,5);
        }
        int32 First=Points.Num();
        Face();
        Turn(First,Head);
    }

    void Polo(FVector Chest)
    {
        const FLinearColor Collar=FMath::Lerp(Shirt,Dye(0x446085),.25f);
        Form(Chest,Collar,24,{{50.1,10.,10.33},{51.72,9.31,9.49},{52.4,9.22,9.55},
            {53.99,7.94,7.68},{55.46,7.2,6.92},{55.3,6.2,6.34,0.,0.,.64f}});
        Form(Chest,Trim,24,{{53.29,8.88,8.52},{53.77,8.48,8.05}});
        for (int D:{-1,1})
        {
            FVector Corner=Chest+FVector(10.44,3.74*D,47.);
            Contour(Chest+FVector(5.9,5.8*D,54.4),Corner,{0.,1.,0.},Collar*1.24f,8,
                {{0,2.42,.59},{.44,3.15,.54},{.83,1.2,.49},{1.,.16,.12}});
            Limb(Chest+FVector(8.31,1.92*D,51.6),Corner,.34,.21,Trim,6);
        }
        Limb(Chest+FVector(9.51,0.,50.83),Chest+FVector(12.64,0.,41.),1.37,1.28,Shirt*.69f,7);
        for (int Button=0;Button<3;++Button)
            Ellipse(Chest+FVector(11.19+.928*Button,.1,49.4-3.13*Button),{.31,.58,.58},Dye(0xb8cfd1),7);
        // Three angled strokes pick up the mark on the players' uniforms.
        for (int Bar=0;Bar<3;++Bar)
        {
            const double Y=5.5+1.49*Bar;
            Limb(Chest+FVector(13.13-.17*Bar,Y,40.),Chest+FVector(12.63-.17*Bar,Y+1.04,42.7),
                .48,.46,Bar==0 ? Trim : Dye(0xe8ebdc),7);
        }
    }

    void Turn(int32 First,FVector Neck)
    {
        const double Pitch=Role==ERole::Spectator ? -4.5-2.32*(Style%7) : Role==ERole::Chair ? -13. : Role==ERole::Judge ? -8.5 : -6.;
        const FQuat Tilt=FRotator(Pitch,Role==ERole::Spectator ? 1.85*(Style%9-4) : 0.,.81*(Style%7-3)).Quaternion();
        for (int32 I=First;I<Points.Num();++I)
        {
            auto& V=Points[I];
            V.Position=Neck+Tilt.RotateVector(V.Position-Neck);
            V.Normal=Tilt.RotateVector(V.Normal);
            V.Pivot=FVector2D(V.Position.X-Neck.X,V.Position.Y-Neck.Y);
        }
    }

    // Bake a second pose with one elbow and one wrist shared by both
    // adjoining segments. Rotate each cross section with its bone. A simple
    // translation leaves a visible gap when the wrist turns from lap to clap.
    void Applause(int32 First,int32 Forearm,int32 PalmStart,int32 S,FVector A,FVector B,FVector C)
    {
        const double Raise=double(Style%4)*2.68;
        const FVector TargetElbow(A.X+11.8,19.75*S,25.28+Raise*.71);
        const FVector TargetWrist(A.X+27.4,3.26*S,39.82+Raise);
        const FVector Fore=(C-B).GetSafeNormal();
        const FVector Open=(TargetWrist-TargetElbow).GetSafeNormal();
        const FQuat Swing=FQuat::FindBetweenNormals((B-A).GetSafeNormal(),(TargetElbow-A).GetSafeNormal());
        const FQuat Reach=FQuat::FindBetweenNormals(Fore,Open);
        const FVector Finger=FVector(.48,-.086*S,1.).GetSafeNormal();
        const FQuat TurnPalm=FQuat::FindBetweenNormals(Fore,Finger);
        auto Along=[](FVector P,FVector Start,FVector End)
        {
            return FMath::Clamp(FVector::DotProduct(P-Start,End-Start)/(End-Start).SizeSquared(),0.,1.);
        };
        for (int32 I=First;I<Points.Num();++I)
        {
            auto& V=Points[I];
            const FVector P=V.Position;
            if (I<Forearm)
            {
                const double T=Along(P,A,B);
                V.Action=FMath::Lerp(A,TargetElbow,T)+Swing.RotateVector(P-FMath::Lerp(A,B,T))-P;
            }
            else if (I<PalmStart)
            {
                const double T=Along(P,B,C);
                V.Action=FMath::Lerp(TargetElbow,TargetWrist,T)+Reach.RotateVector(P-FMath::Lerp(B,C,T))-P;
                V.Palm=float(T*S);
            }
            else
            {
                V.Action=TargetWrist+TurnPalm.RotateVector(P-C)-P;
                V.Palm=float(S);
            }
        }
    }

    void CrewArm(int32 Sign,FVector A,FVector B,FVector C)
    {
        const FVector Across(0,Sign,0);
        const FVector Reach=(C-B).GetSafeNormal();
        const FVector Left=FVector::VectorPlaneProject(Across,Reach).GetSafeNormal();
        const FVector Back=FVector::CrossProduct(Reach,Left)*Sign;
        const FVector Wrist=C-Reach*3.1;
        // A fitted sleeve, rolled hem and the separate triceps contour. The
        // inner side of the sleeve carries the occlusion of the armpit.
        Contour(A,B,Across,Shirt,18,{{-.231,1.2,2.1},{-.16,5.91,6.48},{-.042,7.84,7.98},
            {.118,7.86,8.08},{.26,7.64,7.74},{.386,7.37,7.12,.93f},{.456,7.56,7.7},
            {.552,7.09,7.65,.79f},{.561,5.9,5.95,.51f}});
        Contour(A,B,Across,Trim,18,{{.46,7.68,7.76},{.484,7.57,7.82},{.499,7.49,7.82}});
        const int32 Exposed=Points.Num();
        Contour(A,B,Across,Skin,16,{{.45,5.83,6.,.36f},{.57,5.62,5.99,.61f},
            {.7,5.31,5.54,.82f},{.88,4.16,4.26,.85f},{.964,3.93,4.05,.81f},{1.045,3.94,3.5,.85f}});
        Ellipse(B,{4.07,3.89,4.43},Skin*.78f,14);
        Contour(B,Wrist,Left,Skin,16,{{-.063,3.2,3.52,.69f},{.048,4.13,4.08,.81f},
            {.171,4.79,4.52,.96f},{.262,4.71,4.34,.93f},{.39,4.24,4.13,.93f},
            {.614,3.36,3.75,.91f},{.87,2.58,3.22,.94f},{.96,2.77,3.04,.88f},{1.07,2.62,3.38,.84f}});
        const FVector Palm=Wrist+Reach*7.87+Back*.98;
        Contour(Wrist,Palm,Left,Skin,13,{{-.09,2.62,2.32,.86f},{.16,3.28,2.52,.87f},
            {.61,4.04,2.39,.96f},{.99,3.95,1.94},{1.16,2.79,1.4,.83f}});
        for (int32 Finger=0;Finger<4;++Finger)
        {
            const double Lane=(Finger-1.5)*1.79;
            FVector Base=Palm+Left*Lane;
            const double Size=Finger==3 ? 5.92 : Finger==1 ? 7.87 : 7.18;
            FVector Joint=Base+Reach*(Size*.56)-Back*1.02;
            FVector Tip=Joint+Reach*(Size*.37)-Back*2.57;
            Limb(Base,Joint,1.01,.88,Skin*.92f,7);
            Limb(Joint,Tip,.89,.71,Skin*.85f,7);
            Ellipse(Tip,FVector(.74),Skin*.81f,5);
        }
        const FVector Thumb=Wrist+Reach*4.3-Left*3.89-Back*.54;
        Limb(Thumb+Left*1.62,Thumb+Reach*3.9-Left*1.58-Back*1.01,1.65,1.06,Skin*.94f,8);
        Complexion(Exposed);
    }

    void Arm(int32 Sign,FVector A,FVector B,FVector C)
    {
        if (Role!=ERole::Spectator) { CrewArm(Sign,A,B,C); return; }
        const int32 First=Points.Num();
        const FVector Across(0.,Sign,0.);
        Contour(A,B,Across,Shirt*.88f,8,{{-.22,.92,1.6},{-.13,5.76,5.92},{.036,7.31,7.11},
            {.18,7.28,7.33},{.52,6.79,6.57},{.55,5.3,5.53,.66f}});
        const int32 Exposed=Points.Num();
        Limb(FMath::Lerp(A,B,.47),B,5.35,3.82,Skin*.79f);
        Ellipse(B,{4.21,4.19,4.18},Skin*.81f,6);
        const FVector Direction=(C-B).GetSafeNormal();
        const FVector Side=FVector::CrossProduct(FVector::UpVector,Direction).GetSafeNormal(1.e-8,Across);
        const FVector Wrist=C-Direction*3.6;
        const int32 Forearm=Points.Num();
        Contour(B,Wrist,Side,Skin*.9f,7,{{-.065,3.83,3.77},{.21,4.76,4.14},
            {.71,3.61,2.96},{1.08,2.98,2.35}});
        const int32 PalmStart=Points.Num();
        const FVector Palm=Wrist+Direction*7.3;
        Contour(Wrist,Palm,Side,Skin,7,{{-.21,2.69,2.57,.86f},{.41,3.83,2.58},
            {.86,3.78,2.09},{1.19,2.95,1.58,.89f}});
        for (int32 Finger=0;Finger<4;++Finger)
        {
            const FVector Start=Palm+Side*(1.64*(Finger-1.5));
            const double Length=Finger==0 ? 4.82 : Finger==2 ? 6.91 : 6.06;
            Limb(Start,Start+Direction*Length-FVector(0.,0.,1.34),1.021,.71,Skin*.92f,5);
        }
        const FVector Thumb=Wrist+Direction*2.-Side*(Sign*2.11);
        Limb(Thumb,Thumb+Direction*4.9-Side*(Sign*2.42),1.69,.96,Skin,6);
        Complexion(Exposed);
        Applause(First,Forearm,PalmStart,Sign,A,B,Wrist);
    }

    void LowerLeg(FVector Knee,FVector Ankle,int32 Side)
    {
        const bool Shorts=Role==ERole::Runner;
        FLinearColor Pant=Shorts ? Skin : Lower*.76f;
        const int32 Exposed=Points.Num();
        if (Role==ERole::Spectator) Limb(Knee,Ankle,6.4,5.,Pant,7);
        else Contour(Knee,Ankle,FVector(0,1,0),Pant,16,
            {{-.11,7.25,7.2,.9f},{.07,6.95,6.8},{.19,6.87,6.49,.94f},{.38,6.5,7.14},
             {.61,5.23,6.14},{.78,4.55,4.87,.83f},{.88,4.65,4.67},{1.07,4.52,4.37,.85f}});
        Ellipse(Knee,{7.86,7.02,7.65},Pant,Rings);
        if (Shorts) Complexion(Exposed);
        const FLinearColor Foot=Role==ERole::Chair || Role==ERole::Judge ? Dye(0x212635) : Dye(0xdedbd0);
        if (Shorts) Limb(Ankle,Ankle+FVector(0,0,13),4.7,5.4,Foot);
        if (Shorts) FOfficialKit::Trainer(*this,Ankle,Side,true);
        else Ellipse(Ankle+FVector(6.2,0,-1.9),{13.9,6.43,6.12},Foot,7);
    }

    void Seated()
    {
        double Lean=Role==ERole::Chair ? 5.3 : Style%4==0 ? 16.45 : Style%5==0 ? -2.52 : 5.75;
        FVector Hip(-.7,0,7.2);
        Top(Hip,Lean);
        Ellipse(Hip,{13.62,17.58,9.32},Lower,8);
        for (int S:{-1,1})
        {
            double Open=(Style%3==0 ? 16.34 : 10.52);
            FVector Knee(36.5,S*Open,7.9+S*1.3);
            FVector Ankle(35.+S*(Style%3==0 ? 6. : 2.),S*(Open+1.),-34.);
            if (Role==ERole::Chair)
            {
                FOfficialKit::Leg(*this,Hip+FVector(0,8.*S,0),Knee,Ankle,S,Lower);
                FOfficialKit::Trainer(*this,Ankle,S,false);
            }
            else
            {
                Limb(Hip+FVector(0,8.*S,0),Knee,10.2,7.44,Lower);
                LowerLeg(Knee,Ankle,S);
            }
            FVector Shoulder=Hip+FVector(Lean,18.22*Build*S,42.3);
            FVector Elbow(Lean+6.,21.47*S,20.7);
            FVector Hand(31.5,8.2*S,18.74);
            if (Role==ERole::Chair)
            {
                Elbow={6.5,22.51*S,24.2};
                Hand={37.,11.27*S,23.48};
            }
            else if (Style%5==0)
            {
                // Crossed arms.
                Hand={22.09+Lean,S*-11.6,31.34+S*2.6};
                Elbow={14.+Lean,21.32*S,30.7+S*2.6};
            }
            else if (Style%5==1)
            {
                Hand={38.,4.8*S,32.5};
                Elbow={14.+Lean,19.4*S,24.8};
            }
            else if (Style%5==2 && S>0)
            {
                Elbow={26.,21.8,37.5};
                Hand=Head+FVector(14.12,7.92,-3.24);
            }
            Arm(S,Shoulder,Elbow,Hand);
        }
        if (Role==ERole::Chair)
        {
            Box({39.,0,19.},{20.,42.,3.3},Dye(0x202b3d));
            Box({43.,0,23.4},{1.4,26.,13.25},Dye(0x2f4052));
            Box({32.,0.,-42.3},{32.,52.,3.},Dye(0x26364a));
        }
    }

    void Standing()
    {
        bool Runner=Role==ERole::Runner;
        const double Lean=Runner ? 3.8+.6*(Style%3) : 24.1+1.35*(Style%3);
        FVector Hip(0,0,Runner?90.:82.);
        Top(Hip,Lean);
        FOfficialKit::Waist(*this,Hip,Lower);
        for (int S:{-1,1})
        {
            FVector Knee(Runner?4.:16.3,S*(Runner?12.:17.),46.);
            FVector Ankle(0,S*(Runner?14.:22.),8.);
            const FVector Start=Hip+FVector(0,S*8.,0);
            if (Runner)
            {
                const int32 KneeSkin=Points.Num();
                Limb(FMath::Lerp(Start,Knee,.57),Knee,7.72,6.8,Skin*.86f,13);
                Complexion(KneeSkin);
            }
            if (Runner)
            {
                const FVector Hem=FMath::Lerp(Start,Knee,.698);
                Contour(Start,Hem,{0.,1.,0.},Lower,Rings,{{-.11,9.4,10.8},{.11,10.3,11.81},
                    {.31,10.04,11.29,.79f},{.4,10.52,11.19,.93f},{.69,9.49,10.53},
                    {.89,9.33,10.14,.85f},{1.04,9.68,10.09},{1.03,6.09,5.36,.42f}});
                Contour(Start,Hem,{0.,1.,0.},Trim,14,{{.937,9.81,10.51},{.961,9.86,10.53}});
                LowerLeg(Knee,Ankle,S);
            }
            else
            {
                FOfficialKit::Leg(*this,Start,Knee,Ankle,S,Lower);
                FOfficialKit::Trainer(*this,Ankle,S,false);
            }
            FVector Shoulder=Hip+FVector(Lean,18.39*S,42.3);
            FVector Hand=Runner ? FVector(18.4,S*6.,84.) : Knee+FVector(5.7,2.45*S,14.94);
            FVector Elbow=Runner ? FVector(3.5,S*22.,102.) : FVector(14.7,S*23.,91.);
            Arm(S,Shoulder,Elbow,Hand);
        }
        if (Runner)
            Ellipse({19.7,0.,85.68},{3.35,3.35,3.35},Dye(0xd8f153));
    }

    // Only the upper body is visible behind the preceding row. A clean
    // silhouette costs less than transforming the hidden half of each fan.
    void UpperRows()
    {
        double Lean=Style%4==0 ? 12. : Style%3==0 ? -2. : 4.;
        Form({},Shirt,7,{{2,12.,17.,0,0,.32f},{27,13.2,17.5,Lean*.5,0,.75f},
            {51,11.4,21.8*Build,Lean},{57,6.9,8.,Lean+1.3}});
        Fabric(0,{0,0,4});
        const int32 CollarStart=Points.Num();
        Form({Lean,0.,56.},Skin,7,{{-3.,6.,6.,0.,0.,.42f},{10.,6.,6.,1.,0.,.65f}});
        Complexion(CollarStart);
        const int32 HeadStart=Points.Num();
        Head=FVector(Lean+3.7,0.,74.);
        Face(true);
        Turn(HeadStart,Head);
        for (int D:{-1,1})
        {
            const int32 Start=Points.Num();
            FVector Elbow(8.+Lean,D*21.48,22.);
            FVector Shoulder(Lean,D*17.32*Build,51.);
            Limb(Shoulder,Elbow,7.15,4.83,Shirt*.76f,5);
            const int32 Wrist=Points.Num();
            FVector Palm(Style%3==1 ? 20.+Lean : 34.,D*3.21,Style%3==1 ? 29.65 : 16.5);
            Limb(Elbow,Palm,4.37,3.44,Skin*.75f,5);
            const int32 Fingers=Points.Num();
            const FVector Knuckle=Palm+(Palm-Elbow).GetSafeNormal()*8.7;
            Limb(Palm,Knuckle,3.47,2.6,Skin*.82f,5);
            Complexion(Wrist);
            Applause(Start,Wrist,Fingers,D,Shoulder,Elbow,Palm);
        }
    }

    // The front rows have no seat in front to hide the legs. Keep the
    // seated silhouette under the balcony model at broadcast distance.
    void SeatedLegs()
    {
        const FVector Hip(-.7,0.,7.);
        Ellipse(Hip,{13.,17.6,9.3},Lower,6);
        for (int D:{-1,1})
        {
            const double Open=Style%3==0 ? 16.34 : 10.52;
            const FVector Knee(36.5,D*Open,7.9+D*1.3);
            const FVector Ankle(35.+D*(Style%3==0 ? 6. : 2.),D*(Open+1.),-34.);
            Limb(Hip+FVector(0.,8.*D,0.),Knee,10.2,7.4,Lower,5);
            Limb(Knee,Ankle,7.4,4.6,Lower*.86f,5);
            Ellipse(Ankle+FVector(6.,0.,-2.),{13.,5.2,5.5},Trim*.74f,5);
        }
    }

    FMember(int32 Design,ERole Type,bool Distant=false,const FStandFace* FaceData=nullptr)
        : Portrait(FaceData)
    {
        static constexpr uint32 Colors[]={0xe6dfcd,0x6badc4,0xf2efea,0x204478,0xa43146,0xd1cbbd,
            0x206160,0x182542,0xdb8454,0xadbac4,0xc46676,0x303340,0xdbcdb8,0xf2eee4,
            0x739d92,0x63a3ac,0x2b456f,0x223758,0x9ba6ae,0xd4b065,0x6b5860,0x29417d,
            0x4788ad,0x529cb1,0xe7e4d8,0xab6955,0x17283f,0x7d2f4b,0x98acc7,0xd9e5e8};
        static constexpr uint32 Complexions[]={0xab694b,0x774430,0xd6986d,0xedbb8e,0x966450,0xe7b898,0xc48765};
        static constexpr uint32 HairColors[]={0x302522,0x0b0909,0x4c3427,0x946244,0xac8863,0x99979a,0x221a1a};
        Role=Type;
        Style=Design;
        Motion=Role==ERole::Spectator ? 1.f : .17f;
        Seat=Role==ERole::Runner || Role==ERole::Judge ? 81. : 0.;
        Skin=Portrait ? FLinearColor(1.11f,1.08f,1.05f) : Dye(Complexions[(Style*3+5)%7]);
        Hair=Dye(HairColors[Style*5%7]);
        constexpr uint32 Hues[]={0xe7e1cc,0x243144,0x285581,0x204452,0xba5b40,0xd7dfd9,0xf3ecd1};
        Trim=Dye(Hues[(Style/2)%7]);
        Shirt=Dye(Colors[Design%UE_ARRAY_COUNT(Colors)]);
        Lower=Dye(Style%3 ? 0x27354c : 0x6a727a);
        Cap=Style%4==2;
        LongHair=Style%4==3 || Style%7==1;
        Shades=Style%6==4 || Style%9==3;
        Build=.87+.05*(Style%6);
        if (Role!=ERole::Spectator)
        {
            Rings=22;
            Build=.939+.022*(Design%4);
            Trim=Dye(0x63dfc5);
            Shirt=Dye(Role==ERole::Runner ? 0x187373 : 0x1a3354);
            Lower=Dye(Role==ERole::Runner ? 0x121f34 : 0xb3b6b3);
            Cap=Role!=ERole::Chair;
            LongHair=Shades=false;
            Hair=Dye(Role==ERole::Chair ? 0x5b493e : Design%2 ? 0x36221b : 0x231919);
        }
        if (Distant) UpperRows();
        else if (Role==ERole::Judge || Role==ERole::Runner) Standing();
        else Seated();
    }
};
}

void FHarbourView::FillStadium(UProceduralMeshComponent* Arena)
{
    UMaterialInterface* Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Grandstand.M_Grandstand"));
    if (!Cloth) return;
    auto* Instance=UMaterialInstanceDynamic::Create(Cloth,Arena);
    if (auto* Detail=LoadObject<UTexture2D>(nullptr,TEXT("/Game/HarbourPlayers/Tour02_Skin.Tour02_Skin"),nullptr,LOAD_NoWarn))
        Instance->SetTextureParameterValue(TEXT("Complexion"),Detail);
    Stands.Reset();
    LowerRows.Reset();
    FrontRow.Reset();
    NearOfficials.Reset();
    ShowFrontRow=false;
    SavedTriangles=0;
    WideRows=false;
    Stands.Add(Instance);
    FStandFace Profiles[FStandFace::Count];
    for (int32 Index=0;Index<FStandFace::Count;++Index)
        if (Profiles[Index].Fit(Index,Cloth,Arena)) Stands.Add(Profiles[Index].Fabric);
    auto Select=[&Profiles](int32 Id)->const FStandFace*
    {
        return Profiles[Id].Fabric ? &Profiles[Id] : nullptr;
    };
    auto Material=[Instance](const FStandFace* Profile)
    {
        return Profile ? Profile->Fabric : Instance;
    };
    constexpr int32 Front=30,Upper=17,Designs=Front+Upper;
    TArray<FTransform> Sections[Designs];
    FRandomStream Random(74531);
    int32 Spectators=0;
    // Keep the aisle and chair positions in sync with Tools/venue.py.
    for (bool End:{false,true})
    for (int D:{-1,1})
    for (int Row=0;Row<10;++Row)
    {
        double Along=End ? 26.5+Row*1.7 : 38.;
        double Distance=(End ? 1885. : 1185.)+120.+Row*85.;
        int32 N=int32(Along/1.22);
        int32 Previous=INDEX_NONE;
        for (int32 I=-N;I<=N;++I)
        {
            if ((I%14+14)%14<2) continue;
            if (Random.FRand()<(Row<3 ? .045f : .111f)) continue;
            double Left=60.*I+Random.FRandRange(-1.9f,1.9f);
            FVector Pos(End ? D*Distance : Left,End ? Left : D*Distance,224.+Row*41.+42.2);
            int32 Who=Row<3 ? Random.RandRange(0,Front-1) : Front+Random.RandRange(0,Upper-1);
            if (Previous==Who)
                Who=Who<Front ? (Who+11)%Front : Front+(Who-Front+5)%Upper;
            Previous=Who;
            FRotator Facing(0.,(End ? (D>0?180.:0.) : -90.*D)+Random.FRandRange(-9.f,9.f),0.);
            double Width=Random.FRandRange(.89f,1.055f);
            FVector Scale(1.,Width,Random.FRandRange(.922f,1.099f));
            Sections[Who].Emplace(Facing,Pos,Scale);
            ++Spectators;
        }
    }
    int32 Batches=0;
    for (int I=0;I<Designs;++I)
    {
        const FStandFace* Profile=Select((5*I+11)%FStandFace::Count);
        FMember Model(I,ERole::Spectator,I>=Front,Profile);
        auto* Full=Model.Place(Arena,Material(Profile),Sections[I]);
        if (!Full) continue;
        ++Batches;
        if (I>=Front) continue;
        // Identical transforms, face profiles and shader clocks retain
        // every spectator and their reaction when the camera changes.
        FMember Light(I,ERole::Spectator,true,Profile);
        Light.SeatedLegs();
        if (auto* Wide=Light.Place(Arena,Material(Profile),Sections[I]))
        {
            Wide->SetVisibility(false);
            auto& Pair=LowerRows.AddDefaulted_GetRef();
            Pair.Full=Full;
            Pair.Wide=Wide;
            SavedTriangles+=Sections[I].Num()*((Model.Triangles.Num()-Light.Triangles.Num())/3);
        }
    }
    // Reproject the first row into the high camera's frustum. The
    // heads must stay clear of both the clay and the clip plane all
    // the way through a tilt. The same spectator material animates
    // these seats without casting extra shadows on the court.
    FRandomStream Seats(19715);
    constexpr int32 Gallery[]={3,14,11,24,26,17,20,9,7,12,1,22,18,0,27,25,6};
    for (int32 I=0;I<int32(UE_ARRAY_COUNT(Gallery));++I)
    {
        const int32 Style=Gallery[I];
        FMember Fan(Style,ERole::Spectator,false);
        TArray<FTransform> Places;
        for (int32 Seat=I-18;Seat<=18;Seat+=int32(UE_ARRAY_COUNT(Gallery)))
        {
            if (Seat==-7 || Seat==5 || Seat==12) continue;
            const double Height=Seats.FRandRange(1.146f,1.414f);
            const double Offset=Seat*64.+Seats.FRandRange(-7.f,7.f);
            const double Top=Seats.FRandRange(44.f,61.f);
            const double Yaw=Seats.FRandRange(-10.7f,10.7f)-Offset*.018;
            const double Elevation=Top-Height*(Fan.Head.Z+12.);
            Places.Emplace(FRotator(0.,Yaw,0.),FVector(100.*Harbour::SolanaLens::SeatsZ,Offset,Elevation),FVector(Height));
        }
        if (auto* Group=Fan.Place(Arena,Instance,Places))
        {
            Group->SetVisibility(false);
            FrontRow.Add(Group);
        }
    }

    auto Crew=[&](int32 Identity,int32 Design,ERole Job,FRotator Facing,FVector Where,double Scale)
    {
        const auto* Profile=Select(Identity);
        FMember Person(Design,Job,false,Profile);
        auto* Group=Person.Place(Arena,Material(Profile),{FTransform(Facing,Where,FVector(Scale))},true);
        // The shoulders of the near officials lie between the main
        // camera and the front seats. Other cameras see the full crew.
        if (Group && Where.X<-1700.) NearOfficials.Add(Group);
    };
    Crew(7,13,ERole::Chair,{0,-90,0},{0,733,212},1.);
    int32 Index=0;
    constexpr int32 Sideline[]={3,10,2,9};
    constexpr int32 Team[]={11,4,1,14};
    for (int D:{-1,1})
    {
        for (int S:{-1,1})
        {
            Crew(Sideline[Index],2+Index,ERole::Judge,{0.,D>0 ? 180. : 0.,0.},
                {1810.*D,S*550.,0.},.964+.021*(Index%3));
            Crew(Team[Index],6+Index,ERole::Runner,{0.,D>0 ? 180.-S*17. : S*17.,0.},
                {1815.*D,S*1010.,0.},.886+.026*(Index%3));
            ++Index;
        }
        Crew(D>0?6:12,16+D,ERole::Judge,{0.,90.,0.},{639.*D,-1118.,0.},1.);
    }
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_STANDS people=%d groups=%d crew=11 portraits=%d"),
        Spectators,Batches,Stands.Num()-1);
}

void FHarbourView::SetWideRows(bool Wide,bool FromStand)
{
    if (ShowFrontRow!=FromStand)
    {
        ShowFrontRow=FromStand;
        for (auto& Group:FrontRow)
            if (auto* Row=Group.Get()) Row->SetVisibility(FromStand);
        for (auto& Group:NearOfficials)
            if (auto* Official=Group.Get()) Official->SetVisibility(!FromStand);
    }
    if (Wide==WideRows) return;
    WideRows=Wide;
    for (auto& Pair:LowerRows)
    {
        if (auto* Full=Pair.Full.Get()) Full->SetVisibility(!Wide);
        if (auto* Far=Pair.Wide.Get()) Far->SetVisibility(Wide);
    }
}

void FHarbourView::WatchPoint(bool Scored,int RallyLength,float Dt,bool Cut,float Attention,float Response)
{
    if (Stands.IsEmpty()) return;
    const float Goal=Scored ? FMath::Min(1.f,.44f+.053f*RallyLength+.374f*Response) : 0.f;
    if (Cut) CrowdResponse=0;
    CrowdResponse=FMath::FInterpConstantTo(CrowdResponse,Goal,Dt,Scored ? 2.16f : 1.62f);
    const float Length=Tracking ? FMath::Clamp(BallPosition.z*.064f,-1.f,1.f) : 0.f;
    const float Width=Tracking ? FMath::Clamp(BallPosition.x*.111f,-.74f,.74f) : 0.f;
    TrackLength=Cut ? Length : FMath::FInterpTo(TrackLength,Length,Dt,8.f);
    TrackWidth=Cut ? Width : FMath::FInterpTo(TrackWidth,Width,Dt,8.f);
    for (auto& Group:Stands)
    {
        auto* Mat=Group.Get();
        if (!Mat) continue;
        Mat->SetScalarParameterValue(TEXT("StandsTime"),Time);
        Mat->SetScalarParameterValue(TEXT("Applause"),CrowdResponse);
        Mat->SetScalarParameterValue(TEXT("Attention"),Attention*(1.f-CrowdResponse));
        Mat->SetScalarParameterValue(TEXT("TrackLength"),TrackLength);
        Mat->SetScalarParameterValue(TEXT("TrackWidth"),TrackWidth);
    }
}
