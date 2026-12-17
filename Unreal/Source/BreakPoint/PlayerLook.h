#pragma once
#include "CoreMinimal.h"
#include "Roster.h"

class UProceduralMeshComponent;
class UMaterialInterface;

namespace PlayerLook
{
    inline FLinearColor Color(uint32 Code)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(Code>>16),uint8(Code>>8),uint8(Code)));
    }
    // Local reference swatches sampled on the cheeks of each fitted face.
    // The arm atlas is shared, so apply a correction in linear light.
    inline FLinearColor FaceTint(int32 Id)
    {
        constexpr float Light[]={1.83f,1.69f,1.21f,1.26f,1.22f,1.42f,
                                 1.08f,1.91f,1.89f,1.42f,1.1f,1.79f};
        const float L=Light[FMath::Clamp(Id,0,Harbour::TourSize-1)];
        return FLinearColor(L,L*.97f,L*.937f);
    }
    inline constexpr int32 BlendSource[]={4,8,10,4,10,0,9,8,1,5,2,9};
    inline constexpr float BlendAmount[]={.09f,.15f,.55f,.74f,.18f,.51f,.13f,.31f,.11f,.14f,.06f,.13f};
    inline FLinearColor BodyTint(int32 Id)
    {
        constexpr uint32 Swatch[]={0x6c412e,0x633a2b,0x9f6a5a,0xa36852,0xa66c57,0x7d4e40,
                                   0xb47359,0x49271b,0x4f2a1b,0x7e4d38,0xb0765e,0x613626};
        const int32 I=FMath::Clamp(Id,0,Harbour::TourSize-1);
        return (Color(Swatch[I])*(1-BlendAmount[I])+Color(Swatch[BlendSource[I]])*BlendAmount[I])*
               FLinearColor(4.64f,5.1f,6.45f)*FaceTint(Id);
    }
    int32 Strands(UProceduralMeshComponent* Head,int32 Skin,int32 Identity);
    int32 Groom(UProceduralMeshComponent* Head,int32 Skin,int32 Identity,UMaterialInterface* Fabric);
}
