#include "Match/SkirmishFieldComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Army/ArmyRulesSettings.h"
#include "Sandbox/SandboxUnitTest.h"
#include "Map/GeneratedMap.h"
#include "TestSupport/SkirmishTestWorld.h"
#include "Sandbox/TestCourse.h"
#include "Player/SkirmishMenu.h"

#define UNIT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Sandbox.Unit." Name, \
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
    TestTrue(TEXT("foe army"), Setup.FoeArmy.IsSet() && Setup.FoeArmy.GetValue() == ESkirmishArmy::OrcsAndGoblins);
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
    TestTrue(TEXT("new guards and riders"), ParseSandboxTest(TEXT("-SandboxUnit=Dwarves:Guards -SandboxFoe=Orcs:Riders"), Rules, Setup, Warnings));
    TestTrue(TEXT("new brute and guards"), ParseSandboxTest(TEXT("-SandboxUnit=Dwarves:Brute -SandboxFoe=Orcs:Guards"), Rules, Setup, Warnings));
    TestEqual(TEXT("all four available"), Warnings.Num(), 0);
    TestFalse(TEXT("not in game"), ParseSandboxTest(TEXT("-SandboxUnit=Dwarves:EliteGuards"), Rules, Setup, Warnings));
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
    TSet<ESkirmishArmy> Armies;
    for (int32 Seed = 0; Seed < 200; ++Seed)
    {
        FRandomStream Stream(Seed);
        const FSandboxTestFight Fight = RollSandboxTest(FSandboxTestSetup(), Rules, Stream);
        TestEqual(TEXT("my unit"), Fight.Unit.Id, FName(TEXT("Berserkers")));
        Counts.Add(Fight.Foes.Num());
        Armies.Add(Fight.FoeArmy);
        for (const FSandboxFoe& Foe : Fight.Foes)
        {
            TestTrue(TEXT("in game"), Foe.Unit.bInGame);
            TestTrue(TEXT("never a commander"), Foe.Unit.Role != EArmyRole::Commander);
            TestTrue(TEXT("move rolled"), Foe.Move != ESandboxMove::Random);
            Moves.Add(static_cast<uint8>(Foe.Move));
            Attacks.Add(Foe.bAttacks);
        }
    }
    TestEqual(TEXT("all three armies seen"), Armies.Num(), 3);
    TestTrue(TEXT("one to three"), Counts.Num() == 3 && Counts.Contains(1) && Counts.Contains(2) && Counts.Contains(3));
    TestEqual(TEXT("all moves seen"), Moves.Num(), 3);
    TestEqual(TEXT("both attack choices"), Attacks.Num(), 2);

    FSandboxTestSetup Fixed;
    Fixed.Foes = 2;
    Fixed.FoeArmy = ESkirmishArmy::OrcsAndGoblins;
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

UNIT_TEST(FUnitCourseTest, "Course")
bool FUnitCourseTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    const FMapPlan Plan = PlanTestCourse(Rules);
    const FMapPlan Again = PlanTestCourse(Rules);
    TestEqual(TEXT("50 m"), Plan.SizeCm, 5000.f);
    TestTrue(TEXT("connected"), IsFullyConnected(Plan));
    TestTrue(TEXT("same every call"), Plan.Objects == Again.Objects && Plan.Heights == Again.Heights && Plan.Flags == Again.Flags);
    TestFalse(TEXT("start open"), (Plan.FlagsAt(TestCourseStart()) & (Cell_Blocked | Cell_Forest)) != 0);
    for (int32 Count = 1; Count <= 3; ++Count)
    {
        for (int32 i = 0; i < Count; ++i) { TestFalse(TEXT("foe spot open"), (Plan.FlagsAt(TestCourseFoeSpot(i, Count)) & (Cell_Blocked | Cell_Forest)) != 0); }
    }
    const uint8 ForestCell = Plan.FlagsAt(FVector2D(850, -900));
    TestTrue(TEXT("sandbox forest is Cell_Forest | Cell_Slow and not blocked"),
        (ForestCell & Cell_Forest) != 0 && (ForestCell & Cell_Slow) != 0 && (ForestCell & Cell_Blocked) == 0);
    int32 ForestTrees = 0, Logs = 0, Pines = 0;
    for (const FMapObject& Object : Plan.Objects)
    {
        ForestTrees += Object.Kind == EMapObjectKind::ForestTree ? 1 : 0;
        Logs += Object.Kind == EMapObjectKind::FallenLog ? 1 : 0;
        Pines += Object.Kind == EMapObjectKind::Pine ? 1 : 0;
    }
    TestTrue(TEXT("sandbox forest has ForestTrees"), ForestTrees >= 10);
    TestTrue(TEXT("sandbox forest has FallenLogs"), Logs >= 3);
    TestEqual(TEXT("sandbox has no solid Pines"), Pines, 0);
    TestTrue(TEXT("water"), Plan.Flags.ContainsByPredicate([](uint8 Cell) { return (Cell & Cell_Water) != 0; }));
    TestTrue(TEXT("slow ground"), Plan.Flags.ContainsByPredicate([](uint8 Cell) { return (Cell & Cell_Slow) != 0; }));
    TestTrue(TEXT("hill"), Plan.HeightAt(FVector2D(1500, 1900)) >= 190.f);
    return true;
}

UNIT_TEST(FUnitCourseSightTest, "CourseSight")
bool FUnitCourseSightTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->ClearCharacters();
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    Map->Build(PlanTestCourse(UMapGenSettings::GetRules()), UMapGenSettings::GetRules());
    Skirmish.Tick(2);
    const auto Blocked = [&](const FVector2D& From, const FVector2D& To)
    {
        FHitResult Hit;
        return Skirmish.World->LineTraceSingleByChannel(Hit, Map->GroundPoint(From) + FVector(0, 0, 150), Map->GroundPoint(To) + FVector(0, 0, 150), ECC_Visibility);
    };
    TestTrue(TEXT("the wall hides the middle"), Blocked(TestCourseStart(), TestCourseFoeSpot(0, 1)));
    TestFalse(TEXT("west spot seen"), Blocked(TestCourseStart(), TestCourseFoeSpot(0, 2)));
    TestFalse(TEXT("east spot seen"), Blocked(TestCourseStart(), TestCourseFoeSpot(1, 2)));
    return true;
}

UNIT_TEST(FUnitCycleTest, "Cycle")
bool FUnitCycleTest::RunTest(const FString&)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FSandboxTestSetup S;
    const auto Next = [&](ESandboxField Field, int32 Step = 1) { CycleSandboxSetup(S, Field, Step, Rules); };

    Next(ESandboxField::Army);
    TestTrue(TEXT("Orcs"), S.Army == ESkirmishArmy::OrcsAndGoblins);
    TestTrue(TEXT("its first unit"), S.Unit == Rules.FindList(S.Army)->Offered()[0]->Id);
    Next(ESandboxField::Army);
    TestTrue(TEXT("Elves"), S.Army == ESkirmishArmy::Elves);
    TestTrue(TEXT("its first unit"), S.Unit == Rules.FindList(S.Army)->Offered()[0]->Id);
    Next(ESandboxField::Army);
    TestTrue(TEXT("back to Dwarves"), S.Army == ESkirmishArmy::Dwarves);

    // Every unit and the Commander, then round again.
    const FName First = S.Unit;
    const int32 Units = Rules.FindList(S.Army)->Offered().Num() + 1;
    bool bCommander = false;
    for (int32 i = 0; i < Units; ++i)
    {
        Next(ESandboxField::Unit);
        bCommander |= S.Unit == FName(TEXT("Commander"));
        TestNotNull(TEXT("can be fielded"), SandboxFindUnit(Rules, S.Army, S.Unit));
    }
    TestTrue(TEXT("Commander offered"), bCommander);
    TestTrue(TEXT("back to the first"), S.Unit == First);

    for (const int32 Expected : { 1, 2, 3, 0 }) { Next(ESandboxField::Foes); TestEqual(TEXT("foes"), S.Foes, Expected); }
    Next(ESandboxField::Foes, -1);
    TestEqual(TEXT("backwards"), S.Foes, 3);

    Next(ESandboxField::FoeUnit);
    TestTrue(TEXT("no unit for a random army"), S.FoeUnit.IsNone());
    Next(ESandboxField::FoeArmy);
    TestTrue(TEXT("Dwarf foes"), S.FoeArmy == ESkirmishArmy::Dwarves && S.FoeUnit.IsNone());
    Next(ESandboxField::FoeUnit);
    TestFalse(TEXT("a unit"), S.FoeUnit.IsNone());
    Next(ESandboxField::FoeArmy);
    TestTrue(TEXT("Orc foes, any"), S.FoeArmy == ESkirmishArmy::OrcsAndGoblins && S.FoeUnit.IsNone());
    Next(ESandboxField::FoeArmy);
    TestTrue(TEXT("Elf foes, any"), S.FoeArmy == ESkirmishArmy::Elves && S.FoeUnit.IsNone());
    Next(ESandboxField::FoeArmy);
    TestTrue(TEXT("random again"), !S.FoeArmy.IsSet() && S.FoeUnit.IsNone());

    for (const ESandboxMove Move : { ESandboxMove::No, ESandboxMove::Patrol, ESandboxMove::Advance, ESandboxMove::Random })
    {
        Next(ESandboxField::Moves);
        TestTrue(TEXT("moves"), S.Moves == Move);
    }
    for (const ESandboxChoice Choice : { ESandboxChoice::Yes, ESandboxChoice::No, ESandboxChoice::Random })
    {
        Next(ESandboxField::Attacks);
        TestTrue(TEXT("attacks"), S.Attacks == Choice);
    }
    Next(ESandboxField::Control);
    TestTrue(TEXT("on its own"), S.bReleased);
    Next(ESandboxField::Control);
    TestFalse(TEXT("you"), S.bReleased);
    return true;
}

#endif
