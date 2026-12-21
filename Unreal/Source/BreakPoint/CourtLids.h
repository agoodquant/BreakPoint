#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;
struct FProcMeshSection;

// Each fitted head has different eye openings. Locate the two margins in
// texture space, then measure and animate in the athlete's own centimetres.
struct FCourtLids
{
    struct Edge
    {
        TArray<int32> Indices;
        FVector Sample(double Y,TConstArrayView<FVector> Positions) const;
    };
    struct Socket {Edge Upper,Lower;};
    struct Root
    {
        int32 A,B;
        double Fraction,Side,Size,Slant,Curl,Width;
        bool Top;
        struct Knot {FVector Point,Width,Normal;};
        Knot Knots[4]{};
        void Shape();
    };
    Socket Eyes[2];
    TArray<Root> Roots;
    TArray<FVector> Points,Normals;
    int32 Section=INDEX_NONE;

    struct FFold {int32 Index; FVector Shift;};
    TArray<FFold> Folds;

    void Bind(UProceduralMeshComponent* Head,int32 Face,bool Fitted);
    void FitNormals(const FProcMeshSection& Surface,const TArray<FVector>& Rest);
    void Light(TArray<FVector>& SkinNormals,float Blink) const;
    FVector CloseAt(const FVector& Rest,TConstArrayView<FVector> Skin) const;
    void Pose(TConstArrayView<FVector> Skin,double Closure);
    void Update(UProceduralMeshComponent* Head,TConstArrayView<FVector> Skin,double Closure);
};
