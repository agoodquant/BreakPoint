#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraComponent.h"
#include "MatchCamera.generated.h"

// APlayerCameraManager reads an ACameraActor's component directly.
// Use a view target whose CalcCamera can apply the stand's near plane
// without changing the global clip distance for other cameras or worlds.
UCLASS(Transient,NotPlaceable)
class BREAKPOINT_API AMatchCamera : public AActor
{
    GENERATED_BODY()
public:
    AMatchCamera()
    {
        Lens=CreateDefaultSubobject<UCameraComponent>(TEXT("MatchLens"));
        SetRootComponent(Lens);
    }

    float NearPlaneCm=-1.f;
    float Rise=0.f;
    UCameraComponent* GetCameraComponent() const {return Lens;}
    void CalcCamera(float DeltaTime,FMinimalViewInfo& Out) override
    {
        Lens->GetCameraView(DeltaTime,Out);
        Out.PerspectiveNearClipPlane=NearPlaneCm;
        Out.OffCenterProjectionOffset.Y=Rise;
    }
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
};
