#pragma once

#include "CoreMinimal.h"
#include "Orders/GroupEngagement.h"

class ASkirmishCharacter;

// Reads the field for GroupEngagement.

struct FGroupTargetPick
{
    ASkirmishCharacter* Target = nullptr;   // the figure to go for, of the enemy Group taken on
    bool bCanStrike = false;                // some member can strike that Group, as this one fights, from where it is
};

// Query comes with Order, LeashCm and CurrentGroup set; the rest is read off Members, the anchor first, and the field.
// Post and PostYaw: where the formation stands on its order. SkippedGroups are left alone, but for one a charge is in contact with.
FGroupTargetPick SkirmishFindGroupTarget(TConstArrayView<ASkirmishCharacter*> Members, FGroupEngageQuery Query,
    const FVector& Post, float PostYaw, TConstArrayView<int32> SkippedGroups);
