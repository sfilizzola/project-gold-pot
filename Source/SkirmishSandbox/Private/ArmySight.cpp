#include "ArmySight.h"

double ArmyRangeCm(const FArmyStats& Stats, const FArmySightRules& Rules)
{
    return static_cast<double>(int64(Stats.Range) * Rules.RangeMetresPerPoint * 100);
}

double ArmySpotCm(const FArmyStats& Observer, bool bTrees, bool bObserverHigher, const FArmySightRules& Rules)
{
    const int32 Conceal = bTrees ? Rules.TreeConcealPercent : 0;
    const int32 Higher = bObserverHigher ? Rules.HigherGroundPercent : 0;
    const int64 Num = int64(Observer.Sight) * Rules.SightMetresPerPoint * 100 * (100 - Conceal) * (100 + Higher);
    return static_cast<double>(Num) / 10000.0;
}

bool ArmySpots(const FArmyStats& Observer, const FArmySightContext& Context, const FArmySightRules& Rules)
{
    if (Context.bContact) { return true; }
    return !Context.bBlocked
        && Context.DistanceCm <= ArmySpotCm(Observer, Context.bTrees, Context.bObserverHigher, Rules);
}
