#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SandboxOrderTestHelpers.h"
#include "Sight/ArmySightComponent.h"
#include "UI/SandboxHudState.h"

namespace
{
    FSandboxAim AimAt(const ASandboxController* C, const FVector& Target)
    {
        const FVector Eye = Target + FVector(-300.f, 0.f, 900.f);
        return C->ResolveAim(Eye, (Target - Eye).GetSafeNormal());
    }

    FSandboxAim Aim(ESandboxAim Kind, const FVector& Point = FVector::ZeroVector, int32 Group = INDEX_NONE, ASandboxDummy* Enemy = nullptr)
    {
        FSandboxAim Out;
        Out.Kind = Kind; Out.Point = Point; Out.Group = Group; Out.Enemy = Enemy;
        return Out;
    }

    EGroupOrder OrderOf(const ASandboxController* C, int32 Group) { return C->GetCommands()->GetOrder(Group).Kind; }

    void Choose(ASandboxController* C, std::initializer_list<int32> Groups)
    {
        C->ClickRecipient(INDEX_NONE, false);
        for (const int32 Group : Groups) { C->ToggleCommandGroup(Group); }
    }
}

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
