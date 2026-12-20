#pragma once
#include "Engine/Scene.h"

namespace BroadcastLook
{
// Control the blur on the far stands in image space. A fixed f-stop
// changes the apparent focus dramatically when switching from the
// wide toss to a waist-height replay. With a thin lens, a point at
// infinity projects a disc of diameter f*f / (N*(distance-f)).
// Stop down as the camera orbits two players at different depths.
inline void SubjectLens(FPostProcessSettings& FX,float Fov,double Distance,double Spread,bool Study)
{
    constexpr double Sensor=96.;
    const double Focus=FMath::Max(50.,Distance)*10.;
    const double Focal=Sensor/(2.*FMath::Tan(FMath::DegreesToRadians(FMath::Max(8.f,Fov)*.5)));
    const double FarDisc=Sensor*(Study?.0084:.0076)/(1.+.0054*Spread);
    const double Stop=Focal*Focal/(FarDisc*FMath::Max(Focus-Focal,5.));
    FX.DepthOfFieldSensorWidth=float(Sensor);
    FX.DepthOfFieldFstop=float(FMath::Clamp(Stop,1.31,16.));
    FX.DepthOfFieldFocalDistance=float(Distance);
}

// Keep a shared neutral point across lenses. The highlight roll-off retains
// folds in white kits, with a lighter toe in the seats under the pavilion.
inline void Develop(FPostProcessSettings& FX,bool Night,bool Close,bool Lobby)
{
    FX.bOverride_ColorSaturation=true;
    FX.ColorSaturation=Night ? FVector4(.975,.946,.914,.967) : FVector4(.942,.94,.925,.953);
    FX.bOverride_ColorSaturationShadows=true;
    FX.ColorSaturationShadows=FVector4(1.,1.,1.,Night?.882:.92);
    FX.bOverride_ColorGainMidtones=true;
    FX.ColorGainMidtones=Night ? FVector4(1.054,1.016,.967,1.) : FVector4(.997,1.011,1.023,.993);
    FX.bOverride_ColorGainHighlights=true;
    FX.ColorGainHighlights=FVector4(1.,1.,1.,Night?.937:.894);
    FX.bOverride_ColorGammaShadows=true;
    FX.ColorGammaShadows=Night ? FVector4(1.011,1.003,.994,1.035) : FVector4(.995,1.,1.008,1.036);
    FX.bOverride_FilmSlope=true;
    FX.FilmSlope=Night?.831f:.847f;
    FX.bOverride_FilmToe=true;
    FX.FilmToe=Night?.522f:.526f;
    FX.bOverride_VignetteIntensity=true;
    FX.VignetteIntensity=Lobby?.36f:Close?.219f:.158f;
    FX.bOverride_BloomIntensity=true;
    FX.BloomIntensity=Night?.292f:.109f;
    FX.bOverride_BloomThreshold=true;
    FX.BloomThreshold=Night?1.06f:1.83f;

    // AO uses a world-space radius in centimetres. Keep details local to
    // joints, seams and seat edges instead of darkening a whole close-up.
    FX.bOverride_AmbientOcclusionRadiusInWS=true;
    FX.AmbientOcclusionRadiusInWS=true;
    FX.bOverride_AmbientOcclusionRadius=true;
    FX.AmbientOcclusionRadius=Close?10.5f:31.f;
    FX.bOverride_AmbientOcclusionIntensity=true;
    FX.AmbientOcclusionIntensity=Close?.83f:1.04f;
    FX.bOverride_AmbientOcclusionPower=true;
    FX.AmbientOcclusionPower=Close?1.44f:1.66f;
}

// Afternoon at Solana. Hold a common white point across the sun and
// the roof shadow. A short toe protects texture in the shaded clay.
inline void Afternoon(FPostProcessSettings& FX,bool Close,bool Lobby,bool SideLight=false)
{
    FX.ColorSaturation=FVector4(.99,1.,1.,.955);
    FX.FilmSlope=SideLight ? .862f : .846f;
    FX.FilmToe=.50f;
    FX.ColorGainMidtones=FVector4(1.,1.,1.,Close ? .978 : .95);
    // Retain the cooler sky fill on red clay in the stand's shadow.
    FX.ColorGammaShadows=SideLight ? FVector4(.999,1.022,1.036,1.058) : FVector4(1.006,1.035,1.039,1.073);
    if (!Close && !Lobby) FX.VignetteIntensity=.085f;
}

// Focus between the baselines. Defocus only starts to read on the
// back wall and upper rows, with enough depth for a short approach.
inline void MainStand(FPostProcessSettings& FX,float Fov)
{
    FX.bOverride_DepthOfFieldSensorWidth=true;
    FX.DepthOfFieldSensorWidth=148.f;
    FX.DepthOfFieldFocalDistance=3390.f;
    FX.DepthOfFieldFstop=FMath::Max(2.25f,3.17f*35.153f/Fov);
}
}
