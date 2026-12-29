#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Army/ArmySpecialRules.h"

#define SPECIAL_RULES_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Army.SpecialRules." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
    using ERole = EArmyRole;
    using EEffect = EArmyRuleEffect;
    using EAttack = EArmyRuleAttack;

    FArmyWho Who(ERole Role, ESkirmishArmy Army = ESkirmishArmy::Dwarves, FName Unit = NAME_None)
    {
        FArmyWho Result;
        Result.Army = Army;
        Result.Role = Role;
        Result.Unit = Unit;
        return Result;
    }

    FArmySpecialRule Rule(EEffect Effect, int32 Amount, EArmyRuleRole Role = EArmyRuleRole::Any, int32 NearbyMetres = 0)
    {
        FArmySpecialRule Result;
        Result.Effect = Effect;
        Result.Amount = Amount;
        Result.Role = Role;
        Result.NearbyMetres = NearbyMetres;
        return Result;
    }
}

SPECIAL_RULES_TEST(FSpecialRulesMatchupsTest, "Matchups")
bool FSpecialRulesMatchupsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    auto Dealt = [&Rules](ERole A, ERole B, EAttack Attack) { return ArmyRuleTotal(Rules, Who(A), EEffect::DamageDealt, B, Attack); };
    TestEqual(TEXT("starting rules"), Rules.SpecialRules.Num(), 11);
    TestEqual(TEXT("guards on riders"), Dealt(ERole::Guards, ERole::Riders, EAttack::Melee), 15);
    TestEqual(TEXT("riders on guards"), Dealt(ERole::Riders, ERole::Guards, EAttack::Melee), -15);
    TestEqual(TEXT("warriors on guards"), Dealt(ERole::Warriors, ERole::Guards, EAttack::Melee), 15);
    TestEqual(TEXT("guards on warriors"), Dealt(ERole::Guards, ERole::Warriors, EAttack::Melee), -15);
    TestEqual(TEXT("brute on guards"), Dealt(ERole::Brute, ERole::Guards, EAttack::Melee), 15);
    TestEqual(TEXT("guards on brute"), Dealt(ERole::Guards, ERole::Brute, EAttack::Melee), -15);
    TestEqual(TEXT("archers shoot warriors"), Dealt(ERole::Archers, ERole::Warriors, EAttack::Shooting), 15);
    TestEqual(TEXT("archers shoot brute"), Dealt(ERole::Archers, ERole::Brute, EAttack::Shooting), 15);
    TestEqual(TEXT("archers in melee"), Dealt(ERole::Archers, ERole::Warriors, EAttack::Melee), 0);
    TestEqual(TEXT("riders on archers"), Dealt(ERole::Riders, ERole::Archers, EAttack::Melee), 0);
    TestEqual(TEXT("commander on guards"), Dealt(ERole::Commander, ERole::Guards, EAttack::Melee), 0);
    TestEqual(TEXT("archers take more in melee"), ArmyRuleTotal(Rules, Who(ERole::Archers), EEffect::DamageTaken, ERole::Riders, EAttack::Melee), 15);
    TestEqual(TEXT("and not from shots"), ArmyRuleTotal(Rules, Who(ERole::Archers), EEffect::DamageTaken, ERole::Archers, EAttack::Shooting), 0);
    TestTrue(TEXT("brutes wade"), ArmyIgnoresSlowGround(Rules, Who(ERole::Brute)));
    TestFalse(TEXT("guards do not"), ArmyIgnoresSlowGround(Rules, Who(ERole::Guards)));
    TestEqual(TEXT("elves see"), ArmyRuleTotal(Rules, Who(ERole::Guards, ESkirmishArmy::Elves), EEffect::SightPerPoint), 30);
    TestEqual(TEXT("dwarves do not"), ArmyRuleTotal(Rules, Who(ERole::Guards), EEffect::SightPerPoint), 0);
    return true;
}

SPECIAL_RULES_TEST(FSpecialRulesAnyoneTest, "AnyoneCanHaveOne")
bool FSpecialRulesAnyoneTest::RunTest(const FString&)
{
    FArmyRules Rules;
    Rules.SpecialRules = { Rule(EEffect::DamageTaken, -10, EArmyRuleRole::Commander), Rule(EEffect::Speed, 20) };
    Rules.SpecialRules[1].Unit = TEXT("Marksmen");
    TestTrue(TEXT("valid"), Rules.Validate());
    TestEqual(TEXT("commander"), ArmyRuleTotal(Rules, Who(ERole::Commander), EEffect::DamageTaken), -10);
    TestEqual(TEXT("warriors"), ArmyRuleTotal(Rules, Who(ERole::Warriors), EEffect::DamageTaken), 0);
    TestEqual(TEXT("marksmen"), ArmyRuleTotal(Rules, Who(ERole::Archers, ESkirmishArmy::Dwarves, TEXT("Marksmen")), EEffect::Speed), 20);
    TestEqual(TEXT("archers"), ArmyRuleTotal(Rules, Who(ERole::Archers, ESkirmishArmy::Elves, TEXT("Archers")), EEffect::Speed), 0);
    return true;
}

SPECIAL_RULES_TEST(FSpecialRulesAddTest, "AddAndHold")
bool FSpecialRulesAddTest::RunTest(const FString&)
{
    auto Total = [](TArray<int32> Amounts)
    {
        FArmyRules Rules;
        Rules.SpecialRules.Reset();
        for (const int32 Amount : Amounts) { Rules.SpecialRules.Add(Rule(EEffect::DamageDealt, Amount)); }
        return ArmyRuleTotal(Rules, Who(ERole::Guards), EEffect::DamageDealt);
    };
    TestEqual(TEXT("add"), Total({ 15, 15 }), 30);
    TestEqual(TEXT("floor"), Total({ -80, -80 }), -90);
    TestEqual(TEXT("ceiling"), Total({ 150, 150 }), 200);
    TestEqual(TEXT("none"), Total({}), 0);
    return true;
}

SPECIAL_RULES_TEST(FSpecialRulesNearbyTest, "Nearby")
bool FSpecialRulesNearbyTest::RunTest(const FString&)
{
    FArmyRules Rules;
    Rules.SpecialRules = { Rule(EEffect::Speed, 5, EArmyRuleRole::Guards), Rule(EEffect::Speed, 20, EArmyRuleRole::Commander, 10) };
    const FArmyWho Commander = Who(ERole::Commander);
    TestTrue(TEXT("at 10 m"), ArmyHelpFrom(Rules, Commander, 1000.0) == 2);
    TestTrue(TEXT("past 10 m"), ArmyHelpFrom(Rules, Commander, 1001.0) == 0);
    TestTrue(TEXT("not an owner"), ArmyHelpFrom(Rules, Who(ERole::Guards), 0.0) == 0);
    TestEqual(TEXT("not its owner"), ArmyRuleTotal(Rules, Commander, EEffect::Speed), 0);
    FArmyWho Helped = Who(ERole::Warriors);
    TestEqual(TEXT("not helped"), ArmyRuleTotal(Rules, Helped, EEffect::Speed), 0);
    Helped.Help = 2;
    TestEqual(TEXT("helped"), ArmyRuleTotal(Rules, Helped, EEffect::Speed), 20);
    return true;
}

SPECIAL_RULES_TEST(FSpecialRulesBadRowsTest, "BadRows")
bool FSpecialRulesBadRowsTest::RunTest(const FString&)
{
    auto Valid = [](TFunctionRef<void(FArmySpecialRule&)> Edit)
    {
        FArmyRules Rules;
        Rules.SpecialRules = { Rule(EEffect::Speed, 10) };
        Edit(Rules.SpecialRules[0]);
        return Rules.Validate();
    };
    TestTrue(TEXT("a good row"), Valid([](FArmySpecialRule&) {}));
    TestTrue(TEXT("a commander's id"), Valid([](FArmySpecialRule& R) { R.Unit = TEXT("Commander"); }));
    TestFalse(TEXT("unknown unit"), Valid([](FArmySpecialRule& R) { R.Unit = TEXT("Wizards"); }));
    TestFalse(TEXT("unit of another army"), Valid([](FArmySpecialRule& R) { R.Army = EArmyRuleArmy::Elves; R.Unit = TEXT("Berserkers"); }));
    TestFalse(TEXT("speed against"), Valid([](FArmySpecialRule& R) { R.Against = EArmyRuleRole::Guards; }));
    TestFalse(TEXT("speed when"), Valid([](FArmySpecialRule& R) { R.When = EAttack::Melee; }));
    TestFalse(TEXT("percent too low"), Valid([](FArmySpecialRule& R) { R.Amount = -91; }));
    TestFalse(TEXT("percent too high"), Valid([](FArmySpecialRule& R) { R.Amount = 201; }));
    TestTrue(TEXT("centimetres"), Valid([](FArmySpecialRule& R) { R.Effect = EEffect::SightPerPoint; R.Amount = 1000; }));
    TestFalse(TEXT("too many centimetres"), Valid([](FArmySpecialRule& R) { R.Effect = EEffect::RangePerPoint; R.Amount = 1001; }));
    TestFalse(TEXT("too few centimetres"), Valid([](FArmySpecialRule& R) { R.Effect = EEffect::SightPerPoint; R.Amount = -1001; }));
    TestFalse(TEXT("nearby below zero"), Valid([](FArmySpecialRule& R) { R.NearbyMetres = -1; }));
    TestFalse(TEXT("nearby too far"), Valid([](FArmySpecialRule& R) { R.NearbyMetres = 201; }));

    FArmyRules Rules;
    Rules.SpecialRules.Init(Rule(EEffect::Speed, 1), 64);
    TestTrue(TEXT("64 rows"), Rules.Validate());
    Rules.SpecialRules.Add(Rule(EEffect::Speed, 1));
    TestFalse(TEXT("65 rows"), Rules.Validate());
    Rules.SpecialRules.Reset();
    TestTrue(TEXT("no rows"), Rules.Validate());
    Rules.Combat.DamagePerPoint = 1001;
    TestFalse(TEXT("damage that could overflow"), Rules.Validate());
    return true;
}

SPECIAL_RULES_TEST(FArmyNumbersTest, "Numbers")
bool FArmyNumbersTest::RunTest(const FString&)
{
    FArmyRules Rules;
    const auto Rated = [](int32 Rating)
    {
        FArmyStats Stats{ 3, 4, Rating, Rating, 3, Rating, Rating };
        Stats.RateOfFire = Rating;
        return Stats;
    };
    const FArmyWho Warrior = Who(ERole::Warriors);
    const int32 Speed[] = { 200, 400, 600, 1000, 1250 }, Steps[] = { 30, 25, 20, 17, 14 };
    for (int32 Rating = 1; Rating <= ArmyMaxStat; ++Rating)
    {
        const FArmyNumbers N = ArmyNumbersOf(Rated(Rating), Warrior, Rules);
        TestEqual(TEXT("speed"), N.SpeedCm, Speed[Rating - 1]);
        TestEqual(TEXT("steps"), N.BlowSteps, Steps[Rating - 1]);
        TestEqual(TEXT("range"), N.RangeCm, 500.0 * Rating);
        TestEqual(TEXT("sight"), N.SightCm, 600.0 * Rating);
        TestFalse(TEXT("slowed"), N.bIgnoresSlow);
    }
    TestEqual(TEXT("elf sight 4"), ArmyNumbersOf(Rated(4), Who(ERole::Warriors, ESkirmishArmy::Elves), Rules).SightCm, 2520.0);
    TestTrue(TEXT("brutes are not slowed"), ArmyNumbersOf(Rated(3), Who(ERole::Brute), Rules).bIgnoresSlow);

    Rules.SpecialRules = { Rule(EEffect::RateOfFire, 25), Rule(EEffect::Speed, 10), Rule(EEffect::RangePerPoint, 50) };
    const FArmyNumbers Helped = ArmyNumbersOf(Rated(3), Warrior, Rules);
    TestEqual(TEXT("+25% rate of fire"), Helped.BlowSteps, 16);
    TestEqual(TEXT("+10% speed at 3"), Helped.SpeedCm, 660);
    TestEqual(TEXT("+0.5 m range at 3"), Helped.RangeCm, 1650.0);
    TestEqual(TEXT("a range rule gives no weapon to a unit without one"), ArmyNumbersOf({ 3, 4, 0, 0, 3, 3, 2 }, Warrior, Rules).RangeCm, 0.0);

    // Bad edits only warn, so they must still play.
    FArmyRules Short;
    Short.Field.SpeedCm.Pop();
    Short.Combat.SecondsBetweenBlows.Pop();
    TestEqual(TEXT("a short table gives its last speed"), ArmyNumbersOf(Rated(5), Warrior, Short).SpeedCm, 1000);
    TestEqual(TEXT("and its last time"), ArmyNumbersOf(Rated(5), Warrior, Short).BlowSteps, 17);
    Short.Field.SpeedCm.Reset();
    Short.Combat.SecondsBetweenBlows.Reset();
    TestEqual(TEXT("no speeds"), ArmyNumbersOf(Rated(5), Warrior, Short).SpeedCm, 1);
    TestEqual(TEXT("no times"), ArmyNumbersOf(Rated(5), Warrior, Short).BlowSteps, 20);
    return true;
}

// The settings are kept as text that leaves out what equals the starting rules.
SPECIAL_RULES_TEST(FSpecialRulesSavedTest, "SurviveSaving")
bool FSpecialRulesSavedTest::RunTest(const FString&)
{
    const auto Reloaded = [](const FArmyRules& Rules)
    {
        const FArmyRules Starting;
        FString Text;
        FArmyRules::StaticStruct()->ExportText(Text, &Rules, &Starting, nullptr, PPF_None, nullptr);
        FArmyRules Back;
        FArmyRules::StaticStruct()->ImportText(*Text, &Back, nullptr, PPF_None, GLog, TEXT("ArmyRules"));
        return Back;
    };
    FArmyRules Rules;
    Rules.SpecialRules.Reset();
    TestEqual(TEXT("an emptied list stays empty"), Reloaded(Rules).SpecialRules.Num(), 0);
    Rules.SpecialRules = { Rule(EEffect::Speed, 20, EArmyRuleRole::Commander, 10) };
    Rules.Field.SpeedCm[4] = 1300;
    const FArmyRules Back = Reloaded(Rules);
    if (!TestEqual(TEXT("one row"), Back.SpecialRules.Num(), 1)) { return false; }
    TestTrue(TEXT("as written"), FArmySpecialRule::StaticStruct()->CompareScriptStruct(&Back.SpecialRules[0], &Rules.SpecialRules[0], PPF_None));
    TestEqual(TEXT("an edited speed"), Back.Field.SpeedCm[4], 1300);
    TestEqual(TEXT("beside the untouched ones"), Back.Field.SpeedCm[0], 200);
    return true;
}

#endif
