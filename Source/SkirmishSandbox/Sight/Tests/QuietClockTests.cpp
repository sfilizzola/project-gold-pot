#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Sight/SkirmishQuietClock.h"

#define QUIET_CLOCK_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Sight.Quiet." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

QUIET_CLOCK_TEST(FArmyQuietClockTest, "QuietClock")
bool FArmyQuietClockTest::RunTest(const FString&)
{
    const FArmyMatchRules R;
    FSkirmishQuietClock C;
    for (int32 i = 0; i < 600; ++i) { C.Update(1.f, false); }
    TestFalse(TEXT("nothing to count from before the first hit"), C.IsRevealing(R));
    C.Update(1.f, true);
    for (int32 i = 0; i < 299; ++i) { C.Update(1.f, false); }
    TestFalse(TEXT("not at 299 s"), C.IsRevealing(R));
    C.Update(1.f, false);
    TestTrue(TEXT("at 300 s"), C.IsRevealing(R));
    C.Update(-500.f, false);
    TestTrue(TEXT("never runs backwards"), C.IsRevealing(R));
    C.Update(1.f, true);
    TestFalse(TEXT("a blow ends it"), C.IsRevealing(R));
    TestEqual(TEXT("and restarts"), C.QuietSeconds, 0.f);
    return true;
}

#endif
