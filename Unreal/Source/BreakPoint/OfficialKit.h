#pragma once

#include "CoreMinimal.h"

struct FVenueModel;

// The chair, line team and runners share a uniform. Measurements in
// centimetres follow VenueModel's local forward / lateral / up frame.
struct FOfficialKit
{
    static void Jersey(FVenueModel& Model,FVector Hip,double Lean,double Build,FLinearColor Dye);
    static void Waist(FVenueModel& Model,FVector Hip,FLinearColor Trouser);
    static void Leg(FVenueModel& Model,FVector Hip,FVector Knee,FVector Ankle,int32 Side,FLinearColor Trouser);
    static void Trainer(FVenueModel& Model,FVector Ankle,int32 Side,bool White);
};
