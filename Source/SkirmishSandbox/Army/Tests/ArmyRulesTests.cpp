#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Army/ArmyRules.h"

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
    for (const ESkirmishArmy Army : { ESkirmishArmy::Dwarves, ESkirmishArmy::OrcsAndGoblins, ESkirmishArmy::Elves })
    {
        TestEqual(TEXT("unit types"), Rules.FindList(Army)->Units.Num(), 11);
        TestEqual(TEXT("marksmen cost"), Rules.FindUnit(Army, "Marksmen")->Cost, 200);
        TestEqual(TEXT("marksmen range"), Rules.FindUnit(Army, "Marksmen")->Stats.Range, 5);
        TestEqual(TEXT("marksmen sight"), Rules.FindUnit(Army, "Marksmen")->Stats.Sight, 2);
        TestEqual(TEXT("elite brute"), Rules.FindUnit(Army, "EliteBrute")->Cost, 300);
        TestNull(TEXT("commander is not bought"), Rules.FindUnit(Army, "Commander"));
    }
    TestEqual(TEXT("dwarf commander"), Rules.FindCommander(ESkirmishArmy::Dwarves)->Cost, 300);
    TestEqual(TEXT("orc commander"), Rules.FindCommander(ESkirmishArmy::OrcsAndGoblins)->Cost, 200);
    TestEqual(TEXT("elf commander sight"), Rules.FindCommander(ESkirmishArmy::Elves)->Stats.Sight, 4);
    TestEqual(TEXT("health per point"), Rules.Combat.HealthPerPoint, 280);
    TestEqual(TEXT("damage per point"), Rules.Combat.DamagePerPoint, 15);
    TestEqual(TEXT("defense"), Rules.Combat.DefensePercentPerPoint, 10);
    TestEqual(TEXT("side"), Rules.Combat.SidePercent, 25);
    TestEqual(TEXT("rear"), Rules.Combat.RearPercent, 30);
    TestEqual(TEXT("higher"), Rules.Combat.HigherGroundPercent, 25);
    TestEqual(TEXT("trees"), Rules.Combat.TreeCoverPercent, 25);
    TestEqual(TEXT("sight scale"), Rules.Sight.SightMetresPerPoint, 6);
    TestEqual(TEXT("range scale"), Rules.Sight.RangeMetresPerPoint, 5);
    TestEqual(TEXT("tree concealment"), Rules.Sight.TreeConcealPercent, 66);
    TestEqual(TEXT("higher sight"), Rules.Sight.HigherGroundPercent, 25);
    TestEqual(TEXT("reveal"), Rules.Sight.RevealSeconds, 3.f);
    TestEqual(TEXT("marker"), Rules.Sight.MarkerSeconds, 5.f);
    TestEqual(TEXT("guard zone"), Rules.Sight.GuardZoneFraction, 0.5f);
    TestEqual(TEXT("break off"), Rules.Sight.EngageBreakOffCm, 200.f);
    TestEqual(TEXT("quiet reveal"), Rules.Match.QuietRevealSeconds, 300.f);
    TestTrue(TEXT("speeds"), Rules.Field.SpeedCm == TArray<int32>({ 200, 400, 600, 1000, 1250 }));
    TestTrue(TEXT("seconds between blows"), Rules.Combat.SecondsBetweenBlows == TArray<float>({ 1.5f, 1.25f, 1.f, .85f, .7f }));
    TestEqual(TEXT("contact"), Rules.Field.ContactCm, 150);
    TestEqual(TEXT("higher"), Rules.Field.HigherGroundCm, 150);
    TestEqual(TEXT("tree near"), Rules.Field.TreeNearCm, 200);
    TestEqual(TEXT("projectile"), Rules.Field.ProjectileCmPerSecond, 2500);
    using R = EArmyRole;
    const R Roles[] = { R::Guards, R::Warriors, R::Archers, R::Riders, R::Brute, R::Commander };
    const int32 Figures[] = { 4, 3, 3, 2, 1, 1 };
    for (int32 i = 0; i < ArmyRoleCount; ++i) { TestEqual(TEXT("figures"), ArmyFigures(Roles[i]), Figures[i]); }
    const TMap<FName, int32> Rates = { { "Guards", 2 }, { "EliteGuards", 2 }, { "Warriors", 3 }, { "EliteWarriors", 3 }, { "Archers", 3 }, { "Berserkers", 4 },
        { "Marksmen", 2 }, { "Pathfinders", 3 }, { "Riders", 3 }, { "EliteRiders", 3 }, { "Brute", 2 }, { "EliteBrute", 2 } };
    for (const FArmyList& List : Rules.Armies)
    {
        for (const FArmyUnitType& Unit : List.Units) { TestEqual(*Unit.Id.ToString(), Unit.Stats.RateOfFire, Rates.FindRef(Unit.Id)); }
    }
    TestEqual(TEXT("dwarf commander rate"), Rules.FindCommander(ESkirmishArmy::Dwarves)->Stats.RateOfFire, 2);
    TestEqual(TEXT("orc commander rate"), Rules.FindCommander(ESkirmishArmy::OrcsAndGoblins)->Stats.RateOfFire, 3);
    TestEqual(TEXT("elf commander rate"), Rules.FindCommander(ESkirmishArmy::Elves)->Stats.RateOfFire, 4);
    const FArmyUnitType* Berserkers = Rules.FindUnit(ESkirmishArmy::Dwarves, "Berserkers");
    if (TestNotNull(TEXT("berserkers"), Berserkers))
    {
        const FArmyStats& S = Berserkers->Stats;
        TestTrue(TEXT("berserkers are archers"), Berserkers->Role == R::Archers && Berserkers->Cost == 100);
        TestTrue(TEXT("berserker stats"), S.Health == 3 && S.Melee == 3 && S.Ranged == 3 && S.Range == 2 && S.Defense == 1 && S.Speed == 3 && S.Sight == 4);
    }
    TestNull(TEXT("no plain dwarf archers"), Rules.FindUnit(ESkirmishArmy::Dwarves, "Archers"));
    TestNotNull(TEXT("elves keep archers"), Rules.FindUnit(ESkirmishArmy::Elves, "Archers"));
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
    Fails(TEXT("no health"), [](FArmyRules& R) { R.Combat.HealthPerPoint = 0; });
    Fails(TEXT("no damage"), [](FArmyRules& R) { R.Combat.DamagePerPoint = 0; });
    Fails(TEXT("defense blocks everything"), [](FArmyRules& R) { R.Combat.DefensePercentPerPoint = 20; });
    Fails(TEXT("negative bonus"), [](FArmyRules& R) { R.Combat.RearPercent = -1; });
    Fails(TEXT("trees block everything"), [](FArmyRules& R) { R.Combat.TreeCoverPercent = 100; });
    Fails(TEXT("no sight scale"), [](FArmyRules& R) { R.Sight.SightMetresPerPoint = 0; });
    Fails(TEXT("no range scale"), [](FArmyRules& R) { R.Sight.RangeMetresPerPoint = 0; });
    Fails(TEXT("trees hide everything"), [](FArmyRules& R) { R.Sight.TreeConcealPercent = 100; });
    Fails(TEXT("negative sight bonus"), [](FArmyRules& R) { R.Sight.HigherGroundPercent = -1; });
    Fails(TEXT("negative reveal"), [](FArmyRules& R) { R.Sight.RevealSeconds = -1.f; });
    Fails(TEXT("negative marker"), [](FArmyRules& R) { R.Sight.MarkerSeconds = -1.f; });
    Fails(TEXT("no guard zone"), [](FArmyRules& R) { R.Sight.GuardZoneFraction = 0.f; });
    Fails(TEXT("guard zone past sight"), [](FArmyRules& R) { R.Sight.GuardZoneFraction = 1.1f; });
    Fails(TEXT("negative break off"), [](FArmyRules& R) { R.Sight.EngageBreakOffCm = -1.f; });
    Fails(TEXT("no quiet time"), [](FArmyRules& R) { R.Match.QuietRevealSeconds = 0.f; });
    Fails(TEXT("no rate of fire"), [](FArmyRules& R) { R.Armies[0].Units[0].Stats.RateOfFire = 0; });
    Fails(TEXT("rate of fire over 5"), [](FArmyRules& R) { R.Armies[0].Commanders[0].Stats.RateOfFire = 6; });
    Fails(TEXT("a speed missing"), [](FArmyRules& R) { R.Field.SpeedCm.Pop(); });
    Fails(TEXT("a speed too many"), [](FArmyRules& R) { R.Field.SpeedCm.Add(1500); });
    Fails(TEXT("a speed of zero"), [](FArmyRules& R) { R.Field.SpeedCm[1] = 0; });
    Fails(TEXT("a blow time missing"), [](FArmyRules& R) { R.Combat.SecondsBetweenBlows.Pop(); });
    Fails(TEXT("a blow time too many"), [](FArmyRules& R) { R.Combat.SecondsBetweenBlows.Add(.5f); });
    Fails(TEXT("a blow time of zero"), [](FArmyRules& R) { R.Combat.SecondsBetweenBlows[1] = 0.f; });
    Fails(TEXT("zero ContactCm"), [](FArmyRules& R) { R.Field.ContactCm = 0; });
    Fails(TEXT("zero HigherGroundCm"), [](FArmyRules& R) { R.Field.HigherGroundCm = 0; });
    Fails(TEXT("zero TreeNearCm"), [](FArmyRules& R) { R.Field.TreeNearCm = 0; });
    Fails(TEXT("zero ProjectileCmPerSecond"), [](FArmyRules& R) { R.Field.ProjectileCmPerSecond = 0; });
    FArmyRules Changed;
    Changed.Armies[0].Units[0].Cost = 150;
    TestTrue(TEXT("a 150 price is allowed"), Changed.Validate());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmyDisplayNameTest, "SkirmishSandbox.Army.DisplayName",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FArmyDisplayNameTest::RunTest(const FString&)
{
    TestEqual(TEXT("dwarves"), FString(ArmyDisplayName(ESkirmishArmy::Dwarves)), FString(TEXT("Dwarves")));
    TestEqual(TEXT("orcs"), FString(ArmyDisplayName(ESkirmishArmy::OrcsAndGoblins)), FString(TEXT("Orcs & Goblins")));
    TestEqual(TEXT("elves"), FString(ArmyDisplayName(ESkirmishArmy::Elves)), FString(TEXT("Elves")));
    return true;
}

#endif
