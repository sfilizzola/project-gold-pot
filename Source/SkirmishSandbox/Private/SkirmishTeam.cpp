#include "SkirmishTeam.h"

const TCHAR* LexToString(ESkirmishAddResult Result)
{
    switch (Result)
    {
    case ESkirmishAddResult::Ok: return TEXT("Ok");
    case ESkirmishAddResult::InvalidSelection: return TEXT("Invalid selection");
    case ESkirmishAddResult::SecondCommander: return TEXT("A team has exactly one Commander");
    case ESkirmishAddResult::NoFreeSlot: return TEXT("No free command slot");
    default: return TEXT("Over the points budget");
    }
}

int32 FSkirmishTeam::CountOf(ESkirmishSelectionType Type) const
{
    int32 Count = 0;
    for (const ESkirmishSelectionType Selection : Selections)
    {
        if (Selection == Type) { ++Count; }
    }
    return Count;
}

// Entries that are not a real type (bad data) are ignored by the sums, and reported by Validate.
int32 FSkirmishTeam::SpentPoints(const FSkirmishRules& Rules) const
{
    int32 Spent = 0;
    for (const ESkirmishSelectionType Selection : Selections)
    {
        if (FSkirmishRules::IsValidSelection(Selection)) { Spent += Rules.GetDefinition(Selection).Cost; }
    }
    return Spent;
}

int32 FSkirmishTeam::RemainingPoints(const FSkirmishRules& Rules) const
{
    return Rules.PointBudget - SpentPoints(Rules);
}

int32 FSkirmishTeam::TotalCharacters(const FSkirmishRules& Rules) const
{
    int32 Total = 0;
    for (const ESkirmishSelectionType Selection : Selections)
    {
        if (FSkirmishRules::IsValidSelection(Selection)) { Total += Rules.GetDefinition(Selection).CharacterCount; }
    }
    return Total;
}

int32 FSkirmishTeam::OccupiedSlots(const FSkirmishRules& Rules) const
{
    int32 Slots = 0;
    for (const ESkirmishSelectionType Selection : Selections)
    {
        if (FSkirmishRules::IsValidSelection(Selection)) { Slots += Rules.GetDefinition(Selection).CommandSlots; }
    }
    return Slots;
}

int32 FSkirmishTeam::AvailableSlots(const FSkirmishRules& Rules) const
{
    return Rules.MaxCommandSlots - OccupiedSlots(Rules);
}

ESkirmishAddResult FSkirmishTeam::CheckAdd(const FSkirmishRules& Rules, ESkirmishSelectionType Type) const
{
    if (!FSkirmishRules::IsValidSelection(Type)) { return ESkirmishAddResult::InvalidSelection; }
    const FSkirmishSelectionDefinition& Def = Rules.GetDefinition(Type);
    if (Def.Cost <= 0 || Def.CommandSlots <= 0 || Def.CharacterCount <= 0) { return ESkirmishAddResult::InvalidSelection; }
    if (Type == ESkirmishSelectionType::Commander && CommanderCount() >= 1) { return ESkirmishAddResult::SecondCommander; }
    if (Def.CommandSlots > AvailableSlots(Rules)) { return ESkirmishAddResult::NoFreeSlot; }
    if (Def.Cost > RemainingPoints(Rules)) { return ESkirmishAddResult::OverBudget; }
    return ESkirmishAddResult::Ok;
}

bool FSkirmishTeam::TryAdd(const FSkirmishRules& Rules, ESkirmishSelectionType Type, ESkirmishAddResult* OutResult)
{
    const ESkirmishAddResult Result = CheckAdd(Rules, Type);
    if (OutResult) { *OutResult = Result; }
    if (Result != ESkirmishAddResult::Ok) { return false; }
    Selections.Add(Type);
    return true;
}

bool FSkirmishTeam::Remove(ESkirmishSelectionType Type)
{
    int32 Index = INDEX_NONE;
    Selections.FindLast(Type, Index);
    if (Index == INDEX_NONE) { return false; }
    Selections.RemoveAt(Index);
    return true;
}

bool FSkirmishTeam::Validate(const FSkirmishRules& Rules, TArray<FString>* OutProblems) const
{
    TArray<FString> Problems;
    Rules.Validate(&Problems);

    for (const ESkirmishSelectionType Selection : Selections)
    {
        if (!FSkirmishRules::IsValidSelection(Selection)) { Problems.Add(TEXT("The team contains an invalid selection type.")); break; }
    }
    if (CommanderCount() > 1) { Problems.Add(FString::Printf(TEXT("Team has %d Commanders; at most one is allowed."), CommanderCount())); }
    if (OccupiedSlots(Rules) > Rules.MaxCommandSlots)
    {
        Problems.Add(FString::Printf(TEXT("Team uses %d command slots, %d over the maximum of %d."), OccupiedSlots(Rules), OccupiedSlots(Rules) - Rules.MaxCommandSlots, Rules.MaxCommandSlots));
    }
    if (SpentPoints(Rules) > Rules.PointBudget)
    {
        Problems.Add(FString::Printf(TEXT("Team costs %d points, %d over the budget of %d."), SpentPoints(Rules), SpentPoints(Rules) - Rules.PointBudget, Rules.PointBudget));
    }

    const bool bValid = Problems.Num() == 0;
    if (OutProblems) { *OutProblems = MoveTemp(Problems); }
    return bValid;
}

bool FSkirmishTeam::IsReadyForCompetitivePlay(const FSkirmishRules& Rules, TArray<FString>* OutProblems) const
{
    TArray<FString> Problems;
    Validate(Rules, &Problems);

    if (!HasExactlyOneCommander()) { Problems.Add(FString::Printf(TEXT("Competitive play needs exactly 1 Commander; the team has %d."), CommanderCount())); }
    if (OccupiedSlots(Rules) != Rules.MaxCommandSlots)
    {
        Problems.Add(FString::Printf(TEXT("Competitive play needs all %d command slots filled; %d are."), Rules.MaxCommandSlots, OccupiedSlots(Rules)));
    }
    if (SpentPoints(Rules) != Rules.PointBudget)
    {
        Problems.Add(FString::Printf(TEXT("Competitive play needs exactly %d points spent; the team spent %d."), Rules.PointBudget, SpentPoints(Rules)));
    }

    const bool bReady = Problems.Num() == 0;
    if (OutProblems) { *OutProblems = MoveTemp(Problems); }
    return bReady;
}

TArray<FSkirmishRosterEntry> FSkirmishTeam::BuildRoster(const FSkirmishRules& Rules) const
{
    TArray<FSkirmishRosterEntry> Roster;
    for (int32 Index = 0; Index < Selections.Num(); ++Index)
    {
        const ESkirmishSelectionType Type = Selections[Index];
        if (!FSkirmishRules::IsValidSelection(Type)) { continue; }
        const FSkirmishSelectionDefinition& Def = Rules.GetDefinition(Type);
        for (int32 i = 0; i < Def.CharacterCount; ++i)
        {
            FSkirmishRosterEntry Entry;
            Entry.SelectionIndex = Index;
            Entry.Type = Type;
            Entry.Stats = Def.Stats;
            Roster.Add(Entry);
        }
    }
    return Roster;
}

bool FSkirmishTeam::Parse(const FString& Text, const FSkirmishRules& Rules, FSkirmishTeam& OutTeam)
{
    OutTeam = FSkirmishTeam();
    FSkirmishTeam Result;
    TArray<FString> Parts;
    Text.ParseIntoArray(Parts, TEXT(","), true);
    for (const FString& Raw : Parts)
    {
        const FString Part = Raw.TrimStartAndEnd();
        if (Part.Len() < 2) { return false; }
        ESkirmishSelectionType Type;
        switch (FChar::ToUpper(Part[0]))
        {
        case TEXT('S'): Type = ESkirmishSelectionType::SmallGroup; break;
        case TEXT('M'): Type = ESkirmishSelectionType::MediumGroup; break;
        case TEXT('L'): Type = ESkirmishSelectionType::LargeUnit; break;
        case TEXT('C'): Type = ESkirmishSelectionType::Commander; break;
        default: return false;
        }
        const FString Number = Part.Mid(1);
        if (!Number.IsNumeric() || Number.Contains(TEXT("."))) { return false; }
        const int32 Count = FCString::Atoi(*Number);
        if (Count < 0) { return false; }
        for (int32 i = 0; i < Count; ++i)
        {
            if (!Result.TryAdd(Rules, Type)) { return false; }
        }
    }
    OutTeam = MoveTemp(Result);
    return true;
}

FString FSkirmishTeam::ToString() const
{
    const TCHAR Letters[SkirmishSelectionTypeCount] = { TEXT('S'), TEXT('M'), TEXT('L'), TEXT('C') };
    // Commander first, then the groups, matching the examples in the brief.
    const int32 Order[SkirmishSelectionTypeCount] = { 3, 0, 1, 2 };
    TArray<FString> Parts;
    for (const int32 i : Order)
    {
        const int32 Count = CountOf(static_cast<ESkirmishSelectionType>(i));
        if (Count > 0) { Parts.Add(FString::Printf(TEXT("%c%d"), Letters[i], Count)); }
    }
    return FString::Join(Parts, TEXT(","));
}
