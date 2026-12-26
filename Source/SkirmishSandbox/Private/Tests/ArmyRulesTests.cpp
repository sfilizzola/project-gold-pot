#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArmyRules.h"

// Army rules are pure data, so these tests need no world.

#define ARMY_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_TEST(FArmyDefaultsTest, "DefaultsMatchTheSpec")
bool FArmyDefaultsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    TestTrue(TEXT("valid"), Rules.Validate());
    TestEqual(TEXT("total"), Rules.TotalPoints, 1200);
    TestEqual(TEXT("groups"), Rules.MaxGroups, 8);
    for (const ESandboxArmy Army : { ESandboxArmy::Dwarves, ESandboxArmy::OrcsAndGoblins, ESandboxArmy::Elves })
    {
        TestEqual(TEXT("unit types"), Rules.FindList(Army)->Units.Num(), 11);
        TestEqual(TEXT("marksmen cost"), Rules.FindUnit(Army, "Marksmen")->Cost, 200);
        TestEqual(TEXT("marksmen range"), Rules.FindUnit(Army, "Marksmen")->Stats.Range, 5);
        TestEqual(TEXT("marksmen sight"), Rules.FindUnit(Army, "Marksmen")->Stats.Sight, 2);
        TestEqual(TEXT("elite brute"), Rules.FindUnit(Army, "EliteBrute")->Cost, 300);
        TestNull(TEXT("commander is not bought"), Rules.FindUnit(Army, "Commander"));
    }
    TestEqual(TEXT("dwarf commander"), Rules.FindCommander(ESandboxArmy::Dwarves)->Cost, 300);
    TestEqual(TEXT("orc commander"), Rules.FindCommander(ESandboxArmy::OrcsAndGoblins)->Cost, 200);
    TestEqual(TEXT("elf commander sight"), Rules.FindCommander(ESandboxArmy::Elves)->Stats.Sight, 4);
    TestTrue(TEXT("guards weaken"), FArmyRules::Weakens(EArmyRole::Guards));
    TestFalse(TEXT("brute does not"), FArmyRules::Weakens(EArmyRole::Brute));
    TestFalse(TEXT("commander does not"), FArmyRules::Weakens(EArmyRole::Commander));
    return true;
}

ARMY_TEST(FArmyBadRulesTest, "ValidationFindsBadEdits")
bool FArmyBadRulesTest::RunTest(const FString&)
{
    auto Fails = [this](const TCHAR* What, TFunctionRef<void(FArmyRules&)> Edit)
    {
        FArmyRules Rules;
        Edit(Rules);
        TArray<FString> Problems;
        TestFalse(What, Rules.Validate(&Problems));
        TestTrue(What, Problems.Num() > 0);
    };
    Fails(TEXT("stat over 5"), [](FArmyRules& R) { R.Armies[0].Units[0].Stats.Melee = 6; });
    Fails(TEXT("free unit"), [](FArmyRules& R) { R.Armies[0].Units[0].Cost = 0; });
    Fails(TEXT("repeated id"), [](FArmyRules& R) { R.Armies[0].Units[1].Id = R.Armies[0].Units[0].Id; });
    Fails(TEXT("no commander"), [](FArmyRules& R) { R.Armies[0].Commanders.Empty(); });
    Fails(TEXT("army without a list"), [](FArmyRules& R) { R.Armies.RemoveAt(2); });
    Fails(TEXT("role with nothing to buy"), [](FArmyRules& R)
    {
        R.Armies[0].Units.RemoveAll([](const FArmyUnitType& U) { return U.Role == EArmyRole::Riders; });
    });
    FArmyRules Changed;
    Changed.Armies[0].Units[0].Cost = 150;
    TestTrue(TEXT("a 150 price is allowed"), Changed.Validate());
    return true;
}

#endif
