#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxDummy.h"
#include "SkirmishRules.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"

namespace
{
    FString ClipName(const ASandboxDummy& Dummy)
    {
        const UAnimSingleNodeInstance* Node = Dummy.GetMesh()->GetSingleNodeInstance();
        const UAnimationAsset* Asset = Node ? Node->GetAnimationAsset() : nullptr;
        return Asset ? Asset->GetName() : FString();
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGaitBySizeTest, "SkirmishSandbox.Anim.GaitBySize",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxGaitBySizeTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    ASandboxDummy* Dummy = Sandbox.Controller->GetSquad()[1];

    const TPair<ESkirmishSize, const FSkirmishCharacterStats*> Cases[] = {
        { ESkirmishSize::Small, &Rules.SmallGroup.Stats }, { ESkirmishSize::Medium, &Rules.MediumGroup.Stats },
        { ESkirmishSize::Large, &Rules.LargeUnit.Stats }, { ESkirmishSize::Medium, &Rules.Commander.Stats } };
    for (const auto& Case : Cases)
    {
        const bool bLarge = Case.Key == ESkirmishSize::Large;
        // The size is applied after spawning, as the team builder does.
        Dummy->ApplySize(Case.Key, *Case.Value);
        TestEqual(FString::Printf(TEXT("%s jogs"), ASandboxDummy::SizeLetter(Case.Key)), Dummy->UsesJog(), !bLarge);

        Dummy->SetMoveOrder(Dummy->GetActorLocation() + FVector(-600.f, 0.f, 0.f));
        Sandbox.Tick(20);
        TestEqual(TEXT("moving clip"), ClipName(*Dummy), FString(bLarge ? TEXT("A_Stickman_Walk") : TEXT("A_Stickman_Jog")));
        TestEqual(TEXT("both clips report Walk"), Dummy->GetAnimName(), FString(TEXT("Walk")));
        // The legs follow the speed the unit really has.
        const float Expected = ASandboxDummy::GaitPlayRate(Dummy->GetVelocity().Size2D(), Dummy->GetBodyScale(), Dummy->UsesJog());
        TestTrue(TEXT("play rate follows velocity"),
            FMath::IsNearlyEqual(Dummy->GetMesh()->GetSingleNodeInstance()->GetPlayRate(), Expected, 0.05f));
        Dummy->ClearMoveOrder();
        Sandbox.Tick(60);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxPlayRateTest, "SkirmishSandbox.Anim.PlayRate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxPlayRateTest::RunTest(const FString&)
{
    const float Jog = ASandboxDummy::JogClipSpeed;
    const float Walk = ASandboxDummy::WalkClipSpeed;
    TestEqual(TEXT("small jog at its clip speed"), ASandboxDummy::GaitPlayRate(Jog * 0.5f, 0.5f, true), 1.f);
    TestEqual(TEXT("large walk at its clip speed"), ASandboxDummy::GaitPlayRate(Walk * 1.5f, 1.5f, false), 1.f);
    TestEqual(TEXT("half the speed, half the rate"), ASandboxDummy::GaitPlayRate(Jog * 0.5f, 1.f, true), 0.5f);
    TestEqual(TEXT("slowest rate"), ASandboxDummy::GaitPlayRate(1.f, 1.f, true), 0.3f);
    TestEqual(TEXT("fastest rate"), ASandboxDummy::GaitPlayRate(1.e6f, 1.f, true), 4.f);
    TestTrue(TEXT("a Small at full speed is under the fastest rate"), ASandboxDummy::GaitPlayRate(600.f, 0.5f, true) < 4.f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
