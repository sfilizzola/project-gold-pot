#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SandboxOrderTestHelpers.h"
#include "TestSupport/RecipientTestHelpers.h"
#include "Sight/ArmySightComponent.h"
#include "UI/SandboxHudState.h"

ORDER_TEST(FRecipientHudTest, "UI.Hud.RecipientsAndFollowShow")
bool FRecipientHudTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Choose(C, { 2 });
    C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 1), 1));
    const FSandboxHudState State = BuildHudState(*C);
    TestTrue(TEXT("recipient marked"), State.Groups[2].bCommanded && !State.Groups[1].bCommanded);
    TestEqual(TEXT("follows group number 1"), State.Groups[2].FollowNumber, 1);
    TestEqual(TEXT("others follow nobody"), State.Groups[1].FollowNumber, 0);
    bool bValid = false;
    const FString Prompt = C->DescribeOrder(Aim(ESandboxAim::Friendly, At(C, 1), 1), bValid);
    TestEqual(TEXT("prompt names who and what"), bValid ? Prompt : FString(), FString(TEXT("2 follow group 1")));
    return true;
}

#endif
