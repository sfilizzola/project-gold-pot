#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// One enemy Group as seen from one Group this moment.
struct FSkirmishCandidate
{
    int32 Id = INDEX_NONE;
    bool bContact = false;
    bool bCanShoot = false;       // in Range and nothing solid in the way
    double AngleDegrees = 0.0;    // from the way the Group faces, 0 to 180
    double DistanceCm = 0.0;
};

struct FSkirmishEngagement
{
    int32 First = INDEX_NONE;
    int32 Picked = INDEX_NONE;
    int32 Reacher = INDEX_NONE;
};

// Whom to strike now, INDEX_NONE for nobody. A candidate counts if bContact or bCanShoot.
SKIRMISHSANDBOX_API int32 SkirmishChooseTarget(FSkirmishEngagement& Engagement, TConstArrayView<FSkirmishCandidate> Candidates);
// Stops at Range on an attack order: it has a Range, and Ranged at least Melee.
SKIRMISHSANDBOX_API bool SkirmishPrefersShooting(const FArmyStats& Stats);
