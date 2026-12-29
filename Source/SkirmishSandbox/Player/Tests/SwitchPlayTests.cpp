#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishOrderTestHelpers.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishSwitchTest, "SkirmishSandbox.Player.Switch.SelectByIndexAndCycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishSwitchTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(5);

    const auto& Squad = Skirmish.Controller->GetSelection()->GetSquad();
    for (int32 Slot : {1, 3, 2, 0})
    {
        Skirmish.Controller->GetSelection()->SelectSlot(Slot);
        TestEqual(FString::Printf(TEXT("active slot after SelectSlot(%d)"), Slot), Skirmish.Controller->GetSelection()->GetActiveSlot(), Slot);
        TestTrue(FString::Printf(TEXT("possessed pawn is slot %d"), Slot), Skirmish.Controller->GetPawn() == Squad[Slot]);
    }
    // Cycling from slot 0 visits 1, 2, 3 and wraps to 0.
    for (int32 Expected : {1, 2, 3, 0})
    {
        Skirmish.Controller->GetSelection()->SelectNext();
        TestEqual(FString::Printf(TEXT("active slot after SelectNext toward %d"), Expected), Skirmish.Controller->GetSelection()->GetActiveSlot(), Expected);
        TestTrue(TEXT("possessed pawn follows the cycle"), Skirmish.Controller->GetPawn() == Squad[Expected]);
    }
    // Cycling backwards from slot 0 wraps to the last group, then walks down.
    for (int32 Expected : {3, 2, 1, 0})
    {
        Skirmish.Controller->GetSelection()->SelectPrevious();
        TestEqual(FString::Printf(TEXT("active slot after SelectPrevious toward %d"), Expected), Skirmish.Controller->GetSelection()->GetActiveSlot(), Expected);
        TestTrue(TEXT("possessed pawn follows the backwards cycle"), Skirmish.Controller->GetPawn() == Squad[Expected]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishGroupControlTest, "SkirmishSandbox.Player.Team.PlayerControlsWholeGroups",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishGroupControlTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;

    // A Commander, a Small Group (4) and a Medium Group (3): three groups, eight characters.
    Skirmish.bFight = false;
    SpawnCodes(Skirmish, TEXT("C1,S1,M1"), ESkirmishArmy::Elves);   // the plain four-member stand-in formation
    Skirmish.Tick(60);
    if (!TestEqual(TEXT("eight characters"), Controller->GetSelection()->GetSquad().Num(), 8)) { return false; }
    TestEqual(TEXT("three groups"), Controller->GetSelection()->GetGroupCount(), 3);
    TestEqual(TEXT("group sizes"), Controller->GetSelection()->GetGroupMembers(0).Num() * 100 + Controller->GetSelection()->GetGroupMembers(1).Num() * 10 + Controller->GetSelection()->GetGroupMembers(2).Num(), 143);

    // The player controls the first group through its anchor only.
    TestEqual(TEXT("first group is active"), Controller->GetSelection()->GetActiveGroup(), 0);
    Controller->GetSelection()->SelectGroup(1);
    TestEqual(TEXT("small group active"), Controller->GetSelection()->GetActiveGroup(), 1);
    ASkirmishCharacter* Anchor = Controller->GetSelection()->GetGroupAnchor(1);
    TestTrue(TEXT("the anchor is the possessed pawn"), Controller->GetPawn() == Anchor);
    // Selecting a member by squad index controls the group, never the member.
    const TArray<ASkirmishCharacter*> Members = Controller->GetSelection()->GetGroupMembers(1);
    TestEqual(TEXT("four members"), Members.Num(), 4);
    Controller->GetSelection()->SelectSlot(Controller->GetSelection()->GetSquad().Find(Members[3]));
    TestTrue(TEXT("still the anchor possessed"), Controller->GetPawn() == Anchor);
    for (int32 i = 1; i < Members.Num(); ++i) { TestTrue(TEXT("members follow the anchor"), Members[i]->GetMover()->IsFollowing()); }

    // Walk the anchor: the whole group comes along and keeps its shape.
    Controller->SetControlRotation(FRotator(0.f, 0.f, 0.f));
    const FVector Start = Anchor->GetActorLocation();
    float WorstSpread = 0.f;   // while walking, nobody may stray from the anchor by more than the formation plus a little
    for (int32 Frame = 0; Frame < 240; ++Frame)
    {
        Anchor->AddMovementInput(FVector::ForwardVector, 1.f);
        Skirmish.Tick(1);
        if (Frame > 90)
        {
            for (int32 i = 1; i < Members.Num(); ++i) { WorstSpread = FMath::Max(WorstSpread, FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation())); }
        }
    }
    TestTrue(FString::Printf(TEXT("the group walks as one body (worst spread %.0f cm)"), WorstSpread), WorstSpread < 360.f);
    Skirmish.Tick(120);   // let the members catch up
    TestTrue(TEXT("the anchor walked"), FVector::Dist2D(Start, Anchor->GetActorLocation()) > 500.f);
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        TestTrue(FString::Printf(TEXT("member %d stays near the anchor (%.0f cm)"), i, FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation())),
            FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation()) < 400.f);
    }

    // One pace: every member walks no faster than the group's slowest.
    float Slowest = 1e9f;
    for (const ASkirmishCharacter* Member : Members) { Slowest = FMath::Min(Slowest, Member->GetReach().SpeedCmPerSecond); }
    for (const ASkirmishCharacter* Member : Members)
    {
        TestTrue(TEXT("member speed is capped to the group's slowest (plus the catch-up boost)"),
            Member->GetCharacterMovement()->MaxWalkSpeed <= Slowest * 1.31f);
    }

    // The camera sits close behind a lone Commander and further back for a group, centred on the group.
    Controller->GetSelection()->SelectGroup(0);
    TestEqual(TEXT("group 0 active"), Controller->GetSelection()->GetActiveGroup(), 0);
    Skirmish.Tick(300);
    ASkirmishCharacter* CommanderAnchor = Controller->GetSelection()->GetGroupAnchor(0);
    const float CommanderArm = CommanderAnchor->GetCameraRig()->GetCameraArmLength();
    Controller->GetSelection()->SelectGroup(2);
    TestEqual(TEXT("group 2 active"), Controller->GetSelection()->GetActiveGroup(), 2);
    Skirmish.Tick(300);
    const float GroupArm = Controller->GetSelection()->GetGroupAnchor(2)->GetCameraRig()->GetCameraArmLength();
    TestTrue(FString::Printf(TEXT("a group camera (%.0f) sits further back than a Commander's (%.0f)"), GroupArm, CommanderArm), GroupArm > CommanderArm * 1.3f);

    // Tab cycles groups, not characters.
    Controller->GetSelection()->SelectGroup(1);
    Controller->GetSelection()->SelectNext();
    TestEqual(TEXT("next group"), Controller->GetSelection()->GetActiveGroup(), 2);
    Controller->GetSelection()->SelectNext();
    TestEqual(TEXT("wraps to the first group"), Controller->GetSelection()->GetActiveGroup(), 0);

    // Orders reach whole groups: an order drives every member of every selected group except the controlled one.
    Controller->GetSelection()->SelectAllForCommand();
    TestEqual(TEXT("two groups sent"), Controller->GetOrderInput()->OrderMoveTo(FVector(800.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove), 2);
    for (const ASkirmishCharacter* Character : Controller->GetSelection()->GetSquad())
    {
        const EFireRule Wanted = Controller->GetSelection()->GroupIndexOf(Character) == 0 ? EFireRule::None : EFireRule::Seek;   // group 0 is the Commander, in the player's hands
        TestTrue(TEXT("the attack reached the other groups only"), Character->GetAttack()->GetFireRule() == Wanted);
    }
    Controller->GetOrderInput()->StopSelected();
    for (const ASkirmishCharacter* Character : Controller->GetSelection()->GetSquad())
    {
        TestTrue(TEXT("defend reached every member"), Character->GetAttack()->GetFireRule() == (Controller->GetSelection()->GroupIndexOf(Character) == 0 ? EFireRule::None : EFireRule::FromSpot));
    }
    Controller->GetSelection()->SelectAllForCommand();

    // A move order sends the other groups' anchors; members follow.
    TestEqual(TEXT("two groups got the order"), Controller->GetOrderInput()->OrderMoveTo(FVector(800.f, 0.f, 0.f)), 2);
    int32 WithOrder = 0;
    for (const ASkirmishCharacter* Character : Controller->GetSelection()->GetSquad()) { WithOrder += Character->GetMover()->HasMoveOrder(); }
    TestEqual(TEXT("only the two anchors hold the order"), WithOrder, 2);

    // Losing a member keeps the group and closes the formation to the survivors.
    ASkirmishCharacter* Lost = Members[2];
    Lost->Destroy();
    Controller->GetSelection()->SelectGroup(1);
    TestEqual(TEXT("three survivors"), Controller->GetSelection()->GetGroupMembers(1).Num(), 3);
    TestEqual(TEXT("still three groups"), Controller->GetSelection()->GetGroupCount(), 3);
    return true;
}

// Only a Group left in hand is set on the enemy picked for it: one carrying out an Order keeps the Order.
ORDER_TEST(FSwitchPickTest, "Player.Switch.PickGoesOnFromHandOnly")
bool FSwitchPickTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(At(C, 0)) + FVector2D(1500.0, 0.0));
    Enemy->SetSeen(true);
    const int32 Foe = C->GetMatch()->GetEnemyCommands()->GetRoster()->GroupIndexOf(Enemy);

    C->GetMatch()->GetBattle()->Pick(0, 0, Foe);
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("left in hand, it goes for the pick"), Commands->GetOrder(0).Kind == EGroupOrder::AttackTarget);
    C->GetSelection()->SelectGroup(0);
    TestTrue(TEXT("and is in hand again on return"), Commands->IsControlledInHand() && !Commands->HasExplicitOrder(0));

    FGroupOrder Stay;
    Stay.Goal = At(C, 0);
    Commands->Issue(0, Stay);
    C->GetMatch()->GetBattle()->Pick(0, 0, Foe);
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("under an order, it keeps it"), Commands->GetOrder(0).Kind == EGroupOrder::Defend && Commands->HasExplicitOrder(0));

    // A movement pause reads as in hand, yet the Group still has its order.
    C->GetSelection()->SelectGroup(0);
    C->MoveForward(1.f);
    TestTrue(TEXT("paused"), Commands->IsControlledInHand() && Commands->HasExplicitOrder(0));
    C->GetMatch()->GetBattle()->Pick(0, 0, Foe);
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("paused, it keeps it too"), Commands->GetOrder(0).Kind == EGroupOrder::Defend);
    return true;
}

#endif
