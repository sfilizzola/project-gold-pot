#pragma once

#include "CoreMinimal.h"

class ASkirmishController;
class UWorld;
enum class ESkirmishStep : uint8;

namespace SkirmishDebug
{
    // Logs the game state as one JSON line between SANDBOX_DUMP_BEGIN and SANDBOX_DUMP_END,
    // and writes it to Saved/AgentLogs/state.json. A null world falls back to the Game or PIE world.
    // Compiled to a no-op in shipping builds.
    void DumpState(UWorld* World);
    // How a dump names a step.
    const TCHAR* StepName(ESkirmishStep Step);
#if !UE_BUILD_SHIPPING
    // For -SandboxOrders= (see SkirmishLaunchOptions.cpp).
    void GiveOrders(ASkirmishController& Controller, const FString& List);
#endif
}
