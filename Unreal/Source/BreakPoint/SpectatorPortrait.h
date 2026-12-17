#pragma once
#include "CoreMinimal.h"

struct FVenueModel;
struct FStandFace;

// Three mesh resolutions share the same facial landmarks and texture space.
// Trim and haircut vary per seating group, clothing and motion per seat.
struct FSpectatorPortrait
{
    FVector Head;
    FLinearColor Skin,Hair,Trim;
    double Build=1.;
    int32 Style=0;
    bool Cap=false,Shades=false,LongHair=false;
    const FStandFace* Fitted=nullptr;
    enum class EDetail { Balcony, LowerTier, Official };
    void Append(FVenueModel& Model,EDetail Level) const;
private:
    void Features(FVenueModel& Model,EDetail Level) const;
    void Coiffure(FVenueModel& Model,EDetail Level) const;
    void Accessories(FVenueModel& Model,EDetail Level) const;
};
