#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Match/SkirmishMatch.h"

#define ARMY_MATCH_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Match.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_MATCH_TEST(FArmyOutcomeTest, "Outcome")
bool FArmyOutcomeTest::RunTest(const FString&)
{
    TestTrue(TEXT("both fight"), SkirmishOutcomeOf(3, 1) == ESkirmishOutcome::Ongoing);
    TestTrue(TEXT("first wins"), SkirmishOutcomeOf(1, 0) == ESkirmishOutcome::FirstWins);
    TestTrue(TEXT("second wins"), SkirmishOutcomeOf(0, 8) == ESkirmishOutcome::SecondWins);
    TestTrue(TEXT("draw"), SkirmishOutcomeOf(0, 0) == ESkirmishOutcome::Draw);
    return true;
}

#endif
