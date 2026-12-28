#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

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

struct FArmyFighter
{
    FArmyStats Stats;
    int32 Health = 0;
};

// Indices into the fighters of one ArmyResolveBlows call. The caller picks targets: never one's own side.
struct FArmyBlow
{
    int32 Attacker = INDEX_NONE;
    int32 Target = INDEX_NONE;
    FArmyBlowContext Context;
};

// All blows of one moment land together: who can strike is decided by health before any of them.
// Each fighter strikes once; its later blows are ignored.
SKIRMISHSANDBOX_API void ArmyResolveBlows(TArray<FArmyFighter>& Fighters, TConstArrayView<FArmyBlow> Blows,
    const FArmyCombatRules& Rules);
