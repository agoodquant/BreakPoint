#pragma once
#include "CoreMinimal.h"

struct FProcMeshSection;

// The brow compresses over several skin triangles. Fit a strand to that
// changing surface while keeping its root planted and its length constant.
struct FCourtBrows
{
    struct FKnot
    {
        int32 A,B,C;
        FVector Weights,Offset,Normal,HalfWidth;
        double Length;
        FVector Target(TConstArrayView<FVector> Skin) const
        {
            return Skin[A]*Weights.X+Skin[B]*Weights.Y+Skin[C]*Weights.Z+Offset;
        }
    };
    TArray<FKnot> Knots;
    bool Bind(FProcMeshSection& Surface,const FProcMeshSection& Hair,TConstArrayView<FVector> Skin);
    void Pose(TConstArrayView<FVector> Skin,TArrayView<FVector> Points) const;
};
