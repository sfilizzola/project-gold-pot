#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// Fights under the new army rules, with no world or actors: the caller measures the map. Not used by the game yet.

enum class ESkirmishSide : uint8 { Front, Side, Behind };

// What the caller knows about one blow.
struct FSkirmishBlowContext
{
    bool bContact = false;      // close combat
    bool bInRange = false;      // within weapon Range, for a shot
    ESkirmishSide Side = ESkirmishSide::Front;
    bool bHigherGround = false; // the attacker stands higher
    bool bTargetInTrees = false;
    bool bShotBlocked = false;  // a wall or rock in the way
};

SKIRMISHSANDBOX_API int32 SkirmishMaxHealth(const FArmyStats& Stats, const FArmyCombatRules& Rules);

// Where the attacker is, seen from the way the target faces.
SKIRMISHSANDBOX_API ESkirmishSide SkirmishSideOf(const FVector2D& TargetFacing, const FVector2D& TargetToAttacker);

// 0 means no blow can be struck.
SKIRMISHSANDBOX_API int32 SkirmishBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target,
    const FSkirmishBlowContext& Context, const FArmyCombatRules& Rules);

struct FSkirmishFighter
{
    FArmyStats Stats;
    int32 Health = 0;
};

// Indices into the fighters of one SkirmishResolveBlows call. The caller picks targets: never one's own side.
struct FSkirmishBlow
{
    int32 Attacker = INDEX_NONE;
    int32 Target = INDEX_NONE;
    FSkirmishBlowContext Context;
};

// All blows of one moment land together: who can strike is decided by health before any of them.
// Each fighter strikes once; its later blows are ignored.
SKIRMISHSANDBOX_API void SkirmishResolveBlows(TArray<FSkirmishFighter>& Fighters, TConstArrayView<FSkirmishBlow> Blows,
    const FArmyCombatRules& Rules);
