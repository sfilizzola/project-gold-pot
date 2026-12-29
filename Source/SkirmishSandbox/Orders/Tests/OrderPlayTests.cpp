#include "Player/SkirmishNoticeComponent.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishStanceTest, "SkirmishSandbox.Orders.Stance.GroupOrdersAndPosture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishStanceTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);
    const auto& Squad = Skirmish.Controller->GetSelection()->GetSquad();

    const auto Kind = [&Skirmish](int32 Slot) { return Skirmish.Controller->GetMatch()->GetCommands()->GetOrder(Slot).Kind; };
    const FVector Far(1500.f, 0.f, 0.f);
    Become(Squad[0], TEXT("Commander"));   // F follows the Commander, which this squad lacks

    // With nothing selected an order reaches the controlled group only; X takes it back in hand.
    TestEqual(TEXT("one group is sent"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(Far, 0.f, EGroupOrder::AttackMove), 1);
    TestTrue(TEXT("the controlled one"), Kind(0) == EGroupOrder::AttackMove);
    for (int32 Slot = 1; Slot < Squad.Num(); ++Slot) { TestTrue(TEXT("still defending"), Kind(Slot) == EGroupOrder::Defend); }
    Skirmish.Controller->GetOrderInput()->StopSelected();
    Skirmish.Controller->GetSelection()->SelectSlot(1);
    Skirmish.Tick(10);
    TestTrue(TEXT("unit 1 defends once let go"), Kind(0) == EGroupOrder::Defend);
    TestTrue(TEXT("a released defender crouches"), Squad[0]->bIsCrouched);
    Skirmish.Controller->GetSelection()->SelectSlot(0);
    Skirmish.Tick(10);

    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetOrderInput()->StopSelected();
    Skirmish.Tick(10);
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        if (Squad[Slot] == Skirmish.Controller->GetPawn())
        {
            TestFalse(TEXT("the controlled character is not crouched"), Squad[Slot]->bIsCrouched);
        }
        else
        {
            TestTrue(FString::Printf(TEXT("slot %d is defending"), Slot), Kind(Slot) == EGroupOrder::Defend);
            TestTrue(FString::Printf(TEXT("slot %d crouches while defending"), Slot), Squad[Slot]->bIsCrouched);
        }
    }

    // Take slot 1 out of the selection: an attack order must not reach it.
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    TestEqual(TEXT("two are sent"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(Far, 0.f, EGroupOrder::AttackMove), 2);
    TestTrue(TEXT("the controlled character keeps its own order"), Kind(0) == EGroupOrder::Defend);
    TestTrue(TEXT("slot 1 kept Defend"), Kind(1) == EGroupOrder::Defend);
    TestTrue(TEXT("slot 2 now attacks"), Kind(2) == EGroupOrder::AttackMove);
    Skirmish.Tick(10);
    TestFalse(TEXT("an attacking character stands up"), Squad[2]->bIsCrouched);

    // Select only slot 2 (Shift+3 style): a later order reaches it and nobody else.
    Skirmish.Controller->GetSelection()->SelectSlot(0);
    TestTrue(TEXT("pressing your own group keeps the selection"), Skirmish.Controller->GetSelection()->IsInCommandGroup(2));
    Skirmish.Controller->GetSelection()->SelectSlot(1);
    Skirmish.Controller->GetSelection()->SelectSlot(0);
    TestFalse(TEXT("switching group clears the selection"), Skirmish.Controller->GetSelection()->IsInCommandGroup(2));
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(2);
    Skirmish.Controller->GetOrderInput()->StopSelected();
    TestTrue(TEXT("the selected unit obeys"), Kind(2) == EGroupOrder::Defend);
    TestTrue(TEXT("an unselected unit keeps its order"), Kind(3) == EGroupOrder::AttackMove);

    // Switching to a Group told to defend leaves it at that; taken in hand it stands up.
    Skirmish.Controller->GetSelection()->SelectSlot(1);
    Skirmish.Tick(10);
    UGroupCommandComponent* Commands = Skirmish.Controller->GetMatch()->GetCommands();
    TestTrue(TEXT("switching into an order keeps it"), !Commands->IsControlledInHand() && Squad[1]->bIsCrouched);
    Commands->TakeControlledInHand();
    Skirmish.Tick(10);
    TestFalse(TEXT("in hand it stands"), Squad[1]->bIsCrouched);
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("follow turns on for the group"), Skirmish.Controller->GetSelection()->IsFollowing());
    Skirmish.Controller->GetSelection()->SelectAllForCommand();
    Skirmish.Controller->GetOrderInput()->StopSelected();
    TestFalse(TEXT("follow turns off again"), Skirmish.Controller->GetSelection()->IsFollowing());
    return true;
}

#endif
