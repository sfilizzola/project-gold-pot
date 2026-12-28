#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// Art in /Game/UI that the match HUD and the builder share.
SKIRMISHSANDBOX_API const TCHAR* RoleIconName(EArmyRole Role);        // in /Game/UI/Icons
SKIRMISHSANDBOX_API const TCHAR* RoleDisplayName(EArmyRole Role);
// In /Game/UI/Portraits. The asset may not exist: callers fall back.
SKIRMISHSANDBOX_API FString UnitPortraitName(ESkirmishArmy Army, FName Unit);
