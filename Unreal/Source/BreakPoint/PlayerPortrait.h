#pragma once
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace PlayerPortrait
{
// A softly lit photographic background behind the lineup portraits.
// Reuse the unlit vertex-colour material with full opacity. The same
// plate is used by the portrait baker and the interactive player cards.
inline void Build(UProceduralMeshComponent* Plate,UMaterialInterface* Tint)
{
    Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Plate->SetCastShadow(false);
    Plate->SetCanEverAffectNavigation(false);
    Plate->SetVisibility(false);
    if (!Tint) return;
    Plate->SetTranslucentSortPriority(-20);
    TArray<FVector> Pixels;
    TArray<FVector> Normals;
    TArray<int32> Indices;
    TArray<FColor> Colors;
    constexpr int32 Width=65,Height=37;
    for (int32 J=0;J<Height;++J)
    for (int32 I=0;I<Width;++I)
    {
        const float Y=(I-32)*12.f;
        const float Z=(J-18)*12.f;
        Pixels.Add(FVector(0.,Y,Z));
        Normals.Add(FVector::ForwardVector);
        const float L=(Y-21.f+.34f*Z)/99.f;
        const float H=(Z-5.f)/79.f;
        const float Light=FMath::Exp(-L*L-H*H);
        const float Falloff=FMath::Exp(-FMath::Square((Z+18.f)/136.f));
        Colors.Add(FColor(2+FMath::RoundToInt(8.f*Light),
                         4+FMath::RoundToInt(14.f*Light+2.f*Falloff),
                         8+FMath::RoundToInt(18.f*Light+5.f*Falloff)));
        if (I>0 && J>0)
        {
            const int32 K=I+Width*J;
            Indices.Append({K-Width-1,K-1,K,K-Width-1,K,K-Width});
        }
    }
    Plate->CreateMeshSection(0,Pixels,Indices,Normals,{},Colors,{},false);
    Plate->SetMaterial(0,Tint);
}

inline void Set(UProceduralMeshComponent* Plate,bool Shown,const FVector& Head,double Side)
{
    if (!Plate) return;
    Plate->SetVisibility(Shown);
    if (Shown)
    {
        const auto Behind=Head+FVector(-127.*Side,71.*Side,0.);
        Plate->SetWorldLocationAndRotation(Behind,FRotator(0.,Side>0?0.:180.,0.));
    }
}
}
