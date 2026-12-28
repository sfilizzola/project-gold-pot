#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Match/ArmyMatch.h"

#define ARMY_MATCH_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Match.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_MATCH_TEST(FArmyStartSpotTest, "StartSpot")
bool FArmyStartSpotTest::RunTest(const FString&)
{
    const FBox2D Area(FVector2D(0, 0), FVector2D(2000, 4000));
    TArray<FArmySpot> S = { { FVector2D(100, 100), 100 }, { FVector2D(300, 100), 100 } };
    TestTrue(TEXT("touching edge and neighbour"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Ok);
    S[1].Position.X = 299;
    TestTrue(TEXT("overlap"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Overlaps);
    TestTrue(TEXT("both report it"), ArmyCheckSpot(Area, S, 1) == EArmySpotResult::Overlaps);
    S[0].Position.X = 99;
    TestTrue(TEXT("outside first"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Outside);
    S[0].Position = FVector2D(1901, 100);
    TestTrue(TEXT("past the far edge"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Outside);
    TestTrue(TEXT("no such Group"), ArmyCheckSpot(Area, S, 2) == EArmySpotResult::Outside);
    TestTrue(TEXT("negative index"), ArmyCheckSpot(Area, S, -1) == EArmySpotResult::Outside);
    S[0].RadiusCm = 3000;
    TestTrue(TEXT("too big for the area"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Outside);
    return true;
}

ARMY_MATCH_TEST(FArmyOutcomeTest, "Outcome")
bool FArmyOutcomeTest::RunTest(const FString&)
{
    TestTrue(TEXT("both fight"), ArmyOutcomeOf(3, 1) == EArmyOutcome::Ongoing);
    TestTrue(TEXT("first wins"), ArmyOutcomeOf(1, 0) == EArmyOutcome::FirstWins);
    TestTrue(TEXT("second wins"), ArmyOutcomeOf(0, 8) == EArmyOutcome::SecondWins);
    TestTrue(TEXT("draw"), ArmyOutcomeOf(0, 0) == EArmyOutcome::Draw);
    return true;
}

ARMY_MATCH_TEST(FArmyQuietClockTest, "QuietClock")
bool FArmyQuietClockTest::RunTest(const FString&)
{
    const FArmyMatchRules R;
    FArmyQuietClock C;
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
