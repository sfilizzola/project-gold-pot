#pragma once

#include "CoreMinimal.h"
#include "Orders/GroupOrders.h"

// Which enemy Group a Group takes on. Plain data in, a Group id out: no world, no actors.

struct FGroupEngageFigure
{
    FVector2D Spot;
    float RadiusCm = 0.f;
};

struct FGroupEngageEnemy
{
    int32 Group = INDEX_NONE;
    TArray<FGroupEngageFigure> Figures;
    bool bClearLine = false;        // some member has an open line to it
    bool bCanStrikeNow = false;     // some member can shoot or hit it from where it is
    bool bContact = false;          // it is in blow reach of some member
};

struct FGroupEngageQuery
{
    EGroupOrder Order = EGroupOrder::Defend;    // Defend, Attack or AttackMove
    bool bShoots = false;
    float SightCm = 0.f;
    float RangeCm = 0.f;
    float GuardFraction = 0.5f;
    float BreakOffCm = 200.f;
    TOptional<float> LeashCm;                   // replaces the melee Defend zone when set
    int32 PreferredGroup = INDEX_NONE;
    int32 CurrentGroup = INDEX_NONE;
    TArray<FGroupEngageFigure> PostSpots;       // the formation at the post, or at the leash centre
    TArray<FGroupEngageFigure> CurrentSpots;    // where the members stand
};

// How far from its spots the Group takes an enemy on.
SKIRMISHSANDBOX_API float SkirmishGroupZoneCm(const FGroupEngageQuery& Query);

// The gap the choice goes by, if Enemy is in contact or near enough to be taken on or held on to; unset otherwise.
// Lines of fire play no part, so it can be asked before any are traced.
SKIRMISHSANDBOX_API TOptional<float> SkirmishEngageGapCm(const FGroupEngageQuery& Query, const FGroupEngageEnemy& Enemy);

// The enemy Group to engage, or INDEX_NONE.
SKIRMISHSANDBOX_API int32 SkirmishChooseGroupTarget(const FGroupEngageQuery& Query, TConstArrayView<FGroupEngageEnemy> SeenEnemies, bool& bOutCanStrikeNow);
