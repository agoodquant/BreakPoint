#include "HarbourGameMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "ProceduralMeshComponent.h"

void AHarbourGameMode::ExposeCourt(EKeyLight Mode)
{
    if (KeyLight==Mode) return;
    KeyLight=Mode;
    const bool Tight=Mode==EKeyLight::ClayFill || Mode==EKeyLight::ClayShadows;
    // Keep the sun's actual elevation and the roof shadow on the clock.
    // Restore the wide exposure on the first frame back at the baseline.
    Sun->SetLightSourceAngle(bNight ? 2.3f : Tight ? 2.16f : bClaySun ? 3.34f : .74f);
    Sun->SetShadowAmount(Tight ? .905f : bClaySun ? .76f : 1.f);
    Sky->SetIntensity(bNight ? 1.54f : Tight ? 1.895f : bClaySun ? 2.38f : 1.64f);
    if (!PortraitLight) return;
    // Limit this bounce to the players. A moving pool of light on the
    // ground, lettering or spectators would follow every split step.
    PortraitLight->SetLightingChannels(!Tight,Tight,false);
    PortraitLight->SetOuterConeAngle(Tight ? 36.f : Mode==EKeyLight::Pair ? 51.f : 26.f);
    PortraitLight->SetInnerConeAngle(Tight ? 19.f : 11.f);
    PortraitLight->SetCastShadows(Mode==EKeyLight::ClayShadows);
    PortraitLight->SetSourceRadius(Tight ? 16.f : 0.f);
    PortraitLight->SetSoftSourceRadius(Tight ? 8.f : 0.f);
    PortraitLight->SetShadowBias(.41f);
    PortraitLight->SetShadowSlopeBias(.38f);
}

void AHarbourGameMode::BounceLight(int32 Subject)
{
    // Both ends see the open sideline on the same side of the stadium.
    // Aim over the sternum so the returning arm can shade the chin.
    const bool Shadow=KeyLight==EKeyLight::ClayShadows;
    const FVector Centre=Heads[Subject]->GetComponentLocation()-FVector(0.,0.,22.);
    const FVector Offset=Subject==0 ? FVector(128.,-164.,Shadow ? 95. : 48.) :
                                       FVector(-148.,-151.,Shadow ? 119. : 59.);
    PortraitLight->SetWorldLocationAndRotation(Centre+Offset,(-Offset).Rotation());
    PortraitLight->SetIntensity(Shadow ? (Subject ? 1.98f : 2.38f) : 1.27f);
}
