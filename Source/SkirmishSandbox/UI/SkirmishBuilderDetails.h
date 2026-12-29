#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// What the builder says about one Unit type, as the numbers play under the rules.
struct FSkirmishUnitFacts
{
    FName Id;
    FString Name;
    EArmyRole Role = EArmyRole::Guards;
    int32 Cost = 0, Health = 0, DefensePercent = 0;
    int32 Melee = 0, Shot = 0;   // Shot 0: no ranged attack
    double RangeM = 0, SightM = 0, SpeedMs = 0, BlowSeconds = 1.0;
    FString Summary;
};

SKIRMISHSANDBOX_API FSkirmishUnitFacts UnitFacts(const FArmyUnitType& Unit, ESkirmishArmy Army, const FArmyRules& Rules);
