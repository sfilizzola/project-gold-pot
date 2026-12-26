#pragma once

#include "CoreMinimal.h"

class ASandboxController;
class UWorld;

namespace SandboxDebug
{
    // Logs the game state as one JSON line between SANDBOX_DUMP_BEGIN and SANDBOX_DUMP_END,
    // and writes it to Saved/AgentLogs/state.json. A null world falls back to the Game or PIE world.
    // Compiled to a no-op in shipping builds.
    void DumpState(UWorld* World);
#if !UE_BUILD_SHIPPING
    // For -SandboxOrders= (see SandboxGameMode.cpp).
    void GiveOrders(ASandboxController& Controller, const FString& List);
#endif
}
