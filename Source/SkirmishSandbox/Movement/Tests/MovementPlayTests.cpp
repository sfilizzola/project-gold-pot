#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishTestWorld.h"
#include "Game/SkirmishController.h"
#include "Characters/SkirmishCharacter.h"
#include "Map/SkirmishArena.h"
#include "Characters/SkirmishProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Movement/SkirmishFormation.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"

namespace
{
    FVector2D XY(const FVector& V) { return FVector2D(V.X, V.Y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishMoveTest, "SkirmishSandbox.Movement.Move.OnlyPossessedMoves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishMoveTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);

    const auto& Squad = Skirmish.Controller->GetSelection()->GetSquad();
    TArray<FVector2D> Start;
    for (const ASkirmishCharacter* Character : Squad) { Start.Add(XY(Character->GetActorLocation())); }

    APawn* Possessed = Skirmish.Controller->GetPawn();
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Possessed->AddMovementInput(FVector::ForwardVector, 1.f);
        Skirmish.Tick(1);
    }

    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        const float Moved = FVector2D::Distance(Start[Slot], XY(Squad[Slot]->GetActorLocation()));
        if (Squad[Slot] == Possessed) { TestTrue(TEXT("possessed character moved more than 10 cm"), Moved > 10.f); }
        else { TestTrue(FString::Printf(TEXT("slot %d stayed put"), Slot), Moved < 0.1f); }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishFollowTest, "SkirmishSandbox.Movement.Follow.FollowersTrackTheActiveCharacter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishFollowTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);
    const auto& Squad = Skirmish.Controller->GetSelection()->GetSquad();
    APawn* Leader = Skirmish.Controller->GetPawn();

    // Followers need the leader to be moving away from them, so walk it along -X for two seconds.
    Become(Skirmish.Controller->GetSelection()->GetSquad()[0], TEXT("Commander"));   // F follows the Commander, which this squad lacks
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("follow is on"), Skirmish.Controller->GetSelection()->IsFollowing());
    TArray<float> StartDistance;
    for (const ASkirmishCharacter* Character : Squad) { StartDistance.Add(FVector2D::Distance(XY(Character->GetActorLocation()), XY(Leader->GetActorLocation()))); }
    for (int32 Frame = 0; Frame < 120; ++Frame)
    {
        Leader->AddMovementInput(-FVector::ForwardVector, 1.f);
        Skirmish.Tick(1);
    }
    // Let the followers catch up once the leader stops.
    Skirmish.Tick(240);
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        if (Squad[Slot] == Leader) { continue; }
        const float Now = FVector2D::Distance(XY(Squad[Slot]->GetActorLocation()), XY(Leader->GetActorLocation()));
        TestTrue(FString::Printf(TEXT("slot %d is following"), Slot), Squad[Slot]->GetMover()->IsFollowing());
        TestTrue(FString::Printf(TEXT("slot %d ended within 450 cm of the leader (was %.0f, now %.0f)"), Slot, StartDistance[Slot], Now), Now < 450.f);
    }

    // F never stops a follower; X does.
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetOrderInput()->StopSelected();
    for (const ASkirmishCharacter* Character : Squad) { TestFalse(TEXT("nobody follows after stopping"), Character->GetMover()->IsFollowing()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishJumpCrouchTest, "SkirmishSandbox.Movement.Move.JumpAndCrouch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishJumpCrouchTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(60);   // settle onto the floor
    ACharacter* Body = Cast<ACharacter>(Skirmish.Controller->GetPawn());
    if (!TestNotNull(TEXT("possessed character"), Body)) { return false; }

    const float StandingHalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float RestZ = Body->GetActorLocation().Z;
    Skirmish.Controller->StartJump();
    float PeakZ = RestZ;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Skirmish.Tick(1);
        PeakZ = FMath::Max(PeakZ, Body->GetActorLocation().Z);
        Skirmish.Controller->StopJump();
    }
    TestTrue(FString::Printf(TEXT("jump rose more than 50 cm (peak %.0f above rest)"), PeakZ - RestZ), PeakZ - RestZ > 50.f);
    Skirmish.Tick(90);
    TestTrue(TEXT("landed again"), FMath::Abs(Body->GetActorLocation().Z - RestZ) < 5.f);

    Skirmish.Controller->StartCrouch();
    Skirmish.Tick(10);
    TestTrue(TEXT("is crouched"), Body->bIsCrouched);
    TestTrue(TEXT("capsule shrank"), Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() < StandingHalfHeight - 20.f);
    Skirmish.Controller->StopCrouch();
    Skirmish.Tick(10);
    TestFalse(TEXT("stood up again"), Body->bIsCrouched);
    TestTrue(TEXT("capsule restored"), FMath::IsNearlyEqual(Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), StandingHalfHeight, 1.f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishMoveOrderTest, "SkirmishSandbox.Movement.Orders.MoveToPoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishMoveOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);
    const auto& Squad = Skirmish.Controller->GetSelection()->GetSquad();
    const ASkirmishCharacter* Active = Cast<ASkirmishCharacter>(Skirmish.Controller->GetPawn());
    const FVector ActiveStart = Active->GetActorLocation();

    TestEqual(TEXT("with nothing selected a move order reaches the controlled group only"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(FVector(-800.f, 0.f, 0.f)), 1);
    Skirmish.Controller->GetOrderInput()->StopSelected();   // back in hand
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetOrderInput()->StopSelected();   // defenders crouch; a move order must stand them up
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Tick(10);
    const FVector Goal(-800.f, 0.f, 0.f);
    TestEqual(TEXT("three characters got the order"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(Goal), 3);
    for (const ASkirmishCharacter* Character : Squad) { TestEqual(TEXT("only the three AI characters have orders"), Character->GetMover()->HasMoveOrder(), Character != Active); }
    Skirmish.Tick(480);   // 8 s at 450 cm/s covers any spawn point in the arena
    for (const ASkirmishCharacter* Character : Squad)
    {
        if (Character == Active) { continue; }
        const float Left = FVector2D::Distance(XY(Character->GetActorLocation()), XY(Goal));
        TestFalse(FString::Printf(TEXT("slot %d finished its order"), Character->GetSlot()), Character->GetMover()->HasMoveOrder());
        // Three lone bodies stand abreast, about 185 cm apart.
        TestTrue(FString::Printf(TEXT("slot %d is within 260 cm of the goal (%.0f)"), Character->GetSlot(), Left), Left < 260.f);
        TestTrue(FString::Printf(TEXT("slot %d crouches again after arriving (Defend)"), Character->GetSlot()), Character->bIsCrouched);
    }
    TestTrue(TEXT("the controlled character did not move"), FVector::Dist2D(ActiveStart, Active->GetActorLocation()) < 1.f);

    // A Defend order cancels a walk in progress.
    Skirmish.Controller->GetOrderInput()->OrderMoveTo(FVector(800.f, 0.f, 0.f));
    Skirmish.Controller->GetOrderInput()->StopSelected();
    TestEqual(TEXT("X cleared the selection"), Skirmish.Controller->GetSelection()->GetRecipients().Num(), 0);
    for (const ASkirmishCharacter* Character : Squad) { TestFalse(TEXT("defend order cleared the move order"), Character->GetMover()->HasMoveOrder()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishFormationShapeTest, "SkirmishSandbox.Movement.Team.FormationShapes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishFormationShapeTest::RunTest(const FString&)
{
    const float S = 100.f;
    const TArray<FVector2D> Square = SkirmishFormationOffsets(4, S);
    if (!TestEqual(TEXT("square has four spots"), Square.Num(), 4)) { return false; }
    TestTrue(TEXT("the anchor is at the origin"), Square[0].IsZero());
    TestEqual(TEXT("square: all neighbours one spacing apart (0-1)"), float(FVector2D::Distance(Square[0], Square[1])), S, 0.5f);
    TestEqual(TEXT("square: (0-2)"), float(FVector2D::Distance(Square[0], Square[2])), S, 0.5f);
    TestEqual(TEXT("square: diagonal"), float(FVector2D::Distance(Square[0], Square[3])), S * 1.41421356f, 0.5f);

    const TArray<FVector2D> Triangle = SkirmishFormationOffsets(3, S);
    TestEqual(TEXT("triangle has three spots"), Triangle.Num(), 3);
    TestTrue(TEXT("triangle: the two rear members sit behind the anchor"), Triangle[1].X < 0.f && Triangle[2].X < 0.f);
    TestEqual(TEXT("triangle: rear members mirror each other"), float(Triangle[1].Y), float(-Triangle[2].Y), 0.01f);

    TestEqual(TEXT("a lone character"), SkirmishFormationOffsets(1, S).Num(), 1);
    TestEqual(TEXT("two side by side"), SkirmishFormationOffsets(2, S).Num(), 2);
    TestEqual(TEXT("nobody"), SkirmishFormationOffsets(0, S).Num(), 0);
    return true;
}

#endif
