#include "HarbourNeck.h"
#include "NeckExtension.h"

FHarbourNeck::FHarbourNeck(const FProcMeshSection& Section,TConstArrayView<int32> Indices,
                           TConstArrayView<float> Weights)
{
    // Weld shading across duplicated texture wedges. Keep the original
    // vertex order so texture coordinates never swim on a twisting neck.
    const int32 Count=Indices.Num();
    TMap<FIntVector,int32> Welds;
    Sites.Reserve(Count);
    Shade.SetNumUninitialized(Count);
    Tangents.SetNum(Count);
    Triangles=Section.ProcIndexBuffer;
    for (int32 I=0;I<Count;++I)
    {
        const auto& V=Section.ProcVertexBuffer[I];
        const FVector P=V.Position;
        const FIntVector Key(FMath::RoundToInt32(P.X*1024.),FMath::RoundToInt32(P.Y*1024.),
                             FMath::RoundToInt32(P.Z*1024.));
        const int32 Weld=Welds.FindOrAdd(Key,Welds.Num());
        const double W=Weights[Indices[I]];
        const double Depth=-P.Z;
        const FVector Out=FVector(P.X+3.86,P.Y,0.).GetSafeNormal();
        const double Radius=FMath::Max(3.,FVector(P.X+3.86,P.Y,0.).Size());
        const FVector Across(-FMath::Abs(Out.Y),FMath::Sign(P.Y)*Out.X,0.);
        const double Angle=FMath::Atan2(FMath::Abs(Out.Y),Out.X);
        // Two slips run from behind the ear towards the sternum and
        // clavicle. Their relief changes with the left and right brace
        // actions. Bake the heights and their derivatives in bind space.
        const double Gain=FMath::SmoothStep(0.,.19,W)*(1.-FMath::SmoothStep(15.5,18.22,Depth));
        // In flexion the closely spaced rings under the chin have room
        // for a single soft ridge. Save the split profile for extension.
        const double Line=Angle-(1.76-.107*(Depth-5.5));
        const double Band=.173*FMath::Exp(-FMath::Square(Line/.232));
        const double Recessed=-.079*FMath::Exp(-FMath::Square((Line-.312)/.205));
        const double Broad=Band+Recessed;
        const double Compression=-2.*(Line*Band/(.232*.232)+(Line-.312)*Recessed/(.205*.205));
        const double Root=FMath::SmoothStep(0.,.195,W)*(1.-FMath::SmoothStep(15.27,18.16,Depth));
        const FVector Compressed=Out*(Root*Broad);
        const FVector CompressedSlope=(Across/Radius-FVector::UpVector*.107)*(Root*Compression);
        constexpr double Tilt=.123;
        const double Arc=Angle-(1.70-Tilt*(Depth-5.5));
        const double Inner=Arc/.212,Outer=(Arc-.303)/.268,Hollow=(Arc-.589)/.271;
        const double Valley=FMath::Exp(-Hollow*Hollow);
        const double Sternal=.251*FMath::Exp(-Inner*Inner);
        const double Clavicular=.105*FMath::Exp(-Outer*Outer);
        const double Dip=-.082*Valley;
        const double Slope=-2.*(Sternal*Inner/.212+Clavicular*Outer/.268+Dip*Hollow/.271);
        const FVector Raise=Out*(Gain*(Sternal+Clavicular+Dip));
        const FVector Gradient=(Across/Radius-FVector::UpVector*Tilt)*(Gain*Slope);

        // The centre of the throat stays on the midline as the two
        // sides pull differently. Blend across the seam below the jaw.
        const double U=Angle/.204,D=(Depth-13.71)/1.19;
        const double Height=.173*Gain*FMath::Exp(-U*U-D*D);
        const FVector Peak=Out*Height;
        const FVector Falloff=(Across*(U/(Radius*.204))-FVector::UpVector*(D/1.19))*(-2.*Height);
        const double Side=FMath::SmoothStep(-2.38,2.38,P.Y);
        const double Recess=Valley+.76*FMath::Exp(-FMath::Square((Arc+.261)/.183))+
                            .26*FMath::Exp(-FMath::Square(U)-FMath::Square((Depth-15.09)/.938));
        Sites.Add({Compressed,CompressedSlope,Raise,Gradient,Peak,Falloff,V.Tangent.TangentX,V.UV1,W,Gain,Recess,Side,
                   Harbour::NeckExtension::Relaxation(Depth,W,Out.X),W*Harbour::NeckExtension::Swallow(Depth,Angle),
                   Weld,V.Tangent.bFlipTangentY});
    }
    Areas.SetNumZeroed(Welds.Num());
    TArray<double> Incident;
    Incident.SetNumZeroed(Welds.Num());
    Links.Reserve(Triangles.Num());
    for (int32 T=0;T<Triangles.Num();T+=3)
    for (int32 K=0;K<3;++K)
    {
        const int32 A=Triangles[T+K],B=Triangles[T+(K+1)%3];
        if (Sites[A].Relax<=0. && Sites[B].Relax<=0.) continue;
        const auto& Mesh=Section.ProcVertexBuffer;
        const double Length=FVector::Distance(Mesh[A].Position,Mesh[B].Position);
        if (Length<.0001) continue;
        // Each interior edge contributes twice. Include both copies in
        // the normaliser too, including edges on different UV islands.
        const double Weight=1./FMath::Max(.12,Length);
        Links.Add({A,B,Weight});
        Incident[Sites[A].Weld]+=Weight;
        Incident[Sites[B].Weld]+=Weight;
    }
    for (auto& Site:Sites) Site.Relax/=FMath::Max(.001,Incident[Site.Weld]);
}

void FHarbourNeck::Settle(TArray<FVector>& Points)
{
    // Three simultaneous spatial passes, starting from this pose each
    // time. A reverse seek never inherits a fold from the previous frame.
    for (int32 Pass=0;Pass<3;++Pass)
    {
        FMemory::Memzero(Areas.GetData(),sizeof(FVector)*Areas.Num());
        for (const auto& E:Links)
        {
            const FVector Gap=(Points[E.B]-Points[E.A])*E.Weight;
            Areas[Sites[E.A].Weld]+=Gap;
            Areas[Sites[E.B].Weld]-=Gap;
        }
        for (int32 I=0;I<Sites.Num();++I)
        {
            const auto& S=Sites[I];
            if (S.Relax<=0.) continue;
            Points[I]+=(Areas[S.Weld]*S.Relax).GetClampedToMaxSize(.127);
        }
    }
}

void FHarbourNeck::Present(UProceduralMeshComponent* Head,int32 Section,TArray<FVector>& Points,
                           TArray<FVector>& Normals,const FQuat& Torso,const FVector& Anchor,
                           const Harbour::StrokeExpression& Expression,const FHarbourFaceLight* Light)
{
    using Key=Harbour::FaceAction;
    if (Light) Settle(Points);
    const double Left=Expression[Key::BraceL],Right=Expression[Key::BraceR];
    const double Lift=.79+.31*Expression[Key::Clench]+.21*Expression[Key::Swallow];
    const double Extension=FMath::SmoothStep(.14,.44,Torso.RotateVector(FVector::UpVector).X);
    for (int32 I=0;I<Sites.Num();++I)
    {
        const auto& S=Sites[I];
        const double Brace=FMath::Lerp(Left,Right,S.Side);
        const double Pull=.421+.85*Brace;
        const FQuat Turn=FQuat::FastLerp(FQuat::Identity,Torso,S.Blend).GetNormalized();
        auto& P=Points[I];
        // Share the blend between the displacement and its derivative.
        // A braced throat at contact has a different shape to the two
        // stretched slips under a high toss.
        const double Flex=.24+.98*Brace;
        const double Throat=Lift*(.41+.59*Extension);
        const FVector Form=FMath::Lerp(S.Compressed*Flex,S.Raise*Pull,Extension)+S.Peak*Throat;
        const FVector Slope=FMath::Lerp(S.CompressedSlope*Flex,S.Gradient*Pull,Extension)+S.Falloff*Throat;
        const double Rise=S.Swallow*Expression[Key::Swallow];
        P+=Turn.RotateVector(Form+FVector::UpVector*Rise);
        Normals[I]=(Normals[I]-Turn.RotateVector(Slope)*1.22).GetSafeNormal();
        Tangents[I]=FProcMeshTangent(Turn.RotateVector(S.RestTangent),S.Flip);

        // Shade against the moving collar in chest space, and against
        // the underside of the jaw in skull space. Both finalists wear
        // a crew neck with a 34 mm drop at the front.
        const FVector Local=Torso.UnrotateVector(P-Anchor);
        const double Clearance=Local.Z+FMath::Clamp(Local.X*.556,-.36,3.4);
        const double Collar=1.-FMath::SmoothStep(.22,3.29,Clearance);
        const double UnderChin=FMath::SmoothStep(-2.97,3.72,P.X)*
            (1.-FMath::SmoothStep(10.25,17.18,-P.Z));
        const double Occlusion=FMath::SmoothStep(.0,.11,S.Blend)*
            (.68*Collar+.463*UnderChin)+S.Gain*S.Recess*(.166+.263*Pull);
        Shade[I]=S.Visibility;
        Shade[I].Y+=(1.-Shade[I].Y)*FMath::Min(1.,Occlusion);
    }

    // Pure joint rotation gives the correct rigid normals at each end.
    // In the middle, mix in the actual deformed surface, including the
    // shear at the base of the throat. Keep the fitted microrelief.
    FMemory::Memzero(Areas.GetData(),sizeof(FVector)*Areas.Num());
    for (int32 J=0;J<Triangles.Num();J+=3)
    {
        const auto A=Triangles[J],B=Triangles[J+1],C=Triangles[J+2];
        const FVector Normal=FVector::CrossProduct(Points[C]-Points[A],Points[B]-Points[A]);
        Areas[Sites[A].Weld]+=Normal;
        Areas[Sites[B].Weld]+=Normal;
        Areas[Sites[C].Weld]+=Normal;
    }
    for (int32 I=0;I<Sites.Num();++I)
    {
        const auto& S=Sites[I];
        const FVector Area=Areas[S.Weld].GetSafeNormal();
        auto& N=Normals[I];
        const double Valid=FMath::SmoothStep(.01,.68,FVector::DotProduct(Area,N));
        N=FMath::Lerp(N,Area,.46*S.Gain*Valid).GetSafeNormal();
        if (Light) Light->Shade(Shade[I],Points[I],N);
        auto& U=Tangents[I].TangentX;
        U=(U-N*FVector::DotProduct(N,U)).GetSafeNormal();
    }
    Head->UpdateMeshSection(Section,Points,Normals,{},Shade,{},{},{},Tangents);
}
