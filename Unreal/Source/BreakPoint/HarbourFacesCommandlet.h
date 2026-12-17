#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "HarbourFacesCommandlet.generated.h"

// Local authoring step. The match never needs Creator or a network connection.
UCLASS()
class UHarbourFacesCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UHarbourFacesCommandlet();
    int32 Main(const FString& Params) override;
};
