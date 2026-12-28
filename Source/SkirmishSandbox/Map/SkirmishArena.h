#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkirmishArena.generated.h"

// The enclosed 40 x 40 m arena: floor, four walls and lighting. Built from components so it is
// visible in the editor viewport when placed in a level, and spawned at runtime if a level has none.
UCLASS()
class SKIRMISHSANDBOX_API ASkirmishArena : public AActor
{
    GENERATED_BODY()

public:
    // Side length of the square arena floor, in meters.
    static constexpr float ArenaSizeMeters = 40.f;

    ASkirmishArena();
};
