#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxDummy.h"
#include "SandboxAnimInstance.h"
#include "SandboxEnemy.h"
#include "EngineUtils.h"
#include "SkirmishRules.h"
#include "Animation/AnimSequence.h"

namespace
{
    // A Large (melee) unit standing against one block, with its swing just started.
    struct FSwing
    {
        FSkirmishRules Rules;
        FSandboxTestWorld Sandbox;
        ASandboxDummy* Brute = nullptr;
        ASandboxEnemy* Target = nullptr;
        int32 HitPointsBefore = 0;

        bool Start()
        {
            if (!Sandbox.IsReady()) { return false; }
            Sandbox.Tick(30);
            for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It && !Target; ++It) { Target = *It; }
            if (!Target) { return false; }
            Brute = Sandbox.Controller->GetSquad()[2];
            Brute->ApplySize(ESkirmishSize::Large, Rules.LargeUnit.Stats);
            Brute->SetActorLocation(Target->GetActorLocation() + FVector(-(ASandboxEnemy::BlockSizeCm * 0.5f + 70.f), 0.f, 0.f));
            HitPointsBefore = Target->GetHitPoints();
            Brute->TickAttack(0.1f, true);
            return true;
        }
        int32 Damage() const { return HitPointsBefore - Target->GetHitPoints(); }
    };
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
        const USandboxAnimInstance* Anim = Cast<USandboxAnimInstance>(Dummy->GetMesh()->GetAnimInstance());
        if (!TestNotNull(TEXT("the blueprint drives the mesh"), Anim)) { return false; }
        TestEqual(TEXT("moving gait"), Anim->GaitIndex, static_cast<int32>(bLarge ? ESandboxGait::Walk : ESandboxGait::Jog));
        TestEqual(TEXT("both clips report Walk"), Dummy->GetAnimName(), FString(TEXT("Walk")));
        // The legs follow the speed the unit really has.
        const float Expected = ASandboxDummy::GaitPlayRate(Dummy->GetVelocity().Size2D(), Dummy->GetBodyScale(), Dummy->UsesJog());
        TestTrue(TEXT("play rate follows velocity"),
            FMath::IsNearlyEqual(Anim->PlayRate, Expected, 0.05f));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStrikeTimingTest, "SkirmishSandbox.Anim.StrikeTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStrikeTimingTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    TestEqual(TEXT("no damage as the swing starts"), Swing.Damage(), 0);
    TestEqual(TEXT("the swing plays"), Swing.Brute->GetAnimName(), FString(TEXT("Melee")));
    Swing.Sandbox.Tick(30);
    TestEqual(TEXT("one hit at the strike"), Swing.Damage(), Swing.Rules.LargeUnit.Stats.MeleeDamage);
    Swing.Brute->Strike();
    TestEqual(TEXT("a swing never hits twice"), Swing.Damage(), Swing.Rules.LargeUnit.Stats.MeleeDamage);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStrikeTargetGoneTest, "SkirmishSandbox.Anim.StrikeTargetGone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStrikeTargetGoneTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    Swing.Target->ApplyHit(1000);
    Swing.Sandbox.Tick(30);
    Swing.Brute->Strike();
    TestTrue(TEXT("the block stays gone"), !IsValid(Swing.Target) || Swing.Target->IsDead());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStrikeOutOfReachTest, "SkirmishSandbox.Anim.StrikeOutOfReach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStrikeOutOfReachTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    Swing.Brute->SetActorLocation(Swing.Brute->GetActorLocation() + FVector(-500.f, 0.f, 0.f));
    Swing.Sandbox.Tick(30);
    TestEqual(TEXT("out of reach at the strike: no damage"), Swing.Damage(), 0);
    TestTrue(TEXT("the lost hit used up the cooldown"), Swing.Brute->GetAttackCooldown() > 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStrikeNewOrderInReachTest, "SkirmishSandbox.Anim.StrikeNewOrderInReach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStrikeNewOrderInReachTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    Swing.Brute->SetMoveOrder(Swing.Brute->GetActorLocation() + FVector(0.f, 10.f, 0.f));
    Swing.Sandbox.Tick(30);
    TestEqual(TEXT("an order alone does not cancel the hit"), Swing.Damage(), Swing.Rules.LargeUnit.Stats.MeleeDamage);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStrikeAfterPossessionTest, "SkirmishSandbox.Anim.StrikeAfterPossession",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStrikeAfterPossessionTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    Swing.Sandbox.Controller->SelectSlot(Swing.Brute->GetSlot());
    Swing.Sandbox.Tick(30);
    TestEqual(TEXT("exactly one hit after taking control"), Swing.Damage(), Swing.Rules.LargeUnit.Stats.MeleeDamage);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGaitPriorityTest, "SkirmishSandbox.Anim.GaitPriority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxGaitPriorityTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    ASandboxDummy* Dummy = Sandbox.Controller->GetSquad()[1];
    Dummy->SetOrderPosture(EGroupOrder::Move);
    TestTrue(TEXT("still: idle"), Dummy->GetGait() == ESandboxGait::Idle);
    Dummy->SetOrderPosture(EGroupOrder::Defend);
    Sandbox.Tick(20);
    TestTrue(TEXT("defending: guard"), Dummy->GetGait() == ESandboxGait::Guard);
    Dummy->SetMoveOrder(Dummy->GetActorLocation() + FVector(-600.f, 0.f, 0.f));
    Sandbox.Tick(20);
    TestTrue(TEXT("moving beats the guard"), Dummy->GetGait() == ESandboxGait::Jog);
    Dummy->ClearMoveOrder();
    Sandbox.Controller->SelectSlot(Dummy->GetSlot());
    Sandbox.Tick(60);
    TestTrue(TEXT("player controlled and still: idle"), Dummy->GetGait() == ESandboxGait::Idle);
    return true;
}

// The graph moves the legs, and an attack plays on the upper body while they keep going.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxUpperBodyTest, "SkirmishSandbox.Anim.AttackOverMovingLegs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxUpperBodyTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    ASandboxDummy* Brute = Swing.Brute;
    Brute->SetMoveOrder(Brute->GetActorLocation() + FVector(0.f, 600.f, 0.f));
    float HandAboveHead = -1000.f, LegLowest = 1000.f, LegHighest = -1000.f;
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        Swing.Sandbox.Tick(1);
        const USkeletalMeshComponent* Body = Brute->GetMesh();
        const float Hand = Body->GetSocketTransform(TEXT("RightHand_014"), RTS_Component).GetLocation().Z;
        const float Head = Body->GetSocketTransform(TEXT("Head_05"), RTS_Component).GetLocation().Z;
        const float Knee = Body->GetSocketTransform(TEXT("LeftLeg_016"), RTS_Component).GetLocation().Y;
        HandAboveHead = FMath::Max(HandAboveHead, Hand - Head);
        LegLowest = FMath::Min(LegLowest, Knee);
        LegHighest = FMath::Max(LegHighest, Knee);
    }
    TestTrue(TEXT("the swing raises the hand overhead"), HandAboveHead > 0.f);
    TestTrue(TEXT("the legs stride meanwhile"), LegHighest - LegLowest > 15.f);
    return true;
}

// The interval is a Project Settings value: swinging faster than the clip must still hit.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxShortIntervalTest, "SkirmishSandbox.Anim.StrikeShortInterval",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxShortIntervalTest::RunTest(const FString&)
{
    FSwing Swing;
    Swing.Rules.LargeUnit.Stats.AttackIntervalSeconds = 0.2f;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    Swing.Brute->SetFireRule(EFireRule::Seek);
    Swing.Sandbox.Tick(40);   // two thirds of a second: three swings
    TestTrue(TEXT("fast swings still land"), Swing.Damage() >= 2 * Swing.Rules.LargeUnit.Stats.MeleeDamage);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
