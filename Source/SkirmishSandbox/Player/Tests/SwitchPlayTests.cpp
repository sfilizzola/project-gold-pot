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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSwitchTest, "SkirmishSandbox.Player.Switch.SelectByIndexAndCycle",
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
    // Cycling backwards from slot 0 wraps to the last group, then walks down.
    for (int32 Expected : {3, 2, 1, 0})
    {
        Sandbox.Controller->SelectPrevious();
        TestEqual(FString::Printf(TEXT("active slot after SelectPrevious toward %d"), Expected), Sandbox.Controller->GetActiveSlot(), Expected);
        TestTrue(TEXT("possessed pawn follows the backwards cycle"), Sandbox.Controller->GetPawn() == Squad[Expected]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGroupControlTest, "SkirmishSandbox.Player.Team.PlayerControlsWholeGroups",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxGroupControlTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* Controller = Sandbox.Controller;

    // A Commander, a Small Group (4) and a Medium Group (3): three groups, eight characters.
    Sandbox.bFight = false;
    SpawnCodes(Sandbox, TEXT("C1,S1,M1"), ESandboxArmy::Elves);   // the plain four-member stand-in formation
    Sandbox.Tick(60);
    if (!TestEqual(TEXT("eight characters"), Controller->GetSquad().Num(), 8)) { return false; }
    TestEqual(TEXT("three groups"), Controller->GetGroupCount(), 3);
    TestEqual(TEXT("group sizes"), Controller->GetGroupMembers(0).Num() * 100 + Controller->GetGroupMembers(1).Num() * 10 + Controller->GetGroupMembers(2).Num(), 143);

    // The player controls the first group through its anchor only.
    TestEqual(TEXT("first group is active"), Controller->GetActiveGroup(), 0);
    Controller->SelectGroup(1);
    TestEqual(TEXT("small group active"), Controller->GetActiveGroup(), 1);
    ASandboxDummy* Anchor = Controller->GetGroupAnchor(1);
    TestTrue(TEXT("the anchor is the possessed pawn"), Controller->GetPawn() == Anchor);
    // Selecting a member by squad index controls the group, never the member.
    const TArray<ASandboxDummy*> Members = Controller->GetGroupMembers(1);
    TestEqual(TEXT("four members"), Members.Num(), 4);
    Controller->SelectSlot(Controller->GetSquad().Find(Members[3]));
    TestTrue(TEXT("still the anchor possessed"), Controller->GetPawn() == Anchor);
    for (int32 i = 1; i < Members.Num(); ++i) { TestTrue(TEXT("members follow the anchor"), Members[i]->IsFollowing()); }

    // Walk the anchor: the whole group comes along and keeps its shape.
    Controller->SetControlRotation(FRotator(0.f, 0.f, 0.f));
    const FVector Start = Anchor->GetActorLocation();
    float WorstSpread = 0.f;   // while walking, nobody may stray from the anchor by more than the formation plus a little
    for (int32 Frame = 0; Frame < 240; ++Frame)
    {
        Anchor->AddMovementInput(FVector::ForwardVector, 1.f);
        Sandbox.Tick(1);
        if (Frame > 90)
        {
            for (int32 i = 1; i < Members.Num(); ++i) { WorstSpread = FMath::Max(WorstSpread, FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation())); }
        }
    }
    TestTrue(FString::Printf(TEXT("the group walks as one body (worst spread %.0f cm)"), WorstSpread), WorstSpread < 360.f);
    Sandbox.Tick(120);   // let the members catch up
    TestTrue(TEXT("the anchor walked"), FVector::Dist2D(Start, Anchor->GetActorLocation()) > 500.f);
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        TestTrue(FString::Printf(TEXT("member %d stays near the anchor (%.0f cm)"), i, FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation())),
            FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation()) < 400.f);
    }

    // One pace: every member walks no faster than the group's slowest.
    float Slowest = 1e9f;
    for (const ASandboxDummy* Member : Members) { Slowest = FMath::Min(Slowest, Member->GetReach().SpeedCmPerSecond); }
    for (const ASandboxDummy* Member : Members)
    {
        TestTrue(TEXT("member speed is capped to the group's slowest (plus the catch-up boost)"),
            Member->GetCharacterMovement()->MaxWalkSpeed <= Slowest * 1.31f);
    }

    // The camera sits close behind a lone Commander and further back for a group, centred on the group.
    Controller->SelectGroup(0);
    TestEqual(TEXT("group 0 active"), Controller->GetActiveGroup(), 0);
    Sandbox.Tick(300);
    ASandboxDummy* CommanderAnchor = Controller->GetGroupAnchor(0);
    const float CommanderArm = CommanderAnchor->GetCameraArmLength();
    Controller->SelectGroup(2);
    TestEqual(TEXT("group 2 active"), Controller->GetActiveGroup(), 2);
    Sandbox.Tick(300);
    const float GroupArm = Controller->GetGroupAnchor(2)->GetCameraArmLength();
    TestTrue(FString::Printf(TEXT("a group camera (%.0f) sits further back than a Commander's (%.0f)"), GroupArm, CommanderArm), GroupArm > CommanderArm * 1.3f);

    // Tab cycles groups, not characters.
    Controller->SelectGroup(1);
    Controller->SelectNext();
    TestEqual(TEXT("next group"), Controller->GetActiveGroup(), 2);
    Controller->SelectNext();
    TestEqual(TEXT("wraps to the first group"), Controller->GetActiveGroup(), 0);

    // Orders reach whole groups: an order drives every member of every selected group except the controlled one.
    Controller->SelectAllForCommand();
    TestEqual(TEXT("two groups sent"), Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove), 2);
    for (const ASandboxDummy* Dummy : Controller->GetSquad())
    {
        const EFireRule Wanted = Controller->GroupIndexOf(Dummy) == 0 ? EFireRule::None : EFireRule::Seek;   // group 0 is the Commander, in the player's hands
        TestTrue(TEXT("the attack reached the other groups only"), Dummy->GetFireRule() == Wanted);
    }
    Controller->StopSelected();
    for (const ASandboxDummy* Dummy : Controller->GetSquad())
    {
        TestTrue(TEXT("defend reached every member"), Dummy->GetFireRule() == (Controller->GroupIndexOf(Dummy) == 0 ? EFireRule::None : EFireRule::FromSpot));
    }
    Controller->SelectAllForCommand();

    // A move order sends the other groups' anchors; members follow.
    TestEqual(TEXT("two groups got the order"), Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f)), 2);
    int32 WithOrder = 0;
    for (const ASandboxDummy* Dummy : Controller->GetSquad()) { WithOrder += Dummy->HasMoveOrder(); }
    TestEqual(TEXT("only the two anchors hold the order"), WithOrder, 2);

    // Losing a member keeps the group and closes the formation to the survivors.
    ASandboxDummy* Lost = Members[2];
    Lost->Destroy();
    Controller->SelectGroup(1);
    TestEqual(TEXT("three survivors"), Controller->GetGroupMembers(1).Num(), 3);
    TestEqual(TEXT("still three groups"), Controller->GetGroupCount(), 3);
    return true;
}

#endif
