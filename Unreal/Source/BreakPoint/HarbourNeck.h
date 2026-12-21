#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "StrokeExpression.h"
#include "FaceLight.h"
#include "NeckMuscle.h"

// Procedural meshes are forward, right, up in centimetres.
struct FHarbourFaceLight
{
    Harbour::FaceLight Body;
    explicit FHarbourFaceLight(const Harbour::Pose& Pose) : Body(Pose) {}
    void Shade(FVector2D& Visibility,const FVector& P,const FVector& Normal) const
    {
        const float Blocked=Body.Cover({float(P.Y*.01),float(P.Z*.01),float(P.X*.01)},
                                       {float(Normal.Y),float(Normal.Z),float(Normal.X)});
        Visibility.Y+=(1.-Visibility.Y)*Blocked;
    }
};

// The throat shares the head's local centimetres. The torso turns under
// it and the two ends of the muscle have very different attachments.
class FHarbourNeck
{
    struct FSite
    {
        Harbour::NeckMuscle Band;
        FVector Out,Across,Peak,Falloff,RestTangent;
        FVector2D Visibility;
        double Blend,Gain,Recess,Relax,Swallow;
        int32 Weld;
        bool Flip;
    };
    struct FEdge {int32 A,B;double Weight;};
    TArray<FEdge> Links;
    void Settle(TArray<FVector>& Points);
    TArray<FSite> Sites;
    TArray<FVector> Areas;
    TArray<FVector2D> Shade;
    TArray<FProcMeshTangent> Tangents;
    TArray<uint32> Triangles;

public:
    FHarbourNeck(const FProcMeshSection& Section,TConstArrayView<int32> Indices,TConstArrayView<float> Weights);
    static FQuat SkinRotation(const FQuat& Torso);
    void Present(UProceduralMeshComponent* Head,int32 Section,TArray<FVector>& Points,TArray<FVector>& Normals,
                 const FQuat& Torso,const FQuat& Bend,const FVector& Anchor,
                 const Harbour::StrokeExpression& Expression,
                 const FHarbourFaceLight* Light);
};
