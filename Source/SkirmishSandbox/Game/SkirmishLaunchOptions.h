#pragma once

#include "CoreMinimal.h"

class ASkirmishGameMode;

// The -Sandbox* launch flags that act on a game once it has begun (agent tooling; see docs/development-workflow.md).
struct FSkirmishLaunchOptions
{
    static void Apply(ASkirmishGameMode& Mode);
};
