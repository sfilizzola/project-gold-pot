#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Match/SkirmishMatchComponent.h"

#define MATCH_LOOP_TEST(Class, Name) ORDER_TEST(Class, "Match.Loop." Name)

MATCH_LOOP_TEST(FMatchAdvanceTest, "AdvanceRunsTheLoop")
bool FMatchAdvanceTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    for (int32 i = 0; i < 120; ++i) { C->GetMatch()->Advance(1.f / 60.f); }
    TestTrue(TEXT("ours were struck"), Lost(Us, 0) > 0);
    TestTrue(TEXT("theirs were struck"), Lost(Them, 0) > 0);
    return true;
}

MATCH_LOOP_TEST(FMatchHeldTest, "HeldFightStrikesNobody")
bool FMatchHeldTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    C->GetMatch()->bHeld = true;
    for (int32 i = 0; i < 120; ++i) { C->GetMatch()->Advance(1.f / 60.f); }
    TestEqual(TEXT("ours"), Lost(Us, 0), 0);
    TestEqual(TEXT("theirs"), Lost(Them, 0), 0);
    return true;
}

#endif
