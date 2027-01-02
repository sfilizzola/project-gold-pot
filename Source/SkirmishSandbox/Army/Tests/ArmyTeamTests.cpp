#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Army/ArmyTeam.h"

// Army rules are pure data, so these tests need no world.

#define ARMY_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_TEST(FArmyComposeTest, "ComposingSpendsTheAllowance")
bool FArmyComposeTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;                                        // Dwarves
    TestEqual(TEXT("dwarves see"), Team.Allowance(Rules), 900);
    TestEqual(TEXT("commander already there"), Team.NumGroups(), 1);
    TestTrue(TEXT("commander alone is valid"), Team.Validate(Rules));
    for (int32 i = 0; i < 2; ++i) { TestTrue(TEXT("add brute"), Team.TryAdd(Rules, "EliteBrute")); }
    TestEqual(TEXT("left unspent"), Team.Remaining(Rules), 300);
    TestTrue(TEXT("unspent points are fine"), Team.Validate(Rules));
    TestTrue(TEXT("any number of copies"), Team.TryAdd(Rules, "EliteBrute"));
    TestTrue(TEXT("over"), Team.CheckAdd(Rules, "Guards") == EArmyAddResult::OverBudget);
    const TArray<FArmyUnitType> Groups = Team.BuildGroups(Rules);
    TestEqual(TEXT("groups"), Groups.Num(), 4);
    TestTrue(TEXT("commander first"), Groups[0].Role == EArmyRole::Commander);
    TestTrue(TEXT("remove"), Team.Remove("EliteBrute"));
    TestEqual(TEXT("300 back"), Team.Remaining(Rules), 300);
    return true;
}

ARMY_TEST(FArmySlotsTest, "EightGroupsAtMost")
bool FArmySlotsTest::RunTest(const FString&)
{
    FArmyRules Rules;
    Rules.TotalPoints = 2000;
    FArmyTeam Team;
    for (int32 i = 0; i < 7; ++i) { TestTrue(TEXT("add"), Team.TryAdd(Rules, "Guards")); }
    TestTrue(TEXT("full"), Team.CheckAdd(Rules, "Guards") == EArmyAddResult::NoFreeSlot);
    return true;
}

ARMY_TEST(FArmyRefusalsTest, "RefusesWhatItCannotField")
bool FArmyRefusalsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;
    TestFalse(TEXT("commander cannot be bought"), Team.TryAdd(Rules, "Commander"));
    TestFalse(TEXT("commander cannot be removed"), Team.Remove("Commander"));
    TestTrue(TEXT("unknown"), Team.CheckAdd(Rules, "Dragons") == EArmyAddResult::UnknownUnit);

    TestTrue(TEXT("add"), Team.TryAdd(Rules, "Guards"));
    Team.SetArmy(ESkirmishArmy::Dwarves);
    TestEqual(TEXT("same army keeps them"), Team.Units.Num(), 1);
    Team.SetArmy(ESkirmishArmy::Elves);
    TestEqual(TEXT("new army starts empty"), Team.Units.Num(), 0);

    FArmyTeam Stale;
    Stale.Units.Add("OldGuards");
    TestFalse(TEXT("stale id invalid"), Stale.Validate(Rules));
    TestEqual(TEXT("stale id costs nothing"), Stale.Spent(Rules), 0);
    TestEqual(TEXT("stale id not fielded"), Stale.BuildGroups(Rules).Num(), 1);
    return true;
}

ARMY_TEST(FArmyTextTest, "TeamTextRoundTrips")
bool FArmyTextTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;
    TestTrue(TEXT("parse"), FArmyTeam::Parse(TEXT("elves:Marksmen, Guards"), Rules, Team));
    TestTrue(TEXT("army"), Team.Army == ESkirmishArmy::Elves);
    TestEqual(TEXT("round trip"), Team.ToString(), FString(TEXT("Elves:Marksmen,Guards")));
    TestTrue(TEXT("berserkers"), FArmyTeam::Parse(TEXT("Dwarves:Berserkers"), Rules, Team));
    TestTrue(TEXT("commander only"), FArmyTeam::Parse(TEXT("Orcs:"), Rules, Team));
    TestEqual(TEXT("one group"), Team.NumGroups(), 1);
    for (const TCHAR* Bad : { TEXT(""), TEXT("Guards"), TEXT("Humans:Guards"), TEXT("Elves:Dragons"),
        TEXT("Elves:Commander"), TEXT("Dwarves:EliteBrute,EliteBrute,EliteBrute,Guards") })
    {
        Team.Army = ESkirmishArmy::Elves;
        Team.Units.Add("Guards");
        TestFalse(Bad, FArmyTeam::Parse(Bad, Rules, Team));
        TestEqual(Bad, Team.Units.Num(), 0);
    }
    return true;
}

ARMY_TEST(FArmyOfferedTest, "OfferedUnits")
bool FArmyOfferedTest::RunTest(const FString&)
{
    // First version: no Elite types, and nothing that has no model of its own.
    const FArmyRules Rules;
    const auto Offered = [&Rules](ESkirmishArmy Army)
    {
        TArray<FString> Ids;
        for (const FArmyUnitType* Unit : Rules.FindList(Army)->Offered()) { Ids.Add(Unit->Id.ToString()); }
        return FString::Join(Ids, TEXT(","));
    };
    TestEqual(TEXT("dwarves"), Offered(ESkirmishArmy::Dwarves), FString(TEXT("Guards,Warriors,Berserkers,Marksmen,Pathfinders,Riders,Brute")));
    TestEqual(TEXT("orcs"), Offered(ESkirmishArmy::OrcsAndGoblins), FString(TEXT("Guards,Warriors,Archers,Marksmen,Pathfinders,Riders,Brute")));
    TestEqual(TEXT("elves"), Offered(ESkirmishArmy::Elves), FString(TEXT("Warriors,Archers,Marksmen,Pathfinders,Brute")));
    return true;
}

ARMY_TEST(FArmyRandomTeamTest, "RandomTeam")
bool FArmyRandomTeamTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    TSet<ESkirmishArmy> Seen;
    for (int32 Seed = 0; Seed < 200; ++Seed)
    {
        FRandomStream Stream(Seed);
        const FArmyTeam Team = ArmyRandomTeam(Rules, Stream);
        Seen.Add(Team.Army);
        TestTrue(TEXT("valid"), Team.Validate(Rules));
        for (const FArmyUnitType* Unit : Rules.FindList(Team.Army)->Offered())
        {
            TestTrue(TEXT("nothing left to buy"), Team.CheckAdd(Rules, Unit->Id) != EArmyAddResult::Ok);
        }
        for (const FName Id : Team.Units) { TestTrue(TEXT("only what is offered"), Rules.FindUnit(Team.Army, Id)->bInGame); }
        FRandomStream Again(Seed);
        TestEqual(TEXT("same seed, same Team"), ArmyRandomTeam(Rules, Again).ToString(), Team.ToString());
    }
    TestEqual(TEXT("every offered Army appears"), Seen.Num(), 3);
    return true;
}

#endif
