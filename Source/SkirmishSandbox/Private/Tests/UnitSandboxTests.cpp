#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArmyRulesSettings.h"
#include "SandboxUnitTest.h"

#define UNIT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Unit." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

UNIT_TEST(FUnitParseTest, "Parse")
bool FUnitParseTest::RunTest(const FString&)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FSandboxTestSetup Setup;
    TArray<FString> Warnings;
    TestTrue(TEXT("full line"), ParseSandboxTest(TEXT("-SandboxUnit=Dwarves:Berserkers -SandboxFoe=Orcs:Warriors -SandboxFoeMoves=no -SandboxFoeAttacks=no"), Rules, Setup, Warnings));
    TestEqual(TEXT("no warnings"), Warnings.Num(), 0);
    TestEqual(TEXT("unit"), Setup.Unit, FName(TEXT("Berserkers")));
    TestTrue(TEXT("foe army"), Setup.FoeArmy.IsSet() && Setup.FoeArmy.GetValue() == ESandboxArmy::OrcsAndGoblins);
    TestEqual(TEXT("foe unit"), Setup.FoeUnit, FName(TEXT("Warriors")));
    TestTrue(TEXT("moves"), Setup.Moves == ESandboxMove::No);
    TestTrue(TEXT("attacks"), Setup.Attacks == ESandboxChoice::No);
    TestEqual(TEXT("foes random"), Setup.Foes, 0);
    TestFalse(TEXT("controlled"), Setup.bReleased);

    Warnings.Reset();
    TestTrue(TEXT("commander"), ParseSandboxTest(TEXT("-SandboxUnit=dwarves:commander -SandboxControl=free -SandboxFoeMoves=advance -SandboxFoes=2 -SandboxFoe=Orcs:Any"), Rules, Setup, Warnings));
    TestEqual(TEXT("commander id"), Setup.Unit, FName(TEXT("Commander")));
    TestTrue(TEXT("released"), Setup.bReleased);
    TestTrue(TEXT("advance"), Setup.Moves == ESandboxMove::Advance);
    TestEqual(TEXT("two"), Setup.Foes, 2);
    TestTrue(TEXT("any"), Setup.FoeUnit.IsNone());

    Warnings.Reset();
    TestFalse(TEXT("no unit flag"), ParseSandboxTest(TEXT("-SandboxFoes=2"), Rules, Setup, Warnings));
    TestEqual(TEXT("and no warning"), Warnings.Num(), 0);
    TestFalse(TEXT("not in game"), ParseSandboxTest(TEXT("-SandboxUnit=Dwarves:Guards"), Rules, Setup, Warnings));
    TestEqual(TEXT("one warning"), Warnings.Num(), 1);

    Warnings.Reset();
    TestTrue(TEXT("bad values"), ParseSandboxTest(TEXT("-SandboxUnit=Dwarves:Berserkers -SandboxFoe=Trolls:Warriors -SandboxFoes=7 -SandboxFoeMoves=maybe"), Rules, Setup, Warnings));
    TestEqual(TEXT("three warnings"), Warnings.Num(), 3);
    TestFalse(TEXT("foe army unset"), Setup.FoeArmy.IsSet());
    TestTrue(TEXT("foe unit any"), Setup.FoeUnit.IsNone());
    TestEqual(TEXT("count random"), Setup.Foes, 0);
    TestTrue(TEXT("moves random"), Setup.Moves == ESandboxMove::Random);
    return true;
}

UNIT_TEST(FUnitRollTest, "Roll")
bool FUnitRollTest::RunTest(const FString&)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    TSet<int32> Counts;
    TSet<uint8> Moves;
    TSet<bool> Attacks;
    for (int32 Seed = 0; Seed < 200; ++Seed)
    {
        FRandomStream Stream(Seed);
        const FSandboxTestFight Fight = RollSandboxTest(FSandboxTestSetup(), Rules, Stream);
        TestEqual(TEXT("my unit"), Fight.Unit.Id, FName(TEXT("Berserkers")));
        Counts.Add(Fight.Foes.Num());
        TestTrue(TEXT("never elves"), Fight.FoeArmy != ESandboxArmy::Elves);
        for (const FSandboxFoe& Foe : Fight.Foes)
        {
            TestTrue(TEXT("in game"), Foe.Unit.bInGame);
            TestTrue(TEXT("never a commander"), Foe.Unit.Role != EArmyRole::Commander);
            TestTrue(TEXT("move rolled"), Foe.Move != ESandboxMove::Random);
            Moves.Add(static_cast<uint8>(Foe.Move));
            Attacks.Add(Foe.bAttacks);
        }
    }
    TestTrue(TEXT("one to three"), Counts.Num() == 3 && Counts.Contains(1) && Counts.Contains(2) && Counts.Contains(3));
    TestEqual(TEXT("all moves seen"), Moves.Num(), 3);
    TestEqual(TEXT("both attack choices"), Attacks.Num(), 2);

    FSandboxTestSetup Fixed;
    Fixed.Foes = 2;
    Fixed.FoeArmy = ESandboxArmy::OrcsAndGoblins;
    Fixed.FoeUnit = TEXT("Commander");
    Fixed.Moves = ESandboxMove::No;
    Fixed.Attacks = ESandboxChoice::Yes;
    FRandomStream Stream(1);
    const FSandboxTestFight Fight = RollSandboxTest(Fixed, Rules, Stream);
    TestEqual(TEXT("two"), Fight.Foes.Num(), 2);
    for (const FSandboxFoe& Foe : Fight.Foes)
    {
        TestEqual(TEXT("orc commander"), Foe.Unit.Name, FString(TEXT("Orc Commander")));
        TestTrue(TEXT("as asked"), Foe.Move == ESandboxMove::No && Foe.bAttacks);
    }
    return true;
}

#endif
