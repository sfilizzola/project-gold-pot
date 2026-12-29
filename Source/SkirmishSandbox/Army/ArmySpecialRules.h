#pragma once

#include "Army/ArmyRules.h"

// Who the special rules of FArmyRules count for, and what they add up to.

// Who a unit is to the rules, and which nearby rules help it now (bit = row in SpecialRules).
struct FArmyWho
{
    ESkirmishArmy Army = ESkirmishArmy::Dwarves;
    EArmyRole Role = EArmyRole::Guards;
    FName Unit;
    uint64 Help = 0;
};

// The sum of the rules with this Effect that count for Who. Against and Attack matter to damage only.
SKIRMISHSANDBOX_API int32 ArmyRuleTotal(const FArmyRules& Rules, const FArmyWho& Who, EArmyRuleEffect Effect,
    EArmyRole Against = EArmyRole::Guards, EArmyRuleAttack Attack = EArmyRuleAttack::Any);
SKIRMISHSANDBOX_API bool ArmyIgnoresSlowGround(const FArmyRules& Rules, const FArmyWho& Who);
// The nearby rules Owner has that reach a friend GapCm away.
SKIRMISHSANDBOX_API uint64 ArmyHelpFrom(const FArmyRules& Rules, const FArmyWho& Owner, double GapCm);

// Blows are timed in steps of this.
constexpr double ArmyStepSeconds = 0.05;

struct FArmyNumbers
{
    int32 SpeedCm = 0;
    double RangeCm = 0.0;
    double SightCm = 0.0;
    int32 BlowSteps = 20;
    bool bIgnoresSlow = false;
};

// A unit's ratings as the game plays them, its special rules included.
SKIRMISHSANDBOX_API FArmyNumbers ArmyNumbersOf(const FArmyStats& Stats, const FArmyWho& Who, const FArmyRules& Rules);
