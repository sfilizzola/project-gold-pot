#include "Characters/SandboxArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SandboxTestWorld.h"
#include "Player/SandboxController.h"
#include "Characters/SandboxDummy.h"
#include "Map/SandboxArena.h"
#include "Characters/SandboxProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Match/SandboxGameMode.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMoveTest, "SkirmishSandbox.Movement.Move.OnlyPossessedMoves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxMoveTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);

    const auto& Squad = Sandbox.Controller->GetSquad();
    TArray<FVector2D> Start;
    for (const ASandboxDummy* Dummy : Squad) { Start.Add(XY(Dummy->GetActorLocation())); }

    APawn* Possessed = Sandbox.Controller->GetPawn();
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Possessed->AddMovementInput(FVector::ForwardVector, 1.f);
        Sandbox.Tick(1);
    }

    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        const float Moved = FVector2D::Distance(Start[Slot], XY(Squad[Slot]->GetActorLocation()));
        if (Squad[Slot] == Possessed) { TestTrue(TEXT("possessed dummy moved more than 10 cm"), Moved > 10.f); }
        else { TestTrue(FString::Printf(TEXT("slot %d stayed put"), Slot), Moved < 0.1f); }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFollowTest, "SkirmishSandbox.Movement.Follow.FollowersTrackTheActiveDummy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxFollowTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();
    APawn* Leader = Sandbox.Controller->GetPawn();

    // Followers need the leader to be moving away from them, so walk it along -X for two seconds.
    Become(Sandbox.Controller->GetSquad()[0], TEXT("Commander"));   // F follows the Commander, which this squad lacks
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->FollowCommander();
    TestTrue(TEXT("follow is on"), Sandbox.Controller->IsFollowing());
    TArray<float> StartDistance;
    for (const ASandboxDummy* Dummy : Squad) { StartDistance.Add(FVector2D::Distance(XY(Dummy->GetActorLocation()), XY(Leader->GetActorLocation()))); }
    for (int32 Frame = 0; Frame < 120; ++Frame)
    {
        Leader->AddMovementInput(-FVector::ForwardVector, 1.f);
        Sandbox.Tick(1);
    }
    // Let the followers catch up once the leader stops.
    Sandbox.Tick(240);
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        if (Squad[Slot] == Leader) { continue; }
        const float Now = FVector2D::Distance(XY(Squad[Slot]->GetActorLocation()), XY(Leader->GetActorLocation()));
        TestTrue(FString::Printf(TEXT("slot %d is following"), Slot), Squad[Slot]->IsFollowing());
        TestTrue(FString::Printf(TEXT("slot %d ended within 450 cm of the leader (was %.0f, now %.0f)"), Slot, StartDistance[Slot], Now), Now < 450.f);
    }

    // F never stops a follower; X does.
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->StopSelected();
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("nobody follows after stopping"), Dummy->IsFollowing()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxJumpCrouchTest, "SkirmishSandbox.Movement.Move.JumpAndCrouch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxJumpCrouchTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(60);   // settle onto the floor
    ACharacter* Body = Cast<ACharacter>(Sandbox.Controller->GetPawn());
    if (!TestNotNull(TEXT("possessed character"), Body)) { return false; }

    const float StandingHalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float RestZ = Body->GetActorLocation().Z;
    Sandbox.Controller->StartJump();
    float PeakZ = RestZ;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Sandbox.Tick(1);
        PeakZ = FMath::Max(PeakZ, Body->GetActorLocation().Z);
        Sandbox.Controller->StopJump();
    }
    TestTrue(FString::Printf(TEXT("jump rose more than 50 cm (peak %.0f above rest)"), PeakZ - RestZ), PeakZ - RestZ > 50.f);
    Sandbox.Tick(90);
    TestTrue(TEXT("landed again"), FMath::Abs(Body->GetActorLocation().Z - RestZ) < 5.f);

    Sandbox.Controller->StartCrouch();
    Sandbox.Tick(10);
    TestTrue(TEXT("is crouched"), Body->bIsCrouched);
    TestTrue(TEXT("capsule shrank"), Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() < StandingHalfHeight - 20.f);
    Sandbox.Controller->StopCrouch();
    Sandbox.Tick(10);
    TestFalse(TEXT("stood up again"), Body->bIsCrouched);
    TestTrue(TEXT("capsule restored"), FMath::IsNearlyEqual(Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), StandingHalfHeight, 1.f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMoveOrderTest, "SkirmishSandbox.Movement.Orders.MoveToPoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxMoveOrderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();
    const ASandboxDummy* Active = Cast<ASandboxDummy>(Sandbox.Controller->GetPawn());
    const FVector ActiveStart = Active->GetActorLocation();

    TestEqual(TEXT("with nothing selected a move order reaches nobody"), Sandbox.Controller->OrderMoveTo(FVector(-800.f, 0.f, 0.f)), 0);
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->StopSelected();   // defenders crouch; a move order must stand them up
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Tick(10);
    const FVector Goal(-800.f, 0.f, 0.f);
    TestEqual(TEXT("three dummies got the order"), Sandbox.Controller->OrderMoveTo(Goal), 3);
    for (const ASandboxDummy* Dummy : Squad) { TestEqual(TEXT("only the three AI dummies have orders"), Dummy->HasMoveOrder(), Dummy != Active); }
    Sandbox.Tick(480);   // 8 s at 450 cm/s covers any spawn point in the arena
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (Dummy == Active) { continue; }
        const float Left = FVector2D::Distance(XY(Dummy->GetActorLocation()), XY(Goal));
        TestFalse(FString::Printf(TEXT("slot %d finished its order"), Dummy->GetSlot()), Dummy->HasMoveOrder());
        // Three lone bodies stand abreast, about 185 cm apart.
        TestTrue(FString::Printf(TEXT("slot %d is within 260 cm of the goal (%.0f)"), Dummy->GetSlot(), Left), Left < 260.f);
        TestTrue(FString::Printf(TEXT("slot %d crouches again after arriving (Defend)"), Dummy->GetSlot()), Dummy->bIsCrouched);
    }
    TestTrue(TEXT("the controlled dummy did not move"), FVector::Dist2D(ActiveStart, Active->GetActorLocation()) < 1.f);

    // A Defend order cancels a walk in progress.
    Sandbox.Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f));
    Sandbox.Controller->StopSelected();
    TestEqual(TEXT("X cleared the selection"), Sandbox.Controller->GetRecipients().Num(), 0);
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("defend order cleared the move order"), Dummy->HasMoveOrder()); }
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
