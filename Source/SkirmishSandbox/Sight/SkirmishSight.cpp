#include "Sight/SkirmishSight.h"

double SkirmishRangeCm(const FArmyStats& Stats, const FArmySightRules& Rules)
{
    return static_cast<double>(int64(Stats.Range) * Rules.RangeMetresPerPoint * 100);
}

bool SkirmishSpots(const FArmyStats& Observer, const FSkirmishSightContext& Context, const FArmySightRules& Rules)
{
    if (Context.bContact) { return true; }
    return !Context.bBlocked
        && Context.DistanceCm <= SkirmishSpotCm(Observer, Context.bTrees, Context.bObserverHigher, Rules);
}

void FSkirmishKnowledge::Update(float DeltaSeconds, bool bSpotted, bool bAttacked, const FVector2D& Position,
    const FArmySightRules& Rules)
{
    const float Delta = FMath::Max(0.f, DeltaSeconds);
    const bool bWasVisible = bVisible;
    RevealLeft = bAttacked ? Rules.RevealSeconds : FMath::Max(0.f, RevealLeft - Delta);
    bVisible = bSpotted || bAttacked || RevealLeft > 0.f;

    if (bVisible)
    {
        LastSeen = Position;
        MarkerLeft = 0.f;
    }
    else
    {
        MarkerLeft = bWasVisible ? Rules.MarkerSeconds : FMath::Max(0.f, MarkerLeft - Delta);
    }
}
