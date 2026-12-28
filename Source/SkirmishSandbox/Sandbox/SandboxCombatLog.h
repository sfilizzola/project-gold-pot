#pragma once

#include "CoreMinimal.h"

struct FSkirmishBlowReport;

// One line of the sandbox combat log: "12s  Berserkers → Orc Warriors  18  shot, side".
SKIRMISHSANDBOX_API FString SandboxBlowLine(float Seconds, const FString& Attacker, const FString& Target, const FSkirmishBlowReport& Report);
