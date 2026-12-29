#pragma once

#include "CoreMinimal.h"
#include "Combat/SkirmishCombat.h"

// How a fight between two Groups ends if nothing else happens: no luck, so this is arithmetic.

enum class ESkirmishForecast : uint8 { Win, Lose, BothFall, NoHarm };

struct FSkirmishForecast
{
    ESkirmishForecast Result = ESkirmishForecast::NoHarm;
    int32 Deal = 0, Take = 0;          // per blow; not shown on screen
    bool bBarely = false;              // Win or Lose, winner ends under 25% of full health
};

struct FSkirmishForecastSide
{
    FArmyStats Stats;
    int32 Health = 0;
    FSkirmishBlowContext Blow;   // the one it strikes
    FSkirmishBonus Bonus;        // on that blow
    int32 BlowSteps = 20;        // between its blows
};

SKIRMISHSANDBOX_API FSkirmishForecast SkirmishForecastFight(const FSkirmishForecastSide& Mine, const FSkirmishForecastSide& Theirs,
    const FArmyCombatRules& Rules);

// One hit on level open ground from the front against no Defense; 0 when there is no such attack.
SKIRMISHSANDBOX_API int32 SkirmishBaseDamage(const FArmyStats& Attacker, bool bContact, const FArmyCombatRules& Rules);
