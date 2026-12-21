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
        // Keep the signed angle. As the shoulders rotate, the root of
        // a muscle can travel past the resting midline of the throat.
        const Harbour::NeckMuscle Band(FMath::Atan2(Out.Y,Out.X),Depth);
        const double Gain=FMath::SmoothStep(0.,.19,W)*(1.-FMath::SmoothStep(15.5,18.22,Depth));

        // The centre of the throat stays on the midline as the two
        // sides pull differently. Blend across the seam below the jaw.
        const double U=Angle/.204,D=(Depth-13.71)/1.19;
        const double Height=.173*Gain*FMath::Exp(-U*U-D*D);
        const FVector Peak=Out*Height;
        const FVector Falloff=(Across*(U/(Radius*.204))-FVector::UpVector*(D/1.19))*(-2.*Height);
        const double Recess=.113*FMath::Exp(-FMath::Square(U)-FMath::Square((Depth-15.09)/.938));
        const FVector Around(-Out.Y,Out.X,0.);
        Sites.Add({Band,Out,Around/Radius,Peak,Falloff,V.Tangent.TangentX,V.UV1,W,Gain,Recess,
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

FQuat FHarbourNeck::SkinRotation(const FQuat& Torso)
{
    // The collar anchors the centre of the neck. Carry most of its
    // tilt but let the skin slide around it as the shoulders turn.
    // Applying the full twist also folds the skin under the jaw.
    FQuat Swing,Twist;
    Torso.ToSwingTwist(FVector::UpVector,Swing,Twist);
    return FQuat::FastLerp(FQuat::Identity,Swing,.74).GetNormalized()*
           FQuat::FastLerp(FQuat::Identity,Twist,.375).GetNormalized();
}

void FHarbourNeck::Present(UProceduralMeshComponent* Head,int32 Section,TArray<FVector>& Points,
                           TArray<FVector>& Normals,const FQuat& Torso,const FQuat& Bend,const FVector& Anchor,
                           const Harbour::StrokeExpression& Expression,const FHarbourFaceLight* Light)
{
    using Key=Harbour::FaceAction;
    if (Light) Settle(Points);
    const double Left=Expression[Key::BraceL],Right=Expression[Key::BraceR];
    // Only pass on the part of shoulder rotation the skin did not
    // already carry. The upper attachments stay with the head.
    const FQuat Slip=Bend.Inverse()*Torso;
    const double Roll=Slip.GetTwistAngle(FVector::UpVector);
    const double Lift=.79+.31*Expression[Key::Clench]+.21*Expression[Key::Swallow];
    const double Extension=FMath::SmoothStep(.14,.44,Torso.RotateVector(FVector::UpVector).X);
    for (int32 I=0;I<Sites.Num();++I)
    {
        const auto& S=Sites[I];
        const FQuat Turn=FQuat::FastLerp(FQuat::Identity,Bend,S.Blend).GetNormalized();
        auto& P=Points[I];
        const auto Band=S.Band.Sample(Roll,Extension,Left,Right);
        const double Throat=Lift*(.41+.59*Extension);
        const FVector Form=S.Out*(S.Gain*Band.Height)+S.Peak*Throat;
        const FVector Slope=(S.Across*Band.Across+FVector::UpVector*Band.Up)*S.Gain+S.Falloff*Throat;
        const double Rise=S.Swallow*Expression[Key::Swallow];
        P+=Turn.RotateVector(Form+FVector::UpVector*Rise);
        Normals[I]=(Normals[I]-Turn.RotateVector(Slope)*1.08).GetSafeNormal();
        Tangents[I]=FProcMeshTangent(Turn.RotateVector(S.RestTangent),S.Flip);

        // Shade against the moving collar in chest space, and against
        // the underside of the jaw in skull space. Both finalists wear
        // a crew neck with a 34 mm drop at the front.
        const FVector Local=Torso.UnrotateVector(P-Anchor);
        const double Clearance=Harbour::NeckExtension::AboveBinding(Local.X,Local.Z);
        const double Collar=1.-FMath::SmoothStep(.22,3.29,Clearance);
        const double UnderChin=FMath::SmoothStep(-2.97,3.72,P.X)*
            (1.-FMath::SmoothStep(10.25,17.18,-P.Z));
        const double Occlusion=FMath::SmoothStep(.0,.11,S.Blend)*
            (.68*Collar+.463*UnderChin)+S.Gain*(S.Recess+Band.Recess);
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
