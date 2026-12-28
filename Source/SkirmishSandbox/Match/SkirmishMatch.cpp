#include "Match/SkirmishMatch.h"

ESkirmishOutcome SkirmishOutcomeOf(int32 FirstGroupsLeft, int32 SecondGroupsLeft)
{
    const bool bFirst = FirstGroupsLeft > 0;
    const bool bSecond = SecondGroupsLeft > 0;
    if (bFirst && bSecond) { return ESkirmishOutcome::Ongoing; }
    if (bFirst) { return ESkirmishOutcome::FirstWins; }
    return bSecond ? ESkirmishOutcome::SecondWins : ESkirmishOutcome::Draw;
}
