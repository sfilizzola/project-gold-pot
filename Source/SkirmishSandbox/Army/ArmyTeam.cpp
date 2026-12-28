#include "Army/ArmyTeam.h"

void FArmyTeam::SetArmy(ESkirmishArmy InArmy)
{
    if (Army == InArmy) { return; }
    Army = InArmy;
    Units.Reset();
}

int32 FArmyTeam::Allowance(const FArmyRules& Rules) const
{
    const FArmyUnitType* Commander = Rules.FindCommander(Army);
    return Rules.TotalPoints - (Commander ? Commander->Cost : 0);
}

int32 FArmyTeam::Spent(const FArmyRules& Rules) const
{
    int32 Points = 0;
    for (const FName Id : Units)
    {
        if (const FArmyUnitType* Unit = Rules.FindUnit(Army, Id)) { Points += Unit->Cost; }
    }
    return Points;
}

EArmyAddResult FArmyTeam::CheckAdd(const FArmyRules& Rules, FName Id) const
{
    const FArmyUnitType* Unit = Rules.FindUnit(Army, Id);
    if (!Unit) { return EArmyAddResult::UnknownUnit; }
    if (NumGroups() >= Rules.MaxGroups) { return EArmyAddResult::NoFreeSlot; }
    if (Unit->Cost > Remaining(Rules)) { return EArmyAddResult::OverBudget; }
    return EArmyAddResult::Ok;
}

bool FArmyTeam::TryAdd(const FArmyRules& Rules, FName Id, EArmyAddResult* OutResult)
{
    const EArmyAddResult Result = CheckAdd(Rules, Id);
    if (OutResult) { *OutResult = Result; }
    if (Result != EArmyAddResult::Ok) { return false; }
    Units.Add(Id);
    return true;
}

bool FArmyTeam::Remove(FName Id)
{
    const int32 Index = Units.FindLast(Id);
    if (Index == INDEX_NONE) { return false; }
    Units.RemoveAt(Index);
    return true;
}

bool FArmyTeam::Validate(const FArmyRules& Rules, TArray<FString>* OutProblems) const
{
    TArray<FString> Problems;
    Rules.Validate(&Problems);
    for (const FName Id : Units)
    {
        if (!Rules.FindUnit(Army, Id))
        {
            Problems.Add(FString::Printf(TEXT("%s has no Unit type %s."), LexToString(Army), *Id.ToString()));
        }
    }
    if (NumGroups() > Rules.MaxGroups)
    {
        Problems.Add(FString::Printf(TEXT("Team has %d Groups; at most %d are allowed."), NumGroups(), Rules.MaxGroups));
    }
    if (Remaining(Rules) < 0) { Problems.Add(FString::Printf(TEXT("Team is %d points over."), -Remaining(Rules))); }

    const bool bValid = Problems.Num() == 0;
    if (OutProblems) { *OutProblems = MoveTemp(Problems); }
    return bValid;
}

TArray<FArmyUnitType> FArmyTeam::BuildGroups(const FArmyRules& Rules) const
{
    TArray<FArmyUnitType> Groups;
    if (const FArmyUnitType* Commander = Rules.FindCommander(Army)) { Groups.Add(*Commander); }
    for (const FName Id : Units)
    {
        if (const FArmyUnitType* Unit = Rules.FindUnit(Army, Id)) { Groups.Add(*Unit); }
    }
    return Groups;
}

FString FArmyTeam::ToString() const
{
    TArray<FString> Ids;
    for (const FName Id : Units) { Ids.Add(Id.ToString()); }
    return FString::Printf(TEXT("%s:%s"), LexToString(Army), *FString::Join(Ids, TEXT(",")));
}

bool FArmyTeam::Parse(const FString& Text, const FArmyRules& Rules, FArmyTeam& OutTeam)
{
    OutTeam = FArmyTeam();
    FString ArmyName, List;
    if (!Text.Split(TEXT(":"), &ArmyName, &List)) { return false; }
    ArmyName.TrimStartAndEndInline();

    FArmyTeam Result;
    bool bKnown = false;
    for (const ESkirmishArmy Army : { ESkirmishArmy::Dwarves, ESkirmishArmy::OrcsAndGoblins, ESkirmishArmy::Elves })
    {
        if (ArmyName.Equals(LexToString(Army), ESearchCase::IgnoreCase))
        {
            Result.Army = Army;
            bKnown = true;
        }
    }
    if (!bKnown) { return false; }

    TArray<FString> Ids;
    List.ParseIntoArray(Ids, TEXT(","), true);
    for (const FString& Id : Ids)
    {
        if (!Result.TryAdd(Rules, FName(*Id.TrimStartAndEnd()))) { return false; }
    }
    OutTeam = MoveTemp(Result);
    return true;
}

FArmyTeam ArmyRandomTeam(const FArmyRules& Rules, FRandomStream& Stream)
{
    TArray<const FArmyList*> Lists;
    for (const FArmyList& List : Rules.Armies) { if (List.Offered().Num() > 0) { Lists.Add(&List); } }
    FArmyTeam Team;
    if (Lists.IsEmpty()) { return Team; }
    const FArmyList& List = *Lists[Stream.RandRange(0, Lists.Num() - 1)];
    Team.Army = List.Army;
    while (true)
    {
        TArray<FName> Fits;
        for (const FArmyUnitType* Unit : List.Offered())
        {
            if (Team.CheckAdd(Rules, Unit->Id) == EArmyAddResult::Ok) { Fits.Add(Unit->Id); }
        }
        if (Fits.IsEmpty()) { break; }
        Team.TryAdd(Rules, Fits[Stream.RandRange(0, Fits.Num() - 1)]);
    }
    return Team;
}
