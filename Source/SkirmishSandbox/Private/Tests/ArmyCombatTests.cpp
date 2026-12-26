#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArmyCombat.h"

#define ARMY_COMBAT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_COMBAT_TEST(FArmyBlowDamageTest, "BlowDamage")
bool FArmyBlowDamageTest::RunTest(const FString&)
{
    const FArmyCombatRules R;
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

#endif
