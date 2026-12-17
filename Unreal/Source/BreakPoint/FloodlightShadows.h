#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;
namespace Harbour {struct Pose;}

struct FFloodlightShadows
{
    // These are the four actual lamp banks in the scene, in centimetres.
    static FVector Mount(int32 I)
    {
        return FVector((I&2)?1080.:-1080.,(I&1)?1250.:-1250.,1260.);
    }
    void Capture(int32 End,const FTransform& World,const Harbour::Pose& Pose);
    void Render(UProceduralMeshComponent* Floor,bool Night);

private:
    FVector Bones[2][18]{};
    TArray<FVector> Points;
    TArray<int32> Faces;
    TArray<FVector2D> Plane,Start,Finish,Optics;
    bool Visible=false;
};
