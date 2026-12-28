#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Match/SkirmishMatch.h"

#define ARMY_MATCH_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Match.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_MATCH_TEST(FArmyStartSpotTest, "StartSpot")
bool FArmyStartSpotTest::RunTest(const FString&)
{
    const FBox2D Area(FVector2D(0, 0), FVector2D(2000, 4000));
    TArray<FSkirmishSpot> S = { { FVector2D(100, 100), 100 }, { FVector2D(300, 100), 100 } };
    TestTrue(TEXT("touching edge and neighbour"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Ok);
    S[1].Position.X = 299;
    TestTrue(TEXT("overlap"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Overlaps);
    TestTrue(TEXT("both report it"), SkirmishCheckSpot(Area, S, 1) == ESkirmishSpotResult::Overlaps);
    S[0].Position.X = 99;
    TestTrue(TEXT("outside first"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Outside);
    S[0].Position = FVector2D(1901, 100);
    TestTrue(TEXT("past the far edge"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Outside);
    TestTrue(TEXT("no such Group"), SkirmishCheckSpot(Area, S, 2) == ESkirmishSpotResult::Outside);
    TestTrue(TEXT("negative index"), SkirmishCheckSpot(Area, S, -1) == ESkirmishSpotResult::Outside);
    S[0].RadiusCm = 3000;
    TestTrue(TEXT("too big for the area"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Outside);
    return true;
}

ARMY_MATCH_TEST(FArmyOutcomeTest, "Outcome")
bool FArmyOutcomeTest::RunTest(const FString&)
{
    TestTrue(TEXT("both fight"), SkirmishOutcomeOf(3, 1) == ESkirmishOutcome::Ongoing);
    TestTrue(TEXT("first wins"), SkirmishOutcomeOf(1, 0) == ESkirmishOutcome::FirstWins);
    TestTrue(TEXT("second wins"), SkirmishOutcomeOf(0, 8) == ESkirmishOutcome::SecondWins);
    TestTrue(TEXT("draw"), SkirmishOutcomeOf(0, 0) == ESkirmishOutcome::Draw);
    return true;
}

ARMY_MATCH_TEST(FArmyQuietClockTest, "QuietClock")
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
