#include "Orders/GroupEngagement.h"

namespace
{
    // The narrowest surface-to-surface gap between two sets of figures.
    float GapCm(const TArray<FGroupEngageFigure>& Ours, const TArray<FGroupEngageFigure>& Theirs)
    {
        float Best = TNumericLimits<float>::Max();
        for (const FGroupEngageFigure& A : Ours)
        {
            for (const FGroupEngageFigure& B : Theirs)
            {
                Best = FMath::Min(Best, FMath::Max(0.f, static_cast<float>(FVector2D::Distance(A.Spot, B.Spot)) - A.RadiusCm - B.RadiusCm));
            }
        }
        return Best;
    }
}

float SkirmishGroupZoneCm(const FGroupEngageQuery& Query)
{
    if (Query.Order == EGroupOrder::Attack) { return FMath::Max(Query.SightCm, Query.RangeCm); }
    if (Query.Order == EGroupOrder::AttackMove) { return Query.bShoots ? Query.RangeCm : Query.SightCm; }
    if (Query.LeashCm.IsSet()) { return *Query.LeashCm; }
    if (Query.bShoots) { return Query.RangeCm; }
    // Written so that NaN falls back too.
    const bool bSound = Query.GuardFraction > 0.f && Query.GuardFraction <= 1.f;
    return Query.SightCm * (bSound ? Query.GuardFraction : 0.5f);
}

int32 SkirmishChooseGroupTarget(const FGroupEngageQuery& Query, TConstArrayView<FGroupEngageEnemy> SeenEnemies, bool& bOutCanStrikeNow)
{
    const bool bRangedDefend = Query.Order == EGroupOrder::Defend && Query.bShoots;
    // Marching, or shooting with no leash, it measures from where it is; otherwise from its post.
    const bool bFromHere = Query.Order == EGroupOrder::AttackMove || (bRangedDefend && !Query.LeashCm.IsSet());
    const TArray<FGroupEngageFigure>& Spots = bFromHere ? Query.CurrentSpots : Query.PostSpots;
    const float Zone = SkirmishGroupZoneCm(Query);
    const float BreakOff = Query.BreakOffCm >= 0.f ? Query.BreakOffCm : 200.f;

    const FGroupEngageEnemy* Chosen = nullptr;
    int32 ChosenRank = MAX_int32;
    float ChosenGap = 0.f;
    for (const FGroupEngageEnemy& Enemy : SeenEnemies)
    {
        const bool bCurrent = Enemy.Group == Query.CurrentGroup;
        const float Gap = GapCm(Spots, Enemy.Figures);
        if (!Enemy.bContact && Gap > (bCurrent ? Zone + BreakOff : Zone)) { continue; }
        if (bRangedDefend && !Enemy.bCanStrikeNow) { continue; }
        const int32 Rank = Enemy.Group == Query.PreferredGroup ? 0 : bCurrent ? 1 : Enemy.bClearLine ? 2 : 3;
        if (Rank < ChosenRank || (Rank == ChosenRank && Gap < ChosenGap))
        {
            Chosen = &Enemy;
            ChosenRank = Rank;
            ChosenGap = Gap;
        }
    }
    bOutCanStrikeNow = Chosen && Chosen->bCanStrikeNow;
    return Chosen ? Chosen->Group : INDEX_NONE;
}
