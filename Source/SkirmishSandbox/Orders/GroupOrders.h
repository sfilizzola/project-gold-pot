#pragma once

#include "CoreMinimal.h"

class ASkirmishCharacter;

// The one standing order of a group.
enum class EGroupOrder : uint8
{
    Defend,        // hold the spot and fight from it
    Move,          // go there without attacking, then defend there
    AttackMove,    // go there, stopping to fight what comes in reach, then Attack from there
    AttackTarget,  // fight one enemy until it is gone, then Attack from where that ended
    Scout,         // go there without attacking; on contact, report and resume the order held before
    Follow,        // trail a leader, shooting from the formation spot
    Attack,        // hold the spot aggressively: engage seen enemies in Sight/Range and return
    Charge         // go after the nearest enemy the Team sees, then the next, wherever that leads
};

struct FGroupOrder
{
    EGroupOrder Kind = EGroupOrder::Defend;
    FVector Goal = FVector::ZeroVector;     // where the anchor goes: Defend, Move, AttackMove, Scout
    TOptional<float> Yaw;                   // the way to face there
    TWeakObjectPtr<ASkirmishCharacter> Target;   // AttackTarget
    int32 Leader = INDEX_NONE;              // Follow: the group trailed
};

// As the HUD and the state dump show it.
SKIRMISHSANDBOX_API const TCHAR* GroupOrderName(EGroupOrder Kind);
