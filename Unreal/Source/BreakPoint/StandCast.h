#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FVenueModel;

// Short-lived during stadium construction. The instanced mesh owns the final
// vertex buffers. Neither the source file nor these arrays survive a match load.
struct FStandFace
{
    struct FSample
    {
        float X,Y,Z,NX,NY,NZ,U,V,Roots;
    };
    struct FResolution
    {
        TArray<FSample> Samples;
        TArray<int32> Indices;
        bool Read(FArchive& File);
    };
    struct FLock
    {
        int16 Knots[4][3];
        FVector Point(int32 I) const
        {
            return FVector(Knots[I][0],Knots[I][1],Knots[I][2])/(I ? 512. : 16384.);
        }
    };
    struct FGuides
    {
        TArray<FLock> Locks;
        bool Read(FArchive& File);
        void Add(FVenueModel& Model,FVector Origin,double Width,FLinearColor Hair,
                 bool Cap,bool Brow) const;
    };
    FResolution Lower,Official,Balcony;
    FGuides Haircut,Brows;
    UMaterialInstanceDynamic* Fabric=nullptr;
    bool Fit(int32 Index,UMaterialInterface* Base,UObject* Outer);
    void Append(FVenueModel& Model,FVector Center,bool Near,double Width,FLinearColor Hair,bool Cap,bool Upper) const;
    static constexpr int32 Count=16;
};
