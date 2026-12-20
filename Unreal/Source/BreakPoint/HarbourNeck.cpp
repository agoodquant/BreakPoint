#include "HarbourNeck.h"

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
        const double Arc=Angle-(1.76-.107*(Depth-5.5));
        const double Gain=FMath::SmoothStep(.0,.195,W)*(1.-FMath::SmoothStep(15.27,18.16,Depth));
        // The oblique muscle broadens at mid-neck and narrows where
        // it meets the shirt. Its neighbouring hollow catches less sky.
        const double U=Arc/.232,H=(Arc-.312)/.205;
        const double Valley=FMath::Exp(-H*H);
        const double Ridge=.152*FMath::Exp(-U*U);
        const double Hollow=-.064*Valley;
        const double Slope=-2.*(Ridge*U/.232+Hollow*H/.205);
        const FVector Delta=Out*(Gain*(Ridge+Hollow));
        const FVector Gradient=(Across/Radius-FVector::UpVector*.107)*(Gain*Slope);
        Sites.Add({Delta,Gradient,V.Tangent.TangentX,V.UV1,W,Gain,Valley,Weld,P.Y>0.,V.Tangent.bFlipTangentY});
    }
    Areas.SetNumZeroed(Welds.Num());
}

void FHarbourNeck::Present(UProceduralMeshComponent* Head,int32 Section,TArray<FVector>& Points,
                           TArray<FVector>& Normals,const FQuat& Torso,const FVector& Anchor,
                           const Harbour::StrokeExpression& Expression)
{
    using Key=Harbour::FaceAction;
    const double Tension[]={Expression[Key::BraceL],Expression[Key::BraceR]};
    for (int32 I=0;I<Sites.Num();++I)
    {
        const auto& S=Sites[I];
        const double Pull=Tension[int(S.Right)];
        const FQuat Turn=FQuat::FastLerp(FQuat::Identity,Torso,S.Blend).GetNormalized();
        auto& P=Points[I];
        P+=Turn.RotateVector(S.Raise)*Pull;
        Normals[I]=(Normals[I]-Turn.RotateVector(S.Gradient)*Pull).GetSafeNormal();
        Tangents[I]=FProcMeshTangent(Turn.RotateVector(S.RestTangent),S.Flip);

        // Shade against the moving collar in chest space, and against
        // the underside of the jaw in skull space. Both finalists wear
        // a crew neck with a 34 mm drop at the front.
        const FVector Local=Torso.UnrotateVector(P-Anchor);
        const double Clearance=Local.Z+FMath::Clamp(Local.X*.556,-.36,3.4);
        const double Collar=1.-FMath::SmoothStep(.07,2.97,Clearance);
        const double UnderChin=FMath::SmoothStep(-2.42,4.01,P.X)*
            (1.-FMath::SmoothStep(9.63,14.88,-P.Z));
        const double Occlusion=FMath::SmoothStep(.0,.11,S.Blend)*
            (.318*Collar+.216*UnderChin)+S.Gain*S.Valley*(.051+.141*Pull);
        Shade[I]=S.Visibility;
        Shade[I].Y+=(1.-Shade[I].Y)*Occlusion;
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
        auto& U=Tangents[I].TangentX;
        U=(U-N*FVector::DotProduct(N,U)).GetSafeNormal();
    }
    Head->UpdateMeshSection(Section,Points,Normals,{},Shade,{},{},{},Tangents);
}
