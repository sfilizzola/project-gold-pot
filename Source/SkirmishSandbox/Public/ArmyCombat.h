#pragma once

#include "CoreMinimal.h"
#include "ArmyRules.h"

// Fights under the new army rules, with no world or actors: the caller measures the map. Not used by the game yet.

enum class EArmySide : uint8 { Front, Side, Behind };

// What the caller knows about one blow.
struct FArmyBlowContext
{
    bool bContact = false;      // close combat
    bool bInRange = false;      // within weapon Range, for a shot
    EArmySide Side = EArmySide::Front;
    bool bHigherGround = false; // the attacker stands higher
    bool bTargetInTrees = false;
    bool bShotBlocked = false;  // a wall or rock in the way
};

SKIRMISHSANDBOX_API int32 ArmyMaxHealth(const FArmyStats& Stats, const FArmyCombatRules& Rules);

// Where the attacker is, seen from the way the target faces.
SKIRMISHSANDBOX_API EArmySide ArmySideOf(const FVector2D& TargetFacing, const FVector2D& TargetToAttacker);

// 0 means no blow can be struck.
SKIRMISHSANDBOX_API int32 ArmyBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target,
    const FArmyBlowContext& Context, const FArmyCombatRules& Rules);
