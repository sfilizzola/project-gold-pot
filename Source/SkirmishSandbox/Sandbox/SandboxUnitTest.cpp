#include "Sandbox/SandboxUnitTest.h"

namespace
{
    const FName CommanderId(TEXT("Commander"));

    // The armies the sandbox can field: those that offer something.
    TArray<const FArmyList*> FieldableArmies(const FArmyRules& Rules)
    {
        TArray<const FArmyList*> Lists;
        for (const FArmyList& List : Rules.Armies) { if (List.Offered().Num() > 0) { Lists.Add(&List); } }
        return Lists;
    }

    bool ParseArmy(const FString& Name, const FArmyRules& Rules, ESkirmishArmy& Out)
    {
        for (const FArmyList* List : FieldableArmies(Rules))
        {
            if (Name.Equals(LexToString(List->Army), ESearchCase::IgnoreCase))
            {
                Out = List->Army;
                return true;
            }
        }
        return false;
    }

    // The value of Switch up to the next space.
    bool ReadFlag(const TCHAR* CommandLine, const TCHAR* Switch, FString& Out)
    {
        if (!FParse::Value(CommandLine, Switch, Out, /*bShouldStopOnSeparator=*/ false)) { return false; }
        int32 Space = INDEX_NONE;
        if (Out.FindChar(TEXT(' '), Space)) { Out.LeftInline(Space); }
        return true;
    }
}

const FArmyUnitType* SandboxFindUnit(const FArmyRules& Rules, ESkirmishArmy Army, FName Id)
{
    const FArmyList* List = Rules.FindList(Army);
    if (!List || List->Offered().Num() == 0) { return nullptr; }
    if (Id == CommanderId) { return Rules.FindCommander(Army); }
    const FArmyUnitType* Unit = Rules.FindUnit(Army, Id);
    return Unit && Unit->bInGame ? Unit : nullptr;
}

FSandboxTestFight RollSandboxTest(const FSandboxTestSetup& Setup, const FArmyRules& Rules, FRandomStream& Stream)
{
    FSandboxTestFight Fight;
    Fight.Army = Setup.Army;
    Fight.bReleased = Setup.bReleased;
    if (const FArmyUnitType* Unit = SandboxFindUnit(Rules, Setup.Army, Setup.Unit)) { Fight.Unit = *Unit; }

    const TArray<const FArmyList*> Armies = FieldableArmies(Rules);
    if (Armies.IsEmpty()) { return Fight; }
    Fight.FoeArmy = Setup.FoeArmy.IsSet() ? Setup.FoeArmy.GetValue() : Armies[Stream.RandRange(0, Armies.Num() - 1)]->Army;
    const FArmyList* List = Rules.FindList(Fight.FoeArmy);
    const TArray<const FArmyUnitType*> Offered = List ? List->Offered() : TArray<const FArmyUnitType*>();
    const FArmyUnitType* Picked = Setup.FoeUnit.IsNone() ? nullptr : SandboxFindUnit(Rules, Fight.FoeArmy, Setup.FoeUnit);
    if (!Picked && Offered.IsEmpty()) { return Fight; }

    const int32 Count = Setup.Foes > 0 ? FMath::Min(Setup.Foes, 3) : Stream.RandRange(1, 3);
    for (int32 i = 0; i < Count; ++i)
    {
        FSandboxFoe& Foe = Fight.Foes.AddDefaulted_GetRef();
        Foe.Unit = Picked ? *Picked : *Offered[Stream.RandRange(0, Offered.Num() - 1)];
        Foe.Move = Setup.Moves != ESandboxMove::Random ? Setup.Moves : static_cast<ESandboxMove>(Stream.RandRange(1, 3));
        Foe.bAttacks = Setup.Attacks == ESandboxChoice::Random ? Stream.RandRange(0, 1) == 1 : Setup.Attacks == ESandboxChoice::Yes;
    }
    return Fight;
}

bool ParseSandboxTest(const TCHAR* CommandLine, const FArmyRules& Rules, FSandboxTestSetup& Out, TArray<FString>& OutWarnings)
{
    Out = FSandboxTestSetup();
    FString Text;
    const auto Warn = [&OutWarnings](const TCHAR* Switch, const FString& Value, const TCHAR* Wanted)
    {
        OutWarnings.Add(FString::Printf(TEXT("Ignoring %s%s: %s."), Switch, *Value, Wanted));
    };

    if (!ReadFlag(CommandLine, TEXT("SandboxUnit="), Text)) { return false; }
    FString ArmyName, UnitName;
    ESkirmishArmy Army = ESkirmishArmy::Dwarves;
    if (!Text.Split(TEXT(":"), &ArmyName, &UnitName) || !ParseArmy(ArmyName, Rules, Army) || !SandboxFindUnit(Rules, Army, FName(*UnitName)))
    {
        Warn(TEXT("-SandboxUnit="), Text, TEXT("not an Army and a Unit type in the game, such as Dwarves:Berserkers"));
        return false;
    }
    Out.Army = Army;
    Out.Unit = SandboxFindUnit(Rules, Army, FName(*UnitName))->Id;

    if (ReadFlag(CommandLine, TEXT("SandboxFoe="), Text))
    {
        if (Text.Split(TEXT(":"), &ArmyName, &UnitName) && ParseArmy(ArmyName, Rules, Army)
            && (UnitName.Equals(TEXT("Any"), ESearchCase::IgnoreCase) || SandboxFindUnit(Rules, Army, FName(*UnitName))))
        {
            Out.FoeArmy = Army;
            if (!UnitName.Equals(TEXT("Any"), ESearchCase::IgnoreCase)) { Out.FoeUnit = SandboxFindUnit(Rules, Army, FName(*UnitName))->Id; }
        }
        else { Warn(TEXT("-SandboxFoe="), Text, TEXT("not an Army and a Unit type in the game, or Any")); }
    }
    if (ReadFlag(CommandLine, TEXT("SandboxFoes="), Text))
    {
        if (Text == TEXT("1") || Text == TEXT("2") || Text == TEXT("3")) { Out.Foes = FCString::Atoi(*Text); }
        else { Warn(TEXT("-SandboxFoes="), Text, TEXT("not 1, 2 or 3")); }
    }
    if (ReadFlag(CommandLine, TEXT("SandboxFoeMoves="), Text))
    {
        if (Text.Equals(TEXT("no"), ESearchCase::IgnoreCase)) { Out.Moves = ESandboxMove::No; }
        else if (Text.Equals(TEXT("patrol"), ESearchCase::IgnoreCase)) { Out.Moves = ESandboxMove::Patrol; }
        else if (Text.Equals(TEXT("advance"), ESearchCase::IgnoreCase)) { Out.Moves = ESandboxMove::Advance; }
        else { Warn(TEXT("-SandboxFoeMoves="), Text, TEXT("not no, patrol or advance")); }
    }
    if (ReadFlag(CommandLine, TEXT("SandboxFoeAttacks="), Text))
    {
        if (Text.Equals(TEXT("yes"), ESearchCase::IgnoreCase)) { Out.Attacks = ESandboxChoice::Yes; }
        else if (Text.Equals(TEXT("no"), ESearchCase::IgnoreCase)) { Out.Attacks = ESandboxChoice::No; }
        else { Warn(TEXT("-SandboxFoeAttacks="), Text, TEXT("not yes or no")); }
    }
    if (ReadFlag(CommandLine, TEXT("SandboxControl="), Text))
    {
        if (Text.Equals(TEXT("free"), ESearchCase::IgnoreCase)) { Out.bReleased = true; }
        else if (!Text.Equals(TEXT("you"), ESearchCase::IgnoreCase)) { Warn(TEXT("-SandboxControl="), Text, TEXT("not you or free")); }
    }
    return true;
}

void CycleSandboxSetup(FSandboxTestSetup& Setup, ESandboxField Field, int32 Step, const FArmyRules& Rules)
{
    const auto Wrap = [Step](int32 Value, int32 Count) { return Count > 0 ? ((Value + Step) % Count + Count) % Count : 0; };
    const TArray<const FArmyList*> Armies = FieldableArmies(Rules);
    const auto IndexOfArmy = [&Armies](ESkirmishArmy Army) { return Armies.IndexOfByPredicate([Army](const FArmyList* List) { return List->Army == Army; }); };
    // The Commander, then what the army offers.
    const auto Units = [&Rules](ESkirmishArmy Army)
    {
        TArray<FName> Ids{ CommanderId };
        if (const FArmyList* List = Rules.FindList(Army))
        {
            for (const FArmyUnitType* Unit : List->Offered()) { Ids.Add(Unit->Id); }
        }
        return Ids;
    };
    switch (Field)
    {
    case ESandboxField::Army:
    {
        if (Armies.IsEmpty()) { break; }
        Setup.Army = Armies[Wrap(IndexOfArmy(Setup.Army), Armies.Num())]->Army;
        const TArray<FName> Ids = Units(Setup.Army);
        Setup.Unit = Ids[Ids.Num() > 1 ? 1 : 0];
        break;
    }
    case ESandboxField::Unit:
    {
        const TArray<FName> Ids = Units(Setup.Army);
        Setup.Unit = Ids[Wrap(Ids.IndexOfByKey(Setup.Unit), Ids.Num())];
        break;
    }
    case ESandboxField::FoeArmy:
    {
        // Random first, then the armies.
        const int32 Now = Setup.FoeArmy.IsSet() ? IndexOfArmy(Setup.FoeArmy.GetValue()) + 1 : 0;
        const int32 Next = Wrap(Now, Armies.Num() + 1);
        if (Next == 0) { Setup.FoeArmy.Reset(); }
        else { Setup.FoeArmy = Armies[Next - 1]->Army; }
        Setup.FoeUnit = NAME_None;
        break;
    }
    case ESandboxField::FoeUnit:
    {
        // A random army has no units to choose from.
        if (!Setup.FoeArmy.IsSet()) { Setup.FoeUnit = NAME_None; break; }
        TArray<FName> Ids = Units(Setup.FoeArmy.GetValue());
        Ids.Insert(NAME_None, 0);
        Setup.FoeUnit = Ids[Wrap(Ids.IndexOfByKey(Setup.FoeUnit), Ids.Num())];
        break;
    }
    case ESandboxField::Foes: Setup.Foes = Wrap(Setup.Foes, 4); break;
    case ESandboxField::Moves: Setup.Moves = static_cast<ESandboxMove>(Wrap(static_cast<int32>(Setup.Moves), 4)); break;
    case ESandboxField::Attacks: Setup.Attacks = static_cast<ESandboxChoice>(Wrap(static_cast<int32>(Setup.Attacks), 3)); break;
    case ESandboxField::Control: Setup.bReleased = !Setup.bReleased; break;
    }
}
