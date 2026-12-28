#include "Match/SkirmishMarch.h"

TArray<int32> FSkirmishMarch::Ordered() const
{
    TArray<int32> All;
    if (Lead != INDEX_NONE) { All.Add(Lead); }
    if (Commander != INDEX_NONE) { All.Add(Commander); }
    All.Append(Melee);
    All.Append(Shooters);
    return All;
}

FSkirmishMarch SkirmishOrderOfMarch(TConstArrayView<FArmyUnitType> Groups, TConstArrayView<bool> Alive)
{
    FSkirmishMarch March;
    const auto Rank = [&Groups](int32 Group)
    {
        const FArmyUnitType& Unit = Groups[Group];
        const int32 ByRole = Unit.Role == EArmyRole::Guards ? 2 : Unit.Role == EArmyRole::Warriors ? 1 : 0;
        return ByRole * (ArmyMaxStat + 1) + Unit.Stats.Health;
    };
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        if (!Alive[Group]) { continue; }
        if (Groups[Group].Role == EArmyRole::Commander) { March.Commander = Group; }
        else if (SkirmishPrefersShooting(Groups[Group].Stats)) { March.Shooters.Add(Group); }
        else
        {
            March.Melee.Add(Group);
            if (March.Lead == INDEX_NONE || Rank(Group) > Rank(March.Lead)) { March.Lead = Group; }
        }
    }
    March.Melee.Remove(March.Lead);
    if (March.Lead == INDEX_NONE) { Swap(March.Lead, March.Commander); }
    if (March.Lead == INDEX_NONE && March.Shooters.Num() > 0)
    {
        March.Lead = March.Shooters[0];
        March.Shooters.RemoveAt(0);
    }
    return March;
}
