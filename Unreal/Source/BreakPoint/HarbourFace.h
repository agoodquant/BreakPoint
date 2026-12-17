#pragma once
#include "CoreMinimal.h"
#include "PlayerFocus.h"
#include "CourtLids.h"

class UProceduralMeshComponent;
class UMaterialInterface;

struct FHarbourExpression
{
    struct FEye
    {
        int32 Section=INDEX_NONE;
        float Offset=0.f;
        TArray<FVector> Points,Direction;
        TArray<double> RestDepths;
        TArray<FVector2D> Coordinates;
    };
    struct FControl
    {
        int32 Index;
        FVector Rest,Blink,Effort,Normal;
        FVector Breath,Smile,Disappointment;
        double Neck,Lid;
    };
    Harbour::PlayerFocus Focus;
    FEye Eyes[2];
    FCourtLids Lids;
    int32 SkinSection=INDEX_NONE,HairSection=INDEX_NONE;
    bool Detailed=true;
    TArray<FVector> Skin,Normals;
    TArray<FControl> Controls;
    void Bind(UProceduralMeshComponent* Head,int32 Face,int32 Left,int32 Right,
              TConstArrayView<float> NeckWeights);
    void Animate(UProceduralMeshComponent* Head,const Harbour::Pose& Pose,Harbour::Vec NeckAnchor,bool Close,bool Evening);
};

namespace HarbourFace
{
    FString PlayerDirectory();
    bool Create(UProceduralMeshComponent* Head,int32 Identity,UMaterialInterface* Paint,FHarbourExpression& Expression);
    void AddCap(UProceduralMeshComponent* Head,UMaterialInterface* Fabric);
}
