#pragma once
#include "CoreMinimal.h"

class UMaterialInterface;
class USceneComponent;
class UInstancedStaticMeshComponent;

// Small reusable pieces of stadium furniture and seated people. Positions are
// centimetres in the venue, +X towards the playing surface and +Z upright.
struct FVenueModel
{
    struct FVertex
    {
        FVector Position,Normal;
        FLinearColor Shade;
        FVector Action{};
        FVector2D Pivot{};
        FVector2D Detail{};
        float Palm{};
    };
    TArray<FVertex> Points;
    TArray<int32> Triangles;
    struct FLayer
    {
        double Z,Depth,Width,X=0.,Y=0.;
        float Occlusion=1.f;
    };
    float Motion=0.f;
    double Seat=0.;
    int32 Point(FVector P,FVector N,FLinearColor Tint);
    void Link(int32 A,int32 B,int32 Sides);
    void Form(FVector Center,FLinearColor Color,int32 Sides,std::initializer_list<FLayer> Layers);
    void Ellipse(FVector Center,FVector Scale,FLinearColor Color,int32 Sides=8);
    void Limb(FVector A,FVector B,double First,double Last,FLinearColor Color,int32 Sides=7);
    struct FBand
    {
        double Distance,Radius,Depth;
        float Light=1.f;
    };
    void Contour(FVector Start,FVector End,FVector Across,FLinearColor Shade,int32 Segments,
                 std::initializer_list<FBand> Bands);
    void Box(FVector Center,FVector Size,FLinearColor Color);
    UInstancedStaticMeshComponent* Place(USceneComponent* Parent,UMaterialInterface* Material,
                                         const TArray<FTransform>& Transforms,bool Shadows=false) const;
};
