#pragma once
#include "CoreMinimal.h"
#include "FaceSample.h"
#include "CourtLids.h"
#include "CourtBrows.h"
#include "FinalistRig.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class FHarbourNeck;
struct FHarbourFaceLight;

struct FHarbourExpression
{
    struct FEye
    {
        int32 Section=INDEX_NONE;
        float Offset=0.f;
        double RestPitch=0.;
        TArray<FVector> Points,Direction,OpticalNormals;
        TArray<double> RestDepths;
        TArray<FVector2D> Coordinates;
        TArray<FColor> Rim;
    };
    struct FControl
    {
        int32 Index;
        FVector Rest,Blink,Effort,Normal;
        FVector Breath,Smile,Disappointment;
        double Neck,ThroatTravel,Lid,Brow,Soft;
        FVector Falloff;
    };
    Harbour::PlayerFocus Focus;
    Harbour::FaceSample Sample;
    FEye Eyes[2];
    FCourtLids Lids;
    FFinalistRig Rig;
    int32 SkinSection=INDEX_NONE,HairSection=INDEX_NONE;
    bool Detailed=true;
    TArray<FVector> Skin,Normals;
    TArray<FControl> Controls;
    TArray<int32> NeckControls;
    FCourtBrows Brows;
    struct FBrowPoint {FVector Rest; double Weight;};
    TArray<FBrowPoint> BrowRoots;
    TArray<FVector> BrowVertices;
    void EyesAt(UProceduralMeshComponent* Head,float Blink,bool Evening);
    void AttachHair(UProceduralMeshComponent* Head,int32 Section);
    // Each patch takes whole triangles with their original UVs and
    // pigment. The rig and hair roots retain the original index space.
    struct FSkinPatch
    {
        int32 Section=INDEX_NONE;
        TArray<int32> Indices;
        TArray<FVector> Points,Directions;
        TArray<FVector2D> Visibility,Shade;
        void Bind(UProceduralMeshComponent* Head,int32 Source,TConstArrayView<float> Weights,bool RotateNormals,
                  FFinalistRig* LightRig=nullptr);
        void Gather(TConstArrayView<FVector> Skin,TConstArrayView<FVector> Normals);
        void Update(UProceduralMeshComponent* Head,TConstArrayView<FVector> Skin,TConstArrayView<FVector> Normals,
                    const FHarbourFaceLight* Light=nullptr);
    };
    FSkinPatch Collar,Features;
    TSharedPtr<FHarbourNeck> Neckline;
    void FinishSkin(UProceduralMeshComponent* Head);
    void Bind(UProceduralMeshComponent* Head,int32 Face,int32 Left,int32 Right,
              TConstArrayView<float> NeckWeights);
    void Animate(UProceduralMeshComponent* Head,const Harbour::Pose& Pose,Harbour::Vec NeckAnchor,bool Close,bool Evening);
};

namespace HarbourFace
{
    FString PlayerDirectory();
    bool Create(UProceduralMeshComponent* Head,int32 Identity,UMaterialInterface* Paint,FHarbourExpression& Expression);
    void AddCap(UProceduralMeshComponent* Head,UMaterialInterface* Fabric,
                const FHarbourExpression& Face,int32 Identity);
}
