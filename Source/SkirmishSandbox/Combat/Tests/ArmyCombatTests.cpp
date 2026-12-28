#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/ArmyCombat.h"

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
    FArmyBlowContext Melee; Melee.bContact = true;
    FArmyBlowContext Shot; Shot.bInRange = true;

    TestEqual(TEXT("health"), ArmyMaxHealth(Warriors, R), 840);
    TestEqual(TEXT("front"), ArmyBlowDamage(Warriors, Warriors, Melee, R), 28);
    FArmyBlowContext C = Melee; C.Side = EArmySide::Side;
    TestEqual(TEXT("side"), ArmyBlowDamage(Warriors, Warriors, C, R), 35);
    C.Side = EArmySide::Behind;
    TestEqual(TEXT("behind"), ArmyBlowDamage(Warriors, Warriors, C, R), 36);
    C.bHigherGround = true;
    TestEqual(TEXT("behind and higher"), ArmyBlowDamage(Warriors, Warriors, C, R), 46);
    TestEqual(TEXT("melee cannot shoot"), ArmyBlowDamage(Warriors, Warriors, Shot, R), 0);
    TestEqual(TEXT("shot"), ArmyBlowDamage(Archers, Warriors, Shot, R), 28);
    TestEqual(TEXT("caught archers use melee"), ArmyBlowDamage(Archers, Warriors, Melee, R), 7);
    C = Shot; C.bTargetInTrees = true;
    TestEqual(TEXT("shot into trees"), ArmyBlowDamage(Archers, Warriors, C, R), 21);
    C = Melee; C.bTargetInTrees = true; C.bShotBlocked = true;
    TestEqual(TEXT("trees and walls ignore melee"), ArmyBlowDamage(Archers, Warriors, C, R), 7);
    C = Shot; C.bShotBlocked = true;
    TestEqual(TEXT("blocked"), ArmyBlowDamage(Archers, Warriors, C, R), 0);
    TestEqual(TEXT("out of range"), ArmyBlowDamage(Archers, Warriors, FArmyBlowContext(), R), 0);
    return true;
}

ARMY_COMBAT_TEST(FArmySideOfTest, "SideOf")
bool FArmySideOfTest::RunTest(const FString&)
{
    const FVector2D F(1, 0);
    auto At = [](double Degrees) { return FVector2D(FMath::Cos(FMath::DegreesToRadians(Degrees)), FMath::Sin(FMath::DegreesToRadians(Degrees))); };
    TestTrue(TEXT("ahead"), ArmySideOf(F, At(0)) == EArmySide::Front);
    TestTrue(TEXT("45 is front"), ArmySideOf(F, At(45)) == EArmySide::Front);
    TestTrue(TEXT("46 is side"), ArmySideOf(F, At(46)) == EArmySide::Side);
    TestTrue(TEXT("other side"), ArmySideOf(F, At(-90)) == EArmySide::Side);
    TestTrue(TEXT("135 is side"), ArmySideOf(F, At(135)) == EArmySide::Side);
    TestTrue(TEXT("136 is behind"), ArmySideOf(F, At(136)) == EArmySide::Behind);
    TestTrue(TEXT("length ignored"), ArmySideOf(F * 500, At(180) * 3) == EArmySide::Behind);
    TestTrue(TEXT("no direction"), ArmySideOf(F, FVector2D::ZeroVector) == EArmySide::Front);
    return true;
}

ARMY_COMBAT_TEST(FArmyResolveBlowsTest, "ResolveBlows")
bool FArmyResolveBlowsTest::RunTest(const FString&)
{
    FArmyCombatRules R;
    R.DamagePerPoint = 10;   // the sums below are worked with this
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    FArmyBlowContext Melee; Melee.bContact = true;
    TArray<FArmyFighter> F = { { Warriors, 840 }, { Warriors, 840 } };
    const TArray<FArmyBlow> Both = { { 0, 1, Melee }, { 1, 0, Melee } };
    for (int32 i = 0; i < 29; ++i) { ArmyResolveBlows(F, Both, R); }
    TestEqual(TEXT("alive after 29"), F[0].Health, 28);
    TestEqual(TEXT("both alike"), F[1].Health, 28);
    ArmyResolveBlows(F, Both, R);
    TestEqual(TEXT("first dies at 30"), F[0].Health, 0);
    TestEqual(TEXT("second dies with it"), F[1].Health, 0);

    F = { { Warriors, 0 }, { Warriors, 10 } };
    ArmyResolveBlows(F, Both, R);
    TestEqual(TEXT("the dead do not strike"), F[1].Health, 10);
    TestEqual(TEXT("nor fall below zero"), F[0].Health, 0);

    F = { { Warriors, 100 }, { Warriors, 100 }, { Warriors, 10 } };
    const TArray<FArmyBlow> Odd = { { 0, 1, Melee }, { 0, 2, Melee }, { 1, 1, Melee }, { 2, 7, Melee }, { -1, 0, Melee } };
    ArmyResolveBlows(F, Odd, R);
    TestEqual(TEXT("one blow each"), F[1].Health, 72);
    TestEqual(TEXT("second blow ignored"), F[2].Health, 10);
    TestEqual(TEXT("bad attacker ignored"), F[0].Health, 100);

    F = { { Warriors, 100 }, { Warriors, 100 }, { Warriors, 40 } };
    const TArray<FArmyBlow> Gang = { { 0, 2, Melee }, { 1, 2, Melee } };
    ArmyResolveBlows(F, Gang, R);
    TestEqual(TEXT("two on one, floored"), F[2].Health, 0);

    // A blow that cannot be struck does not use up the attacker's turn.
    F = { { Warriors, 100 }, { Warriors, 100 } };
    const TArray<FArmyBlow> Retry = { { 0, 1, FArmyBlowContext() }, { 0, 1, Melee } };
    ArmyResolveBlows(F, Retry, R);
    TestEqual(TEXT("the real blow still lands"), F[1].Health, 72);
    return true;
}

#endif
