#include "HarbourFace.h"
#include "PlayerLook.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
// Sample the cranial vault above the ears. This is done once when an
// athlete is equipped. The cap, its binding and the visor share a pattern
// so their curved edges still meet after fitting a wider or taller head.
struct FCapPattern
{
    static constexpr int32 VisorSteps=96;
    static constexpr double Thickness=.34;
    double Centre=0,Half=0,Width=0,Top=0;
    explicit FCapPattern(const FProcMeshSection& Face)
    {
        double Front=0,Back=0;
        for (const auto& Vertex:Face.ProcVertexBuffer)
        {
            const auto& P=Vertex.Position;
            if (P.Z<2.78) continue;
            Top=FMath::Max(Top,P.Z);
            Front=FMath::Max(Front,P.X);
            Back=FMath::Max(Back,-P.X);
            Width=FMath::Max(Width,FMath::Abs(P.Y));
        }
        Centre=(Front-Back)*.5;
        Half=(Front+Back)*.5+.58;
        Width+=.54;
        Top+=.97;
    }

    FVector Crown(double A,double V,bool Notch=true) const
    {
        const double C=FMath::Cos(A),S=FMath::Sin(A);
        // Keep the band seated at the temples, leaving room above
        // the eyes for the overhead and the highest point of a toss.
        const double Hem=2.75+.94*C+.36*C*C+.39*FMath::SmoothStep(.04,.94,C);
        // A horseshoe cut-out at the back leaves the hair visible above
        // the webbing. Do not stretch the seam up to the button.
        const double Q=S/.406;
        const double Arch=Notch && C<0. && FMath::Abs(Q)<1. ?
            3.92*FMath::Pow(1.-Q*Q,.65) : 0.;
        const double Start=FMath::Asin(Arch/(Top-Hem));
        const double T=FMath::Lerp(Start,1.57069,V);
        const double H=FMath::Sin(T),R=FMath::Cos(T)*(1.+.083*H);
        const double Edge=FMath::Cos(6.*A);
        // Leave room for the short hair at the back of the head. The
        // front stays snug even on the short, wide skulls.
        const double Ease=.566*FMath::SmoothStep(-.21,.543,-C)*(1.-.72*H);
        const double Pucker=Ease+.068*Edge-.047*FMath::Pow(.5-.5*Edge,6.)
            +.044*FMath::Sin(16.*A+H*8.)*(1.-H)+.036*FMath::Sin(7.*A-H*10.);
        const double Lift=.14*FMath::SmoothStep(.62,1.,C)*FMath::Sin(H*UE_DOUBLE_PI);
        return FVector(Centre-.71*H+R*(Half+Pucker+Lift)*C,
                       R*(Width+Pucker)*S,Hem+(Top-Hem)*H);
    }

    FVector Visor(double U,double V) const
    {
        const double Q=2.*U-1.,A=1.216*Q;
        FVector P=Crown(A,0.);
        const double S=FMath::Sin(A);
        // Carry the brim under the brow panel. Roll the edge down toward
        // the temples, with a small kick at the outer corners.
        const double Arc=FMath::Sqrt(FMath::Max(0.,1.-FMath::Pow(FMath::Abs(Q),5.)));
        // Tuck both ends under the temple band. The outer edge tapers
        // back into the crown and the fall of the brim eases with it.
        const double Wing=FMath::SmoothStep(.87,1.,FMath::Abs(Q));
        // Spread the vertical curve over the panel. A narrow bend at
        // the side would put an upward kink in the coloured binding.
        const double Out=V*(1.-.86*Wing),Bend=V*(1.-.816*Q*Q*Q*Q);
        P.X+=-.55+Out*(1.25+6.38*Arc);
        P.Y+=S*(.78*Out-.09);
        P.Z+=.23-.08*S*S-.05*Bend-(.205+1.18*S*S)*Bend*Bend+.21*Bend*Bend*Bend;
        return P;
    }

    // Project the actual lower edge from the wet surface of each eye.
    // Store elevation (sine) as a quadratic in the lateral component of
    // a horizontal unit ray. The pixel shader can then test a reflected
    // direction after a head turn or a camera change, even in a still.
    FLinearColor Skyline(const FBox& Globe) const
    {
        FVector Origin=Globe.GetCenter();
        Origin.X=Globe.Max.X;
        const auto Edge=[&](int32 I)
        {
            return Visor(double(I)/VisorSteps,1.)-FVector(0.,0.,Thickness)-Origin;
        };
        const auto Elevation=[&](double Slope)
        {
            FVector A=Edge(0);
            for (int32 I=1;I<=VisorSteps;++I)
            {
                const FVector B=Edge(I);
                const double First=A.Y-Slope*A.X,Last=B.Y-Slope*B.X;
                if (First<=0. && Last>0.)
                {
                    const FVector Hit=A+(B-A)*(-First/(Last-First));
                    if (Hit.X>0.) return Hit.GetSafeNormal().Z;
                }
                A=B;
            }
            return 1.;
        };
        // Straight ahead and the two 3:4:5 directions. Each eye can
        // see farther past the outside edge than across the nose.
        const double L=Elevation(-4./3.),M=Elevation(0.),R=Elevation(4./3.);
        return FLinearColor(M,(R-L)/1.6,(L+R-2.*M)/1.28,1.);
    }
};

// The cap is constructed once in head-local centimetres. The textured upper
// and dark underside of the visor have their own normals and a bound edge.
struct FCapFabric
{
    TArray<FVector> P,N;
    TArray<FVector2D> UV;
    TArray<int32> Indices;

    template<class Shape>
    void Patch(int32 Across,int32 Along,Shape Sample,double RepeatU,double RepeatV,bool Reverse=false)
    {
        const int32 Base=P.Num(),Stride=Across+1;
        for (int32 J=0;J<=Along;++J)
        for (int32 I=0;I<=Across;++I)
        {
            double U=double(I)/Across,V=double(J)/Along;
            FVector DU=Sample(FMath::Min(1.,U+.001),V)-Sample(FMath::Max(0.,U-.001),V);
            FVector DV=Sample(U,FMath::Min(1.,V+.001))-Sample(U,FMath::Max(0.,V-.001));
            FVector Normal=FVector::CrossProduct(DU,DV).GetSafeNormal(1.e-16);
            P.Add(Sample(U,V));
            N.Add(Reverse ? -Normal : Normal);
            UV.Emplace(RepeatU*U,RepeatV*V);
            if (I==Across || J==Along) continue;
            int32 A=Base+I+J*Stride,B=A+1,C=A+Stride,D=C+1;
            if (Reverse) Indices.Append({A,B,C,C,B,D});
            else Indices.Append({A,C,B,C,D,B});
        }
    }
    void Finish(UProceduralMeshComponent* Mesh,int32 Index,UMaterialInterface* Fabric,FLinearColor Color)
    {
        Mesh->CreateMeshSection(Index,P,Indices,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        auto* Mat=UMaterialInstanceDynamic::Create(Fabric,Mesh);
        Mat->SetVectorParameterValue(TEXT("Color"),Color);
        Mesh->SetMaterial(Index,Mat);
    }
};
}

void HarbourFace::AddCap(UProceduralMeshComponent* Head,UMaterialInterface* Fabric,
                         const FHarbourExpression& Face,int32 Identity)
{
    const FCapPattern Cut(*Head->GetProcMeshSection(Face.SkinSection));
    for (const auto& Eye:Face.Eyes)
    {
        if (auto* Material=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(Eye.Section)))
        {
            const FBox& Globe=Head->GetProcMeshSection(Eye.Section)->SectionLocalBox;
            Material->SetVectorParameterValue(TEXT("Visor"),Cut.Skyline(Globe));
        }
    }
    FCapFabric Shell,Trim,Lining,Thread;
    auto Crown=[&](double Theta,double H){return Cut.Crown(Theta,H);};
    Shell.Patch(144,26,[&](double U,double V){ return Crown(2.*UE_DOUBLE_PI*U,V); },1.54,.42);
    Thread.Patch(144,2,[&](double U,double V){
        const double A=2.*UE_DOUBLE_PI*U;
        return Crown(A,.017*V)+FVector(.05*FMath::Cos(A),.05*FMath::Sin(A),0);
    },1.6,.018);
    // Fold the lower edge inwards so the cap seats on the temples.
    Lining.Patch(144,3,[&](double U,double V)
    {
        FVector Edge=Crown(2.*UE_DOUBLE_PI*U,0.);
        Edge.X*=1.-.19*V;
        Edge.Y*=1.-.20*V;
        Edge.Z-=.28*FMath::Sin(1.6*V);
        return Edge;
    },1.6,.05,true);
    for (int32 Panel=0;Panel<6;++Panel)
    {
        Thread.Patch(4,26,[&](double U,double V)
        {
            const double A=(Panel+.5)*UE_DOUBLE_PI/3.+(U-.5)*.051;
            const double Ridge=.065*FMath::Sin(UE_DOUBLE_PI*U);
            return Crown(A,V)+FVector(FMath::Cos(A),FMath::Sin(A),V)*Ridge;
        },.018,.45);
        // Thread-bound ventilation eyelets, seated in the tangent plane.
        if (Panel==0 || Panel==3) continue;
        const double A=Panel*UE_DOUBLE_PI/3.;
        const FVector Seat=Crown(A,.479);
        const FVector X=(Crown(A+.006,.479)-Crown(A-.006,.479)).GetSafeNormal();
        const FVector Z=FVector::CrossProduct(X,Crown(A,.49)-Seat).GetSafeNormal();
        const FVector Y=FVector::CrossProduct(Z,X);
        auto Radial=[&](double U) {
            const double R=2.*UE_DOUBLE_PI*U;
            return X*FMath::Cos(R)+Y*FMath::Sin(R);
        };
        Thread.Patch(16,5,[&](double U,double V){
            return Seat+Radial(U)*(.192+.065*FMath::Cos(UE_DOUBLE_PI*V))+
                   Z*(.018+.057*FMath::Sin(UE_DOUBLE_PI*V));
        },.05,.015);
        Lining.Patch(16,1,[&](double U,double V){
            return Seat+Radial(U)*(.173-.172*V)+Z*.024;
        },.041,.016);
    }
    // Cloth-covered button and adjustable rear band.
    Thread.Patch(28,7,[&](double U,double V){
        const double A=U*2.*UE_DOUBLE_PI,T=1.56*V;
        return Crown(0,1)+FVector(.61*FMath::Cos(A)*FMath::Cos(T),.61*FMath::Sin(A)*FMath::Cos(T),
                                  .37*FMath::Sin(T)-.12);
    },.1,.026);
    auto Band=[&](double U,double V) {
        const double A=UE_DOUBLE_PI+(U-.5)*1.04;
        const FVector P=Cut.Crown(A,.112*V,false);
        return P+FVector(-.119,.015*FMath::Sin(A),-.095);
    };
    Shell.Patch(32,4,Band,.31,.063);
    Thread.Patch(6,6,[&](double U,double V) {
        return Band(.72+.12*U,V)+FVector(-.146-.023*FMath::Sin(UE_DOUBLE_PI*U),0,0);
    },.04,.066);
    for (double H : {.09,.86})
        Thread.Patch(32,1,[&](double U,double V){return Band(U,H+.046*V)-FVector(.036,0,0);},.31,.02);
    auto Visor=[&](double U,double V){return Cut.Visor(U,V);};
    Shell.Patch(FCapPattern::VisorSteps,12,Visor,.55,.27,true);
    Lining.Patch(FCapPattern::VisorSteps,12,[&](double U,double V){
        return Visor(U,V)-FVector(0,0,FCapPattern::Thickness);
    },.55,.27);
    Trim.Patch(FCapPattern::VisorSteps,5,[&](double U,double V){
        const FVector Edge=Visor(U,1.);
        const FVector Along=Visor(FMath::Min(1.,U+.001),1.)-Visor(FMath::Max(0.,U-.001),1.);
        const FVector Out=FVector(Along.Y,-Along.X,0.).GetSafeNormal();
        const double Roll=.055*FMath::Sin(UE_DOUBLE_PI*V)*
            (1.-FMath::SmoothStep(.84,1.,FMath::Abs(2.*U-1.)));
        return Edge+Out*Roll-FVector(0,0,FCapPattern::Thickness*V);
    },.55,.024,true);
    // Both sides and the rear seam stay closed when viewed from below.
    for (double End:{0.,1.})
        Lining.Patch(12,1,[&](double U,double V){
            return Visor(End,U)-FVector(0,0,FCapPattern::Thickness*V);
        },.022,.024,End==0.);
    Lining.Patch(FCapPattern::VisorSteps,1,[&](double U,double V){
        return Visor(U,0.)-FVector(0,0,FCapPattern::Thickness*V);
    },.55,.024);
    // Tonal topstitching and the embroidered club mark.
    for (double Row : {.73,.82,.91})
        Thread.Patch(FCapPattern::VisorSteps,1,[&](double U,double V){ return Visor(U,Row+.009*V)+FVector(0,0,.035); },.70,.02,true);
    FCapFabric Crest;
    for (int32 Bar=-1;Bar<=1;++Bar)
        Crest.Patch(3,10,[&](double U,double V)
        {
            const double A=Bar*.083+(U-.5)*.036+(V-.5)*.093;
            return Crown(A,.14+.163*V)+FVector(.11,0,0);
        },.032,.07);
    const int32 Start=Head->GetNumSections();
    const auto& Profile=Harbour::Profile(Identity);
    const bool Pale=PlayerLook::Color(Profile.Shirt).GetLuminance()>.54f;
    const FLinearColor Dye=PlayerLook::Color(Pale ? Profile.Shirt : Identity==0 ? 0x102643 : Profile.Panel);
    const FLinearColor Piping=PlayerLook::Color(Profile.Trim);
    const FLinearColor Stitch=Pale ? Dye*.78f : Dye*1.66f;
    Shell.Finish(Head,Start,Fabric,Dye);
    Lining.Finish(Head,Start+1,Fabric,FLinearColor(.006f,.018f,.022f));
    Trim.Finish(Head,Start+2,Fabric,Piping*.72f);
    Thread.Finish(Head,Start+3,Fabric,Stitch);
    Crest.Finish(Head,Start+4,Fabric,Pale ? Piping : FLinearColor(.88f,.90f,.84f));
}
