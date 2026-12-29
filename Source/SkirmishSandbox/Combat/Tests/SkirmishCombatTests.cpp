#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/SkirmishCombat.h"

#define ARMY_COMBAT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Combat.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_COMBAT_TEST(FArmyBlowDamageTest, "BlowDamage")
bool FArmyBlowDamageTest::RunTest(const FString&)
{
    FArmyCombatRules R;
    R.DamagePerPoint = 10;   // the sums below are worked with this
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    const FArmyStats Archers{ 2, 1, 4, 4, 1, 3, 4 };
    FSkirmishBlowContext Melee; Melee.bContact = true;
    FSkirmishBlowContext Shot; Shot.bInRange = true;

    TestEqual(TEXT("health"), SkirmishMaxHealth(Warriors, R), 840);
    TestEqual(TEXT("front"), SkirmishBlowDamage(Warriors, Warriors, Melee, R), 28);
    FSkirmishBlowContext C = Melee; C.Side = ESkirmishSide::Side;
    TestEqual(TEXT("side"), SkirmishBlowDamage(Warriors, Warriors, C, R), 35);
    C.Side = ESkirmishSide::Behind;
    TestEqual(TEXT("behind"), SkirmishBlowDamage(Warriors, Warriors, C, R), 36);
    C.bHigherGround = true;
    TestEqual(TEXT("behind and higher"), SkirmishBlowDamage(Warriors, Warriors, C, R), 46);
    TestEqual(TEXT("melee cannot shoot"), SkirmishBlowDamage(Warriors, Warriors, Shot, R), 0);
    TestEqual(TEXT("shot"), SkirmishBlowDamage(Archers, Warriors, Shot, R), 28);
    TestEqual(TEXT("caught archers use melee"), SkirmishBlowDamage(Archers, Warriors, Melee, R), 7);
    C = Shot; C.bTargetInTrees = true;
    TestEqual(TEXT("shot into trees"), SkirmishBlowDamage(Archers, Warriors, C, R), 21);
    C = Melee; C.bTargetInTrees = true; C.bShotBlocked = true;
    TestEqual(TEXT("trees and walls ignore melee"), SkirmishBlowDamage(Archers, Warriors, C, R), 7);
    C = Shot; C.bShotBlocked = true;
    TestEqual(TEXT("blocked"), SkirmishBlowDamage(Archers, Warriors, C, R), 0);
    TestEqual(TEXT("out of range"), SkirmishBlowDamage(Archers, Warriors, FSkirmishBlowContext(), R), 0);
    return true;
}

ARMY_COMBAT_TEST(FArmySideOfTest, "SideOf")
bool FArmySideOfTest::RunTest(const FString&)
{
    const FVector2D F(1, 0);
    auto At = [](double Degrees) { return FVector2D(FMath::Cos(FMath::DegreesToRadians(Degrees)), FMath::Sin(FMath::DegreesToRadians(Degrees))); };
    TestTrue(TEXT("ahead"), SkirmishSideOf(F, At(0)) == ESkirmishSide::Front);
    TestTrue(TEXT("45 is front"), SkirmishSideOf(F, At(45)) == ESkirmishSide::Front);
    TestTrue(TEXT("46 is side"), SkirmishSideOf(F, At(46)) == ESkirmishSide::Side);
    TestTrue(TEXT("other side"), SkirmishSideOf(F, At(-90)) == ESkirmishSide::Side);
    TestTrue(TEXT("135 is side"), SkirmishSideOf(F, At(135)) == ESkirmishSide::Side);
    TestTrue(TEXT("136 is behind"), SkirmishSideOf(F, At(136)) == ESkirmishSide::Behind);
    TestTrue(TEXT("length ignored"), SkirmishSideOf(F * 500, At(180) * 3) == ESkirmishSide::Behind);
    TestTrue(TEXT("no direction"), SkirmishSideOf(F, FVector2D::ZeroVector) == ESkirmishSide::Front);
    return true;
}

ARMY_COMBAT_TEST(FArmyResolveBlowsTest, "ResolveBlows")
bool FArmyResolveBlowsTest::RunTest(const FString&)
{
    FArmyCombatRules R;
    R.DamagePerPoint = 10;   // the sums below are worked with this
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    FSkirmishBlowContext Melee; Melee.bContact = true;
    TArray<FSkirmishFighter> F = { { Warriors, 840 }, { Warriors, 840 } };
    const TArray<FSkirmishBlow> Both = { { 0, 1, Melee }, { 1, 0, Melee } };
    for (int32 i = 0; i < 29; ++i) { SkirmishResolveBlows(F, Both, R); }
    TestEqual(TEXT("alive after 29"), F[0].Health, 28);
    TestEqual(TEXT("both alike"), F[1].Health, 28);
    SkirmishResolveBlows(F, Both, R);
    TestEqual(TEXT("first dies at 30"), F[0].Health, 0);
    TestEqual(TEXT("second dies with it"), F[1].Health, 0);

    F = { { Warriors, 0 }, { Warriors, 10 } };
    SkirmishResolveBlows(F, Both, R);
    TestEqual(TEXT("the dead do not strike"), F[1].Health, 10);
    TestEqual(TEXT("nor fall below zero"), F[0].Health, 0);

    F = { { Warriors, 100 }, { Warriors, 100 }, { Warriors, 10 } };
    const TArray<FSkirmishBlow> Odd = { { 0, 1, Melee }, { 0, 2, Melee }, { 1, 1, Melee }, { 2, 7, Melee }, { -1, 0, Melee } };
    SkirmishResolveBlows(F, Odd, R);
    TestEqual(TEXT("one blow each"), F[1].Health, 72);
    TestEqual(TEXT("second blow ignored"), F[2].Health, 10);
    TestEqual(TEXT("bad attacker ignored"), F[0].Health, 100);

    F = { { Warriors, 100 }, { Warriors, 100 }, { Warriors, 40 } };
    const TArray<FSkirmishBlow> Gang = { { 0, 2, Melee }, { 1, 2, Melee } };
    SkirmishResolveBlows(F, Gang, R);
    TestEqual(TEXT("two on one, floored"), F[2].Health, 0);

    // A blow that cannot be struck does not use up the attacker's turn.
    F = { { Warriors, 100 }, { Warriors, 100 } };
    const TArray<FSkirmishBlow> Retry = { { 0, 1, FSkirmishBlowContext() }, { 0, 1, Melee } };
    SkirmishResolveBlows(F, Retry, R);
    TestEqual(TEXT("the real blow still lands"), F[1].Health, 72);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatSpecialRulesTest, "SkirmishSandbox.Combat.SpecialRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCombatSpecialRulesTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    const auto Damage = [&Rules](const TCHAR* Attacker, const TCHAR* Target, bool bContact)
    {
        constexpr ESkirmishArmy Orcs = ESkirmishArmy::OrcsAndGoblins;
        const FArmyUnitType& A = *Rules.FindUnit(Orcs, Attacker);
        const FArmyUnitType& T = *Rules.FindUnit(Orcs, Target);
        FSkirmishBlowContext Context;
        Context.bContact = bContact;
        Context.bInRange = !bContact;
        return SkirmishBlowDamage(A.Stats, T.Stats, Context, Rules.Combat, SkirmishBonusFor(Rules, { Orcs, A.Role, A.Id }, { Orcs, T.Role, T.Id }, bContact));
    };
    TestEqual(TEXT("guards on riders"), Damage(TEXT("Guards"), TEXT("Riders"), true), 41);
    TestEqual(TEXT("riders on guards"), Damage(TEXT("Riders"), TEXT("Guards"), true), 19);
    TestEqual(TEXT("warriors on guards"), Damage(TEXT("Warriors"), TEXT("Guards"), true), 35);
    TestEqual(TEXT("archers shoot warriors"), Damage(TEXT("Archers"), TEXT("Warriors"), false), 48);
    TestEqual(TEXT("warriors reach archers"), Damage(TEXT("Warriors"), TEXT("Archers"), true), 62);
    TestEqual(TEXT("brute reaches archers"), Damage(TEXT("Brute"), TEXT("Archers"), true), 78);
    TestEqual(TEXT("no matchup"), Damage(TEXT("Warriors"), TEXT("Warriors"), true), 42);

    // The largest blow the rules allow still fits.
    FArmyCombatRules Most;
    Most.DamagePerPoint = 1000;
    Most.SidePercent = Most.HigherGroundPercent = 1000;
    FArmyStats Strongest, Bare;
    Strongest.Melee = ArmyMaxStat;
    FSkirmishBlowContext Context;
    Context.bContact = Context.bHigherGround = true;
    Context.Side = ESkirmishSide::Side;
    TestEqual(TEXT("no overflow"), SkirmishBlowDamage(Strongest, Bare, Context, Most, { ArmyMaxPercent, ArmyMaxPercent }), 5445000);
    return true;
}

#endif
