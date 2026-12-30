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
    if (Query.Order == EGroupOrder::Charge) { return TNumericLimits<float>::Max(); }
    if (Query.Order == EGroupOrder::Attack) { return FMath::Max(Query.SightCm, Query.RangeCm); }
    if (Query.Order == EGroupOrder::AttackMove) { return Query.bShoots ? Query.RangeCm : Query.SightCm; }
    if (Query.bShoots) { return Query.RangeCm; }
    if (Query.LeashCm.IsSet()) { return *Query.LeashCm; }
    // Written so that NaN falls back too.
    const bool bSound = Query.GuardFraction > 0.f && Query.GuardFraction <= 1.f;
    return Query.SightCm * (bSound ? Query.GuardFraction : 0.5f);
}

TOptional<float> SkirmishEngageGapCm(const FGroupEngageQuery& Query, const FGroupEngageEnemy& Enemy)
{
    // Marching, or defending with shots, it measures from where it is; otherwise from its post.
    const bool bCharging = Query.Order == EGroupOrder::Charge;
    const bool bFromHere = bCharging || Query.Order == EGroupOrder::AttackMove || (Query.Order == EGroupOrder::Defend && Query.bShoots);
    const float BreakOff = Query.BreakOffCm >= 0.f ? Query.BreakOffCm : 200.f;
    const float Zone = SkirmishGroupZoneCm(Query) + (Enemy.Group == Query.CurrentGroup ? BreakOff : 0.f);
    const float Gap = GapCm(bFromHere ? Query.CurrentSpots : Query.PostSpots, Enemy.Figures);
    // A charge takes on any of them; its zone is the whole field, which adding BreakOff to would overflow.
    return bCharging || Enemy.bContact || Gap <= Zone ? TOptional<float>(Gap) : TOptional<float>();
}

int32 SkirmishChooseGroupTarget(const FGroupEngageQuery& Query, TConstArrayView<FGroupEngageEnemy> SeenEnemies, bool& bOutCanStrikeNow)
{
    const bool bRangedDefend = Query.Order == EGroupOrder::Defend && Query.bShoots;

    const FGroupEngageEnemy* Chosen = nullptr;
    int32 ChosenRank = MAX_int32;
    float ChosenGap = 0.f;
    for (const FGroupEngageEnemy& Enemy : SeenEnemies)
    {
        const TOptional<float> Gap = SkirmishEngageGapCm(Query, Enemy);
        if (!Gap || (bRangedDefend && !Enemy.bCanStrikeNow)) { continue; }
        // A charge turns on whoever reaches it and otherwise goes to the nearest, over a clear line or not.
        const int32 Kept = Enemy.Group == Query.CurrentGroup ? 0 : 1;
        const int32 Rank = Query.Order == EGroupOrder::Charge ? (Enemy.bContact ? 0 : 2) + Kept
            : Kept == 0 ? 0 : Enemy.bClearLine ? 1 : 2;
        if (Rank < ChosenRank || (Rank == ChosenRank && *Gap < ChosenGap))
        {
            Chosen = &Enemy;
            ChosenRank = Rank;
            ChosenGap = *Gap;
        }
    }
    bOutCanStrikeNow = Chosen && Chosen->bCanStrikeNow;
    return Chosen ? Chosen->Group : INDEX_NONE;
}
