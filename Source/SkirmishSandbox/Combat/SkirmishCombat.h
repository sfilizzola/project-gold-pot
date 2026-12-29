#pragma once

#include "CoreMinimal.h"
#include "Army/ArmySpecialRules.h"
#include "SkirmishCombat.generated.h"

// Fights under the new army rules, with no world or actors: the caller measures the map. Not used by the game yet.

UENUM()
enum class ESkirmishSide : uint8 { Front, Side, Behind };

// What the caller knows about one blow.
USTRUCT()
struct FSkirmishBlowContext
{
    GENERATED_BODY()

    UPROPERTY() bool bContact = false;      // close combat
    UPROPERTY() bool bInRange = false;      // within weapon Range, for a shot
    UPROPERTY() ESkirmishSide Side = ESkirmishSide::Front;
    UPROPERTY() bool bHigherGround = false; // the attacker stands higher
    UPROPERTY() bool bTargetInTrees = false;
    UPROPERTY() bool bShotBlocked = false;  // a wall or rock in the way
};

// Where the attacker is, seen from the way the target faces.
SKIRMISHSANDBOX_API ESkirmishSide SkirmishSideOf(const FVector2D& TargetFacing, const FVector2D& TargetToAttacker);

// What the special rules add to one blow, in percent.
struct FSkirmishBonus
{
    int32 Dealt = 0;
    int32 Taken = 0;
};

SKIRMISHSANDBOX_API FSkirmishBonus SkirmishBonusFor(const FArmyRules& Rules, const FArmyWho& Attacker, const FArmyWho& Target, bool bContact);

// 0 means no blow can be struck.
SKIRMISHSANDBOX_API int32 SkirmishBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target,
    const FSkirmishBlowContext& Context, const FArmyCombatRules& Rules, FSkirmishBonus Bonus = {});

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
    FSkirmishBonus Bonus;
};

// All blows of one moment land together: who can strike is decided by health before any of them.
// Each fighter strikes once; its later blows are ignored.
SKIRMISHSANDBOX_API void SkirmishResolveBlows(TArray<FSkirmishFighter>& Fighters, TConstArrayView<FSkirmishBlow> Blows,
    const FArmyCombatRules& Rules);
