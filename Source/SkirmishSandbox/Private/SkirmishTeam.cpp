#include "SkirmishTeam.h"

int32 FSkirmishTeam::CountOf(ESkirmishSize Size) const
{
    int32 Count = 0;
    for (const ESkirmishSize Member : Members)
    {
        if (Member == Size) { ++Count; }
    }
    return Count;
}

int32 FSkirmishTeam::SpentPoints(const FSkirmishRules& Rules) const
{
    int32 Spent = 0;
    for (const ESkirmishSize Member : Members)
    {
        Spent += Rules.GetCost(Member);
    }
    return Spent;
}

int32 FSkirmishTeam::RemainingPoints(const FSkirmishRules& Rules) const
{
    return Rules.PointBudget - SpentPoints(Rules);
}

bool FSkirmishTeam::CanAdd(const FSkirmishRules& Rules, ESkirmishSize Size) const
{
    const int32 Cost = Rules.GetCost(Size);
    return Cost > 0 && Cost <= RemainingPoints(Rules);
}

bool FSkirmishTeam::TryAdd(const FSkirmishRules& Rules, ESkirmishSize Size)
{
    if (!CanAdd(Rules, Size)) { return false; }
    Members.Add(Size);
    return true;
}

bool FSkirmishTeam::Remove(ESkirmishSize Size)
{
    int32 Index = INDEX_NONE;
    Members.FindLast(Size, Index);
    if (Index == INDEX_NONE) { return false; }
    Members.RemoveAt(Index);
    return true;
}

bool FSkirmishTeam::Validate(const FSkirmishRules& Rules, TArray<FString>* OutProblems) const
{
    TArray<FString> Problems;

    for (int32 i = 0; i < SkirmishSizeCount; ++i)
    {
        const ESkirmishSize Size = static_cast<ESkirmishSize>(i);
        if (Rules.GetCost(Size) <= 0)
        {
            Problems.Add(FString::Printf(TEXT("%s has a cost of %d; costs must be positive."), LexToString(Size), Rules.GetCost(Size)));
        }
    }

    const int32 Spent = SpentPoints(Rules);
    if (Spent > Rules.PointBudget)
    {
        Problems.Add(FString::Printf(TEXT("Team costs %d points, %d over the budget of %d."), Spent, Spent - Rules.PointBudget, Rules.PointBudget));
    }

    // A team inside the budget can never exceed a size's maximum, which is derived from the budget.
    // The check stays so a team built under looser rules is reported per size.
    for (int32 i = 0; i < SkirmishSizeCount; ++i)
    {
        const ESkirmishSize Size = static_cast<ESkirmishSize>(i);
        if (Rules.GetCost(Size) > 0 && CountOf(Size) > Rules.GetMaxPerTeam(Size))
        {
            Problems.Add(FString::Printf(TEXT("%d %s characters, but at most %d fit."), CountOf(Size), LexToString(Size), Rules.GetMaxPerTeam(Size)));
        }
    }

    const bool bValid = Problems.Num() == 0;
    if (OutProblems) { *OutProblems = MoveTemp(Problems); }
    return bValid;
}
