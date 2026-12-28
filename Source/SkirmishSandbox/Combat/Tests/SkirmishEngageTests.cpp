#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/SkirmishEngage.h"

#define ARMY_ENGAGE_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Combat.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace ArmyEngageTest
{
    // Id, contact, can shoot, angle.
    FSkirmishCandidate Who(int32 Id, bool bContact, bool bShot, double Angle, double Distance = 1000.0)
    {
        return { Id, bContact, bShot, Angle, Distance };
    }
    int32 Choose(FSkirmishEngagement& E, std::initializer_list<FSkirmishCandidate> C)
    {
        const TArray<FSkirmishCandidate> List(C);
        return SkirmishChooseTarget(E, List);
    }
}

ARMY_ENGAGE_TEST(FArmyEngageFirstTest, "EngageFirst")
bool FArmyEngageFirstTest::RunTest(const FString&)
{
    using namespace ArmyEngageTest;
    FSkirmishEngagement E;
    TestEqual(TEXT("nobody"), Choose(E, {}), int32(INDEX_NONE));
    TestEqual(TEXT("out of reach does not count"), Choose(E, { Who(1, false, false, 0) }), int32(INDEX_NONE));
    TestEqual(TEXT("first"), Choose(E, { Who(1, false, true, 90) }), 1);
    TestEqual(TEXT("kept over a better angle"), Choose(E, { Who(1, false, true, 90), Who(2, false, true, 0) }), 1);
    TestEqual(TEXT("replaced when gone"), Choose(E, { Who(2, false, true, 0) }), 2);
    FSkirmishEngagement Both;
    TestEqual(TEXT("together: smaller angle"), Choose(Both, { Who(1, false, true, 90), Who(2, false, true, 10) }), 2);
    FSkirmishEngagement Level;
    TestEqual(TEXT("same angle: nearer"), Choose(Level, { Who(1, false, true, 10, 900), Who(2, false, true, 10, 500) }), 2);
    return true;
}

ARMY_ENGAGE_TEST(FArmyEngageContactTest, "EngageContact")
bool FArmyEngageContactTest::RunTest(const FString&)
{
    using namespace ArmyEngageTest;
    FSkirmishEngagement E;
    Choose(E, { Who(1, false, true, 0) });
    TestEqual(TEXT("a reacher interrupts"), Choose(E, { Who(1, false, true, 0), Who(2, true, false, 90) }), 2);
    TestEqual(TEXT("a second reacher waits"), Choose(E, { Who(1, false, true, 0), Who(2, true, false, 90), Who(3, true, false, 0) }), 2);
    TestEqual(TEXT("back to the first"), Choose(E, { Who(1, false, true, 0) }), 1);
    TestEqual(TEXT("first in contact wins"), Choose(E, { Who(1, true, false, 90), Who(2, true, false, 0) }), 1);
    FSkirmishEngagement Fresh;
    TestEqual(TEXT("contact is remembered"), Choose(Fresh, { Who(4, true, false, 0) }), 4);
    TestEqual(TEXT("and stays"), Choose(Fresh, { Who(4, true, false, 90), Who(5, true, false, 0) }), 4);
    return true;
}

ARMY_ENGAGE_TEST(FArmyEngagePickTest, "EngagePick")
bool FArmyEngagePickTest::RunTest(const FString&)
{
    using namespace ArmyEngageTest;
    FSkirmishEngagement E;
    Choose(E, { Who(1, false, true, 0) });
    E.Picked = 2;
    TestEqual(TEXT("pick beats first"), Choose(E, { Who(1, false, true, 0), Who(2, false, true, 90) }), 2);
    TestEqual(TEXT("pick out of reach"), Choose(E, { Who(1, false, true, 0), Who(2, false, false, 90) }), 1);
    TestEqual(TEXT("taken again"), Choose(E, { Who(1, false, true, 0), Who(2, false, true, 90) }), 2);
    TestEqual(TEXT("reached by another"), Choose(E, { Who(2, false, true, 90), Who(3, true, false, 0) }), 3);
    TestEqual(TEXT("pick in contact wins"), Choose(E, { Who(2, true, false, 90), Who(3, true, false, 0) }), 2);
    return true;
}

ARMY_ENGAGE_TEST(FArmyPrefersShootingTest, "PrefersShooting")
bool FArmyPrefersShootingTest::RunTest(const FString&)
{
    TestTrue(TEXT("berserkers"), SkirmishPrefersShooting({ 3, 3, 3, 2, 1, 3, 4 }));
    TestTrue(TEXT("archers"), SkirmishPrefersShooting({ 2, 1, 4, 4, 1, 3, 4 }));
    TestFalse(TEXT("dwarf commander"), SkirmishPrefersShooting({ 5, 4, 2, 2, 5, 2, 3 }));
    TestFalse(TEXT("warriors"), SkirmishPrefersShooting({ 3, 4, 0, 0, 3, 3, 2 }));
    return true;
}

#endif
