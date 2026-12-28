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

ORDER_TEST(FRecipientSelectTest, "Player.Recipients.ClickBoxCancelAndOwnKey")
bool FRecipientSelectTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,L1,S1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->ClickRecipient(1, false);
    TestTrue(TEXT("click selects"), C->GetRecipients() == TArray<int32>({ 1 }));
    C->ClickRecipient(2, false);
    TestTrue(TEXT("click replaces"), C->GetRecipients() == TArray<int32>({ 2 }));
    C->ClickRecipient(3, true);
    TestTrue(TEXT("shift adds"), C->GetRecipients() == TArray<int32>({ 2, 3 }));
    C->ClickRecipient(3, true);
    TestTrue(TEXT("shift removes"), C->GetRecipients() == TArray<int32>({ 2 }));
    C->ClickRecipient(0, false);
    TestTrue(TEXT("clicking your own group changes nothing"), C->GetRecipients() == TArray<int32>({ 2 }));
    C->ClickRecipient(INDEX_NONE, true);
    TestEqual(TEXT("shift on empty ground keeps"), C->GetRecipients().Num(), 1);
    C->ClickRecipient(INDEX_NONE, false);
    TestEqual(TEXT("empty ground clears"), C->GetRecipients().Num(), 0);

    // Screen = world X/Y: a box round groups 0, 1 and 2 takes the members once each and never the controlled group.
    const auto Flat = [](const FVector& W, FVector2D& S) { S = FVector2D(W); return true; };
    const FBox2D Box(FVector2D(-1500, -1500), FVector2D(500, 200));
    const TArray<int32> Boxed = C->GroupsInBox(Box, Flat);
    TestTrue(TEXT("box takes groups once"), Boxed == TArray<int32>({ 1, 2 }));
    C->ClickRecipient(3, false);
    C->BoxRecipients(Boxed, true);
    TestTrue(TEXT("shift box adds"), C->GetRecipients() == TArray<int32>({ 1, 2, 3 }));
    C->BoxRecipients(Boxed, false);
    TestTrue(TEXT("box replaces"), C->GetRecipients() == TArray<int32>({ 1, 2 }));

    C->SelectGroup(0);
    TestEqual(TEXT("own number keeps recipients"), C->GetRecipients().Num(), 2);
    C->SelectGroup(8);
    TestEqual(TEXT("empty slot keeps recipients"), C->GetRecipients().Num(), 2);
    C->CancelPressed();
    TestEqual(TEXT("cancel clears"), C->GetRecipients().Num(), 0);
    C->SelectAllForCommand();
    C->SelectGroup(1);
    TestEqual(TEXT("switching control clears"), C->GetRecipients().Num(), 0);
    return true;
}

#endif
