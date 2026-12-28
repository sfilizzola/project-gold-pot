#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Movement/SkirmishMoveComponent.h"
#include "TestSupport/SkirmishTestWorld.h"
#include "GameFramework/Character.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoverWalksAPlainCharacterTest, "SkirmishSandbox.Movement.MoverWalksAPlainCharacter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FMoverWalksAPlainCharacterTest::RunTest(const FString&)
{
    const FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    // Beside the squad, clear of everyone.
    const FVector Start = Skirmish.Controller->GetSelection()->GetSquad()[0]->GetActorLocation() + FVector(0, 1500, 0);
    ACharacter* Body = Skirmish.World->SpawnActor<ACharacter>(Start, FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("body"), Body)) { return false; }
    Body->GetCharacterMovement()->bRunPhysicsWithNoController = true;
    Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    USkirmishMoveComponent* Mover = NewObject<USkirmishMoveComponent>(Body);
    Mover->RegisterComponent();
    const FVector Goal = Body->GetActorLocation() + FVector(500, 0, 0);
    Mover->SetMoveOrder(Goal);
    for (int32 Frame = 0; Frame < 180; ++Frame)
    {
        Skirmish.World->Tick(LEVELTICK_All, 1.f / 60.f);
        Mover->TickOrderedMove(1.f / 60.f);
        Body->GetCharacterMovement()->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
    }
    TestFalse(TEXT("the order is over"), Mover->HasMoveOrder());
    TestTrue(TEXT("it arrived"), FVector::Dist2D(Body->GetActorLocation(), Goal) <= 50.0);
    return true;
}

#endif
