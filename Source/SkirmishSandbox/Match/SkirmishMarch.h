#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// Who goes where when the computer opponent marches, as Group indices.
struct FSkirmishMarch
{
    int32 Lead = INDEX_NONE;
    int32 Commander = INDEX_NONE;   // INDEX_NONE when it leads
    TArray<int32> Melee;            // the others that close with the enemy
    TArray<int32> Shooters;
    // Front to back.
    TArray<int32> Ordered() const;
};

// Guards lead, else Warriors, else the melee Group with the most health; with none, the Commander, and without one a
// shooting Group. Dead Groups appear nowhere.
SKIRMISHSANDBOX_API FSkirmishMarch SkirmishOrderOfMarch(TConstArrayView<FArmyUnitType> Groups, TConstArrayView<bool> Alive);
