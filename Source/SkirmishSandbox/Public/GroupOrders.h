#pragma once

#include "CoreMinimal.h"

class ASandboxEnemy;

// The one standing order of a group.
enum class EGroupOrder : uint8
{
    Defend,        // hold the spot and fight from it
    Move,          // go there without attacking, then defend there
    AttackMove,    // go there, stopping to fight what comes in reach, then defend there
    AttackTarget,  // fight one enemy until it is gone, then defend where that ended
    Scout,
    Follow         // trail a leader
};

struct FGroupOrder
{
    EGroupOrder Kind = EGroupOrder::Defend;
    FVector Goal = FVector::ZeroVector;     // where the anchor goes: Defend, Move, AttackMove
    TOptional<float> Yaw;                   // the way to face there
    TWeakObjectPtr<ASandboxEnemy> Target;   // AttackTarget
    int32 Leader = INDEX_NONE;              // Follow: a group, or INDEX_NONE for whichever is controlled by hand
};

// As the HUD and the state dump show it.
SKIRMISHSANDBOX_API const TCHAR* GroupOrderName(EGroupOrder Kind);
