#pragma once

#include "CoreMinimal.h"

class ASkirmishController;
class ASkirmishGameMode;

// The -Sandbox* launch flags that act on a game once it has begun (agent tooling; see docs/development-workflow.md).
struct FSkirmishLaunchOptions
{
    static void Apply(ASkirmishGameMode& Mode);
    // Two-player matches: hands in the -SandboxTeam= Team, and with -SandboxNetAuto plays by itself and logs how it goes.
    // Each frame, on the machine of either player.
    static void TickNet(ASkirmishController& Player);
};
