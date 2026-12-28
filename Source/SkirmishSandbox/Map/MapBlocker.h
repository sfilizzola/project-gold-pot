#pragma once

#include "CoreMinimal.h"
#include "Map/MapPlan.h"
#include "UObject/Interface.h"
#include "MapBlocker.generated.h"

UINTERFACE()
class UMapBlocker : public UInterface
{
    GENERATED_BODY()
};

// A body the generated map routes others round.
class IMapBlocker
{
    GENERATED_BODY()

public:
    // Unset while it is not in ForSide's way.
    virtual TOptional<FMapFootprint> MapBlock(int32 ForSide) const = 0;
};
