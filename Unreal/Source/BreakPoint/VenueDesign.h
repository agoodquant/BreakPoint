#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;

// Layers share the seating bowl and the playable court. The three individual
// surrounds are one draw each. The inactive ones stay hidden until selected.
struct FVenueDesign
{
    struct FPaintSlot
    {
        int32 Part;
        FLinearColor Tints[3];
    };
    TArray<FPaintSlot> Slots;
    int32 Surrounds[3]={INDEX_NONE,INDEX_NONE,INDEX_NONE};
    void Bind(int32 Part,const FLinearColor& Tint);
    void Build(UProceduralMeshComponent* Arena);
    void Select(UProceduralMeshComponent* Arena,int32 Surface);
    bool Complete() const;
    static const TCHAR* Name(int32 Surface);
};
