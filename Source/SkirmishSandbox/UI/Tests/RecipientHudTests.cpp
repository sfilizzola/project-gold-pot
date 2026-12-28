#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "TestSupport/RecipientTestHelpers.h"
#include "Sight/SkirmishSightComponent.h"
#include "UI/SkirmishHudState.h"

ORDER_TEST(FRecipientHudTest, "UI.Hud.RecipientsAndFollowShow")
bool FRecipientHudTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Choose(C, { 2 });
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 1), 1));
    const FSkirmishHudState State = BuildHudState(*C);
    TestTrue(TEXT("recipient marked"), State.Groups[2].bCommanded && !State.Groups[1].bCommanded);
    TestEqual(TEXT("follows group number 1"), State.Groups[2].FollowNumber, 1);
    TestEqual(TEXT("others follow nobody"), State.Groups[1].FollowNumber, 0);
    bool bValid = false;
    const FString Prompt = C->GetOrderInput()->DescribeOrder(Aim(ESkirmishAim::Friendly, At(C, 1), 1), bValid);
    TestEqual(TEXT("prompt names who and what"), bValid ? Prompt : FString(), FString(TEXT("2 follow group 1")));
    return true;
}

#endif
