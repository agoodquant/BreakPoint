#pragma once
#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

// The colour visible to cameras is intentionally independent of sky
// capture lighting. Stepping between sessions never changes exposure.
class FStadiumSky
{
public:
    void Build(UProceduralMeshComponent* Surface);
    void Select(int32 Court,bool Night);

private:
    TWeakObjectPtr<UProceduralMeshComponent> Canopy;
    TWeakObjectPtr<UMaterialInstanceDynamic> Horizon,Glass,Cloth;
    int32 Active=INDEX_NONE;
    bool Evening=false;
};
