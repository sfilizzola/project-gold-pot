#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandboxArena.generated.h"

// The enclosed 40 x 40 m arena: floor, four walls and lighting. Built from components so it is
// visible in the editor viewport when placed in a level, and spawned at runtime if a level has none.
UCLASS()
class SKIRMISHSANDBOX_API ASandboxArena : public AActor
{
    GENERATED_BODY()

public:
    ASandboxArena();
};
