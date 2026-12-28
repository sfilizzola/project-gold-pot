#include "Match/ArmyMatch.h"

EArmySpotResult ArmyCheckSpot(const FBox2D& Area, TConstArrayView<FArmySpot> Spots, int32 Index)
{
    if (!Spots.IsValidIndex(Index)) { return EArmySpotResult::Outside; }
    const FArmySpot& Spot = Spots[Index];
    const FVector2D& P = Spot.Position;
    const double R = Spot.RadiusCm;
    if (P.X - R < Area.Min.X || P.Y - R < Area.Min.Y || P.X + R > Area.Max.X || P.Y + R > Area.Max.Y)
    {
        return EArmySpotResult::Outside;
    }
    for (int32 i = 0; i < Spots.Num(); ++i)
    {
        if (i != Index && FVector2D::Distance(P, Spots[i].Position) < R + Spots[i].RadiusCm) { return EArmySpotResult::Overlaps; }
    }
    return EArmySpotResult::Ok;
}

EArmyOutcome ArmyOutcomeOf(int32 FirstGroupsLeft, int32 SecondGroupsLeft)
{
    const bool bFirst = FirstGroupsLeft > 0;
    const bool bSecond = SecondGroupsLeft > 0;
    if (bFirst && bSecond) { return EArmyOutcome::Ongoing; }
    if (bFirst) { return EArmyOutcome::FirstWins; }
    return bSecond ? EArmyOutcome::SecondWins : EArmyOutcome::Draw;
}

void FArmyQuietClock::Update(float DeltaSeconds, bool bAnyBlowLanded)
{
    bStruck |= bAnyBlowLanded;
    QuietSeconds = bAnyBlowLanded || !bStruck ? 0.f : QuietSeconds + FMath::Max(0.f, DeltaSeconds);
}
