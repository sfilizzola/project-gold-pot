#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"

namespace
{
    // A throwaway game world running the real ASandboxGameMode with one controller and its squad.
    struct FSandboxTestWorld
    {
        UWorld* World = nullptr;
        UGameInstance* GameInstance = nullptr;
        ASandboxGameMode* GameMode = nullptr;
        ASandboxController* Controller = nullptr;

        FSandboxTestWorld()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SandboxTestWorld"));
            if (!World) { return; }
            FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
            GameInstance = NewObject<UGameInstance>(GEngine);
            GameInstance->AddToRoot();
            Context.OwningGameInstance = GameInstance;
            Context.SetCurrentWorld(World);
            World->SetGameInstance(GameInstance);
            World->SetGameMode(FURL());
            GameMode = Cast<ASandboxGameMode>(World->GetAuthGameMode());
            World->InitializeActorsForPlay(FURL());
            World->BeginPlay();
            if (!GameMode) { return; }
            Controller = World->SpawnActor<ASandboxController>();
            if (!Controller) { return; }
            // No ULocalPlayer exists here, so mark the controller local or CharacterMovement ignores its input.
            Controller->SetAsLocalPlayerController();
            GameMode->RestartPlayer(Controller);
        }

        ~FSandboxTestWorld()
        {
            if (!World) { return; }
            GEngine->DestroyWorldContext(World);
            for (TActorIterator<AActor> It(World); It; ++It) { It->RouteEndPlay(EEndPlayReason::EndPlayInEditor); }
            World->DestroyWorld(false);
            if (GameInstance) { GameInstance->RemoveFromRoot(); }
        }

        bool IsReady() const { return World && GameMode && Controller && Controller->GetSquad().Num() > 0; }
        void Tick(int32 Frames, float DeltaSeconds = 1.f / 60.f)
        {
            for (int32 Frame = 0; Frame < Frames; ++Frame)
            {
                World->Tick(LEVELTICK_All, DeltaSeconds);
                // In this bare test world the engine scheduler never ticks the actors' components
                // (measured: pending input is never consumed), so tick the movement explicitly.
                for (ASandboxDummy* Dummy : Controller->GetSquad())
                {
                    if (Dummy->IsFollowing() || Dummy->HasMoveOrder()) { Dummy->Tick(DeltaSeconds); }   // queues the follow input
                    Dummy->GetCharacterMovement()->TickComponent(DeltaSeconds, LEVELTICK_All, nullptr);
                }
            }
        }
    };

    FVector2D XY(const FVector& V) { return FVector2D(V.X, V.Y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSpawnTest, "SkirmishSandbox.Spawn.FourDummiesInsideArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxSpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);

    const auto& Squad = Sandbox.Controller->GetSquad();
    TestEqual(TEXT("dummy count"), Squad.Num(), 4);
    const float HalfArenaCm = ASandboxGameMode::ArenaSizeMeters * 100.f / 2.f;
    for (const ASandboxDummy* Dummy : Squad)
    {
        const FVector Location = Dummy->GetActorLocation();
        TestTrue(FString::Printf(TEXT("slot %d inside arena"), Dummy->GetSlot()),
            FMath::Abs(Location.X) < HalfArenaCm && FMath::Abs(Location.Y) < HalfArenaCm);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSwitchTest, "SkirmishSandbox.Switch.SelectByIndexAndCycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxSwitchTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(5);

    const auto& Squad = Sandbox.Controller->GetSquad();
    for (int32 Slot : {1, 3, 2, 0})
    {
        Sandbox.Controller->SelectSlot(Slot);
        TestEqual(FString::Printf(TEXT("active slot after SelectSlot(%d)"), Slot), Sandbox.Controller->GetActiveSlot(), Slot);
        TestTrue(FString::Printf(TEXT("possessed pawn is slot %d"), Slot), Sandbox.Controller->GetPawn() == Squad[Slot]);
    }
    // Cycling from slot 0 visits 1, 2, 3 and wraps to 0.
    for (int32 Expected : {1, 2, 3, 0})
    {
        Sandbox.Controller->SelectNext();
        TestEqual(FString::Printf(TEXT("active slot after SelectNext toward %d"), Expected), Sandbox.Controller->GetActiveSlot(), Expected);
        TestTrue(TEXT("possessed pawn follows the cycle"), Sandbox.Controller->GetPawn() == Squad[Expected]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMoveTest, "SkirmishSandbox.Move.OnlyPossessedMoves",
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFollowTest, "SkirmishSandbox.Follow.FollowersTrackTheActiveDummy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxFollowTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();
    APawn* Leader = Sandbox.Controller->GetPawn();

    // Followers need the leader to be moving away from them, so walk it along -X for two seconds.
    Sandbox.Controller->ToggleFollow();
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

    Sandbox.Controller->ToggleFollow();
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("nobody follows after toggling off"), Dummy->IsFollowing()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxJumpCrouchTest, "SkirmishSandbox.Move.JumpAndCrouch",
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStanceTest, "SkirmishSandbox.Stance.GroupOrdersAndPosture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStanceTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();

    Sandbox.Controller->SetStanceDefend();
    Sandbox.Tick(10);
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        if (Squad[Slot] == Sandbox.Controller->GetPawn())
        {
            TestEqual(TEXT("the controlled dummy keeps its own stance"), Squad[Slot]->GetStance(), EDummyStance::Idle);
            TestFalse(TEXT("the controlled dummy is not crouched"), Squad[Slot]->bIsCrouched);
        }
        else
        {
            TestEqual(FString::Printf(TEXT("slot %d is defending"), Slot), Squad[Slot]->GetStance(), EDummyStance::Defend);
            TestTrue(FString::Printf(TEXT("slot %d crouches while defending"), Slot), Squad[Slot]->bIsCrouched);
        }
    }

    // Take slot 1 out of the command group: an attack order must not reach it.
    Sandbox.Controller->ToggleCommandGroup(1);
    Sandbox.Controller->SetStanceAttack();
    TestEqual(TEXT("slot 1 kept Defend"), Squad[1]->GetStance(), EDummyStance::Defend);
    TestEqual(TEXT("slot 2 now attacks"), Squad[2]->GetStance(), EDummyStance::Attack);
    Sandbox.Tick(10);
    TestFalse(TEXT("an attacking dummy stands up"), Squad[2]->bIsCrouched);

    // Switching to a defending dummy stands it up; the previously controlled one picks its stance back up.
    Sandbox.Controller->SelectSlot(1);
    Sandbox.Tick(10);
    TestFalse(TEXT("the newly controlled dummy stands"), Squad[1]->bIsCrouched);
    Sandbox.Controller->ToggleFollow();
    TestTrue(TEXT("follow turns on for the group"), Sandbox.Controller->IsFollowing());
    Sandbox.Controller->ToggleFollow();
    TestFalse(TEXT("follow turns off again"), Sandbox.Controller->IsFollowing());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMoveOrderTest, "SkirmishSandbox.Orders.MoveToPoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxMoveOrderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();
    const ASandboxDummy* Active = Cast<ASandboxDummy>(Sandbox.Controller->GetPawn());
    const FVector ActiveStart = Active->GetActorLocation();

    Sandbox.Controller->SetStanceDefend();   // defenders crouch; a move order must stand them up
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
        TestTrue(FString::Printf(TEXT("slot %d is within 200 cm of the goal (%.0f)"), Dummy->GetSlot(), Left), Left < 200.f);
        TestTrue(FString::Printf(TEXT("slot %d crouches again after arriving (Defend)"), Dummy->GetSlot()), Dummy->bIsCrouched);
    }
    TestTrue(TEXT("the controlled dummy did not move"), FVector::Dist2D(ActiveStart, Active->GetActorLocation()) < 1.f);

    // A stance order cancels a walk in progress.
    Sandbox.Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f));
    Sandbox.Controller->SetStanceIdle();
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("stance order cleared the move order"), Dummy->HasMoveOrder()); }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
