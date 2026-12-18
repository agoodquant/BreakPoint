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
        double RestPitch=0.;
        TArray<FVector> Points,Direction;
        TArray<double> RestDepths;
        TArray<FVector2D> Coordinates;
    };
    struct FControl
    {
        int32 Index;
        FVector Rest,Blink,Effort,Normal;
        FVector Breath,Smile,Disappointment;
        double Neck,Lid,Brow;
    };
    Harbour::PlayerFocus Focus;
    FEye Eyes[2];
    FCourtLids Lids;
    int32 SkinSection=INDEX_NONE,HairSection=INDEX_NONE;
    bool Detailed=true;
    TArray<FVector> Skin,Normals;
    TArray<FControl> Controls;
    struct FBrowPoint {FVector Rest; double Weight;};
    TArray<FBrowPoint> BrowRoots;
    TArray<FVector> BrowVertices;
    void AttachHair(UProceduralMeshComponent* Head,int32 Section);
    // Keep the original index space for the facial controls and hair
    // roots. Only upload the small collar section in a wide shot.
    int32 NeckSection=INDEX_NONE;
    TArray<int32> NeckIndices;
    TArray<FVector> Nape,NapeNormals;
    void BindNeck(UProceduralMeshComponent* Head,TConstArrayView<float> Weights);
    void UpdateNeck(UProceduralMeshComponent* Head);
    void Bind(UProceduralMeshComponent* Head,int32 Face,int32 Left,int32 Right,
              TConstArrayView<float> NeckWeights);
    void Animate(UProceduralMeshComponent* Head,const Harbour::Pose& Pose,Harbour::Vec NeckAnchor,bool Close,bool Evening);
};

namespace HarbourFace
{
    FString PlayerDirectory();
    bool Create(UProceduralMeshComponent* Head,int32 Identity,UMaterialInterface* Paint,FHarbourExpression& Expression);
    void AddCap(UProceduralMeshComponent* Head,UMaterialInterface* Fabric,int32 Skin,int32 Identity);
}
