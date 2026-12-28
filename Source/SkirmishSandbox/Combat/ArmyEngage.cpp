#include "Combat/ArmyEngage.h"

int32 ArmyChooseTarget(FArmyEngagement& Engagement, TConstArrayView<FArmyCandidate> Candidates)
{
    const bool bReached = Candidates.ContainsByPredicate([](const FArmyCandidate& C) { return C.bContact; });
    const auto Counts = [bReached](const FArmyCandidate& C) { return bReached ? C.bContact : C.bCanShoot; };
    const auto Among = [&](int32 Id)
    {
        return Id != INDEX_NONE && Candidates.ContainsByPredicate([&](const FArmyCandidate& C) { return C.Id == Id && Counts(C); });
    };
    const bool bFirstCounts = Candidates.ContainsByPredicate([&](const FArmyCandidate& C)
    {
        return C.Id == Engagement.First && (C.bContact || C.bCanShoot);
    });

    int32 Choice = INDEX_NONE;
    if (Among(Engagement.Picked)) { Choice = Engagement.Picked; }
    else if (Among(Engagement.First)) { Choice = Engagement.First; }
    else if (bReached && Among(Engagement.Reacher)) { Choice = Engagement.Reacher; }
    else
    {
        const FArmyCandidate* Best = nullptr;
        for (const FArmyCandidate& C : Candidates)
        {
            if (Counts(C) && (!Best || C.AngleDegrees < Best->AngleDegrees
                || (C.AngleDegrees == Best->AngleDegrees && C.DistanceCm < Best->DistanceCm)))
            {
                Best = &C;
            }
        }
        if (Best) { Choice = Best->Id; }
    }
    Engagement.Reacher = bReached ? Choice : INDEX_NONE;
    if (!bFirstCounts) { Engagement.First = Choice; }
    return Choice;
}

bool ArmyPrefersShooting(const FArmyStats& Stats)
{
    return Stats.Range > 0 && Stats.Ranged >= Stats.Melee;
}
