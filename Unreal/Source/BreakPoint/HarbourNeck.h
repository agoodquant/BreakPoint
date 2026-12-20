#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "StrokeExpression.h"

// The throat shares the head's local centimetres. The torso turns under
// it and the two ends of the muscle have very different attachments.
class FHarbourNeck
{
    struct FSite
    {
        FVector Raise,Gradient,RestTangent;
        FVector2D Visibility;
        double Blend,Gain,Valley;
        int32 Weld;
        bool Right,Flip;
    };
    TArray<FSite> Sites;
    TArray<FVector> Areas;
    TArray<FVector2D> Shade;
    TArray<FProcMeshTangent> Tangents;
    TArray<uint32> Triangles;

public:
    FHarbourNeck(const FProcMeshSection& Section,TConstArrayView<int32> Indices,TConstArrayView<float> Weights);
    void Present(UProceduralMeshComponent* Head,int32 Section,TArray<FVector>& Points,TArray<FVector>& Normals,
                 const FQuat& Torso,const FVector& Anchor,const Harbour::StrokeExpression& Expression);
};
