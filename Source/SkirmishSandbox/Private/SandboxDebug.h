#pragma once

#include "CoreMinimal.h"

class ASandboxController;
class UWorld;
enum class ESandboxStep : uint8;

namespace SandboxDebug
{
    // Logs the game state as one JSON line between SANDBOX_DUMP_BEGIN and SANDBOX_DUMP_END,
    // and writes it to Saved/AgentLogs/state.json. A null world falls back to the Game or PIE world.
    // Compiled to a no-op in shipping builds.
    void DumpState(UWorld* World);
    // How a dump names a step.
    const TCHAR* StepName(ESandboxStep Step);
#if !UE_BUILD_SHIPPING
    // For -SandboxOrders= (see SandboxGameMode.cpp).
    void GiveOrders(ASandboxController& Controller, const FString& List);
#endif
}
