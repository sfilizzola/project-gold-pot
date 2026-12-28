#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "TestSupport/SkirmishTestWorld.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishAnimInstance.h"
#include "EngineUtils.h"
#include "Animation/AnimSequence.h"

namespace
{
    // A Large (melee) unit standing against one block, with its swing just started.
    struct FSwing
    {
        FSkirmishTestWorld Skirmish;
        ASkirmishCharacter* Brute = nullptr;
        ASkirmishCharacter* Target = nullptr;

        bool Start()
        {
            if (!Skirmish.IsReady()) { return false; }
            Skirmish.Tick(30);
            Target = SpawnEnemy(Skirmish, FVector2D(400.f, 0.f));
            if (!Target) { return false; }
            Brute = Skirmish.Controller->GetSelection()->GetSquad()[2];
            Become(Brute, TEXT("Brute"));
            Brute->SetActorLocation(Target->GetActorLocation() + FVector(-(EnemySizeCm * 0.5f + 70.f), 0.f, 0.f));
            Brute->GetAttack()->TickAttack(0.1f, true);
            Skirmish.Controller->GetMatch()->GetBattle()->Resolve();
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishGaitBySizeTest, "SkirmishSandbox.Characters.Anim.GaitBySize",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishGaitBySizeTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);
    ASkirmishCharacter* Character = Skirmish.Controller->GetSelection()->GetSquad()[1];

    for (const TCHAR* Unit : { TEXT("Guards"), TEXT("Archers"), TEXT("Brute"), TEXT("Commander") })
    {
        // The Unit type is applied after spawning, as the team builder does.
        Become(Character, Unit);

        Character->GetMover()->SetMoveOrder(Character->GetActorLocation() + FVector(-600.f, 0.f, 0.f));
        Skirmish.Tick(20);
        const USkirmishAnimInstance* Anim = Cast<USkirmishAnimInstance>(Character->GetMesh()->GetAnimInstance());
        if (!TestNotNull(TEXT("the blueprint drives the mesh"), Anim)) { return false; }
        TestEqual(TEXT("moving gait"), Anim->GaitIndex, static_cast<int32>(ESkirmishGait::Jog));
        TestEqual(TEXT("both clips report Walk"), Character->GetAnimName(), FString(TEXT("Walk")));
        // The legs follow the speed the unit really has.
        const float Expected = Character->GaitRate(Character->GetVelocity().Size2D());
        TestTrue(TEXT("play rate follows velocity"),
            FMath::IsNearlyEqual(Anim->PlayRate, Expected, 0.05f));
        Character->GetMover()->ClearMoveOrder();
        Skirmish.Tick(60);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishPlayRateTest, "SkirmishSandbox.Characters.Anim.PlayRate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishPlayRateTest::RunTest(const FString&)
{
    // The stand-in is the Dwarf Warrior (run clip at 150 cm/s) stretched from a 75 to a 96 cm half height.
    const ASkirmishCharacter* StandIn = GetDefault<ASkirmishCharacter>();
    const float Run = 192.f;
    TestEqual(TEXT("at its clip speed"), StandIn->GaitRate(Run), 1.f);
    TestEqual(TEXT("half the speed, half the rate"), StandIn->GaitRate(Run * 0.5f), 0.5f);
    TestEqual(TEXT("slowest rate"), StandIn->GaitRate(1.f), 0.3f);
    TestEqual(TEXT("fastest rate"), StandIn->GaitRate(1.e6f), 4.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishGaitPriorityTest, "SkirmishSandbox.Characters.Anim.GaitPriority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishGaitPriorityTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);
    ASkirmishCharacter* Character = Skirmish.Controller->GetSelection()->GetSquad()[1];
    Character->SetPosture(ESkirmishPosture::Ready);
    TestTrue(TEXT("still: idle"), Character->GetGait() == ESkirmishGait::Idle);
    Character->SetPosture(ESkirmishPosture::Guard);
    Skirmish.Tick(20);
    TestTrue(TEXT("defending: guard"), Character->GetGait() == ESkirmishGait::Guard);
    Character->GetMover()->SetMoveOrder(Character->GetActorLocation() + FVector(-600.f, 0.f, 0.f));
    Skirmish.Tick(20);
    TestTrue(TEXT("moving beats the guard"), Character->GetGait() == ESkirmishGait::Jog);
    Character->GetMover()->ClearMoveOrder();
    Skirmish.Controller->GetSelection()->SelectSlot(Character->GetSlot());
    Skirmish.Tick(60);
    TestTrue(TEXT("player controlled and still: idle"), Character->GetGait() == ESkirmishGait::Idle);
    return true;
}

// The graph moves the legs, and an attack plays on the upper body while they keep going.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishUpperBodyTest, "SkirmishSandbox.Characters.Anim.AttackOverMovingLegs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishUpperBodyTest::RunTest(const FString&)
{
    FSwing Swing;
    if (!TestTrue(TEXT("swing started"), Swing.Start())) { return false; }
    ASkirmishCharacter* Brute = Swing.Brute;
    Brute->GetMover()->SetMoveOrder(Brute->GetActorLocation() + FVector(0.f, 600.f, 0.f));
    float HandAboveHead = -1000.f, LegLowest = 1000.f, LegHighest = -1000.f;
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        Swing.Skirmish.Tick(1);
        const USkeletalMeshComponent* Body = Brute->GetMesh();
        const float Hand = Body->GetSocketTransform(TEXT("hand_r"), RTS_Component).GetLocation().Z;
        const float Head = Body->GetSocketTransform(TEXT("head"), RTS_Component).GetLocation().Z;
        if (Frame == 0) { TestTrue(TEXT("bones exist"), Body->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE
            && Body->GetBoneIndex(TEXT("head")) != INDEX_NONE && Body->GetBoneIndex(TEXT("calf_l")) != INDEX_NONE); }
        const float Knee = Body->GetSocketTransform(TEXT("calf_l"), RTS_Component).GetLocation().Y;
        HandAboveHead = FMath::Max(HandAboveHead, Hand - Head);
        LegLowest = FMath::Min(LegLowest, Knee);
        LegHighest = FMath::Max(LegHighest, Knee);
    }
    TestTrue(FString::Printf(TEXT("the swing raises the hand overhead (%.1f)"), HandAboveHead), HandAboveHead > 0.f);
    TestTrue(FString::Printf(TEXT("the legs stride meanwhile (%.1f)"), LegHighest - LegLowest), LegHighest - LegLowest > 15.f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
