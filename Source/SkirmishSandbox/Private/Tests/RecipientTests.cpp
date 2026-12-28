#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "ArmySightComponent.h"
#include "UI/SandboxHudState.h"

namespace
{
    FSandboxAim AimAt(const ASandboxController* C, const FVector& Target)
    {
        const FVector Eye = Target + FVector(-300.f, 0.f, 900.f);
        return C->ResolveAim(Eye, (Target - Eye).GetSafeNormal());
    }

    FSandboxAim Aim(ESandboxAim Kind, const FVector& Point = FVector::ZeroVector, int32 Group = INDEX_NONE, ASandboxDummy* Enemy = nullptr)
    {
        FSandboxAim Out;
        Out.Kind = Kind; Out.Point = Point; Out.Group = Group; Out.Enemy = Enemy;
        return Out;
    }

    EGroupOrder OrderOf(const ASandboxController* C, int32 Group) { return C->GetCommands()->GetOrder(Group).Kind; }

    void Choose(ASandboxController* C, std::initializer_list<int32> Groups)
    {
        C->ClickRecipient(INDEX_NONE, false);
        for (const int32 Group : Groups) { C->ToggleCommandGroup(Group); }
    }
}

ORDER_TEST(FRecipientSelectTest, "Player.Recipients.ClickBoxCancelAndOwnKey")
bool FRecipientSelectTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,L1,S1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->ClickRecipient(1, false);
    TestTrue(TEXT("click selects"), C->GetRecipients() == TArray<int32>({ 1 }));
    C->ClickRecipient(2, false);
    TestTrue(TEXT("click replaces"), C->GetRecipients() == TArray<int32>({ 2 }));
    C->ClickRecipient(3, true);
    TestTrue(TEXT("shift adds"), C->GetRecipients() == TArray<int32>({ 2, 3 }));
    C->ClickRecipient(3, true);
    TestTrue(TEXT("shift removes"), C->GetRecipients() == TArray<int32>({ 2 }));
    C->ClickRecipient(0, false);
    TestTrue(TEXT("clicking your own group changes nothing"), C->GetRecipients() == TArray<int32>({ 2 }));
    C->ClickRecipient(INDEX_NONE, true);
    TestEqual(TEXT("shift on empty ground keeps"), C->GetRecipients().Num(), 1);
    C->ClickRecipient(INDEX_NONE, false);
    TestEqual(TEXT("empty ground clears"), C->GetRecipients().Num(), 0);

    // Screen = world X/Y: a box round groups 0, 1 and 2 takes the members once each and never the controlled group.
    const auto Flat = [](const FVector& W, FVector2D& S) { S = FVector2D(W); return true; };
    const FBox2D Box(FVector2D(-1500, -1500), FVector2D(500, 200));
    const TArray<int32> Boxed = C->GroupsInBox(Box, Flat);
    TestTrue(TEXT("box takes groups once"), Boxed == TArray<int32>({ 1, 2 }));
    C->ClickRecipient(3, false);
    C->BoxRecipients(Boxed, true);
    TestTrue(TEXT("shift box adds"), C->GetRecipients() == TArray<int32>({ 1, 2, 3 }));
    C->BoxRecipients(Boxed, false);
    TestTrue(TEXT("box replaces"), C->GetRecipients() == TArray<int32>({ 1, 2 }));

    C->SelectGroup(0);
    TestEqual(TEXT("own number keeps recipients"), C->GetRecipients().Num(), 2);
    C->SelectGroup(8);
    TestEqual(TEXT("empty slot keeps recipients"), C->GetRecipients().Num(), 2);
    C->CancelPressed();
    TestEqual(TEXT("cancel clears"), C->GetRecipients().Num(), 0);
    C->SelectAllForCommand();
    C->SelectGroup(1);
    TestEqual(TEXT("switching control clears"), C->GetRecipients().Num(), 0);
    return true;
}

ORDER_TEST(FRecipientMoveTest, "Orders.GroundOrderReachesOnlyRecipients")
bool FRecipientMoveTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,L1,S1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FSandboxAim Ground = AimAt(C, FVector(400.f, 0.f, 0.f));
    TestTrue(TEXT("ground resolves"), Ground.Kind == ESandboxAim::Ground);
    TestFalse(TEXT("nobody is sent without recipients"), C->OrderContext(Ground));
    TestFalse(TEXT("and it says why"), C->GetNotice().IsEmpty());
    bool bValid = true;
    TestFalse(TEXT("prompt is not empty"), C->DescribeOrder(Ground, bValid).IsEmpty());
    TestFalse(TEXT("and not valid"), bValid);

    Choose(C, { 1, 2 });
    const FVector Own = At(C, 0), Fourth = At(C, 3), Second = At(C, 1);
    TestTrue(TEXT("ordered"), C->OrderContext(Ground));
    Sandbox.Tick(90);
    TestTrue(TEXT("recipient walks"), FVector::Dist2D(At(C, 1), Second) > 100.0);
    TestTrue(TEXT("controlled group stays"), FVector::Dist2D(At(C, 0), Own) < 10.0);
    TestTrue(TEXT("group 4 stays"), FVector::Dist2D(At(C, 3), Fourth) < 10.0);
    const FVector Goal = C->GetGroupAnchor(1)->GetMoveGoal();
    C->CancelPressed();
    TestTrue(TEXT("cancel leaves the order"), C->GetGroupAnchor(1)->HasMoveOrder() && C->GetGroupAnchor(1)->GetMoveGoal() == Goal);
    return true;
}

ORDER_TEST(FAimResolveTest, "Orders.AimFindsFriendsAndOnlySeenEnemies")
bool FAimResolveTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FSandboxAim Friend = AimAt(C, At(C, 1));
    TestTrue(TEXT("friendly group"), Friend.Kind == ESandboxAim::Friendly && Friend.Group == 1);
    ASandboxDummy* Enemy = SpawnEnemy(Sandbox, FVector2D(600.f, 0.f));
    const FSandboxAim Seen = AimAt(C, Enemy->GetActorLocation());
    TestTrue(TEXT("seen enemy"), Seen.Kind == ESandboxAim::Enemy && Seen.Enemy == Enemy);
    // A tall wall between every friend and the enemy; the aim ray comes from above it.
    SpawnWall(Sandbox.World, FVector(350.f, 0.f, 300.f), FVector(0.5f, 60.f, 6.f));
    C->GetSight()->bRevealAll = false;
    C->GetSight()->Refresh(0.f);
    const FVector Target = Enemy->GetActorLocation();
    const FVector Eye = Target + FVector(-100.f, 0.f, 1500.f);
    const FSandboxAim Hidden = C->ResolveAim(Eye, (Target - Eye).GetSafeNormal());
    TestTrue(TEXT("an unseen enemy reads as ground"), Hidden.Kind == ESandboxAim::Ground && !Hidden.Enemy.IsValid());
    Choose(C, { 1 });
    TestFalse(TEXT("and cannot be targeted"), C->OrderContext(Aim(ESandboxAim::Enemy, Target, INDEX_NONE, Enemy)));
    return true;
}

ORDER_TEST(FPriorityAttackTest, "Orders.PriorityAttackThenDefends")
bool FPriorityAttackTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Choose(C, { 1, 2 });
    C->StopSelected();
    Choose(C, { 1 });
    ASandboxDummy* Near = SpawnEnemy(Sandbox, FVector2D(-1200.f, -600.f));
    ASandboxDummy* Far = SpawnEnemy(Sandbox, FVector2D(900.f, -600.f));
    TestTrue(TEXT("ordered"), C->OrderContext(Aim(ESandboxAim::Enemy, Far->GetActorLocation(), INDEX_NONE, Far)));
    TestTrue(TEXT("target set on every member"), C->GetGroupMembers(1).Last()->GetPriorityTarget() == Far);
    TestTrue(TEXT("group 3 has none"), C->GetGroupAnchor(2)->GetPriorityTarget() == nullptr);
    TestTrue(TEXT("it is the group's order"), OrderOf(C, 1) == EGroupOrder::AttackTarget);
    TestTrue(TEXT("group 3 keeps its own"), OrderOf(C, 2) == EGroupOrder::Defend);
    Sandbox.Tick(30);
    TestTrue(TEXT("attacks the named target, not the closest"), C->GetGroupAnchor(1)->GetAttackTarget() == Far);
    for (int32 i = 0; i < 40 && !WasAttacked(Sandbox, Far); ++i) { Sandbox.Tick(30); }
    TestTrue(TEXT("target attacked"), WasAttacked(Sandbox, Far));
    Far->Fall();   // blows do no damage yet
    Sandbox.Tick(30);
    TestTrue(TEXT("order over"), C->GetGroupAnchor(1)->GetPriorityTarget() == nullptr);
    TestTrue(TEXT("defends"), OrderOf(C, 1) == EGroupOrder::Defend);
    TestTrue(TEXT("crouched"), C->GetGroupAnchor(1)->bIsCrouched);
    const FVector Held = At(C, 1);
    Sandbox.Tick(90);
    TestTrue(TEXT("defend does not chase"), FVector::Dist2D(At(C, 1), Held) < 20.0);

    // A new order replaces it: a move, then Defend.
    C->OrderContext(Aim(ESandboxAim::Enemy, Near->GetActorLocation(), INDEX_NONE, Near));
    C->OrderContext(Aim(ESandboxAim::Ground, FVector(0, 0, 0)));
    TestTrue(TEXT("a move replaces the attack"), C->GetGroupAnchor(1)->GetPriorityTarget() == nullptr);
    C->OrderContext(Aim(ESandboxAim::Enemy, Near->GetActorLocation(), INDEX_NONE, Near));
    C->StopSelected();
    TestEqual(TEXT("X clears the selection"), C->GetRecipients().Num(), 0);
    Choose(C, { 1 });
    TestTrue(TEXT("Defend replaces the attack"), C->GetGroupMembers(1).Last()->GetPriorityTarget() == nullptr);
    C->OrderContext(Aim(ESandboxAim::Enemy, Near->GetActorLocation(), INDEX_NONE, Near));
    C->SelectGroup(1);
    TestTrue(TEXT("taking control drops it"), C->GetGroupAnchor(1)->GetPriorityTarget() == nullptr);
    TestFalse(TEXT("a dead target is refused"), C->OrderContext(Aim(ESandboxAim::Enemy, FVector::ZeroVector, INDEX_NONE, nullptr)));
    return true;
}

ORDER_TEST(FNamedFollowTest, "Orders.FollowNamedGroup")
bool FNamedFollowTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Choose(C, { 2 });
    TestFalse(TEXT("cannot follow itself"), C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 2), 2)));
    TestTrue(TEXT("follow group 2"), C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 1), 1)));
    TestEqual(TEXT("leader named"), C->GetFollowLeader(2), 1);
    TestTrue(TEXT("follow order"), OrderOf(C, 2) == EGroupOrder::Follow);
    Choose(C, { 1 });
    TestFalse(TEXT("no cycle"), C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 2), 2)));
    Choose(C, { 3 });
    TestTrue(TEXT("a chain is fine"), C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 2), 2)));
    Choose(C, { 1 });
    TestFalse(TEXT("no longer cycle"), C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 3), 3)));

    Sandbox.Tick(240);
    // Its place is clear of the leader's own members.
    const double Away = FVector::Dist2D(At(C, 2), At(C, 1)), Place = C->GetGroupAnchor(2)->GetFollowOffset().Size();
    TestTrue(FString::Printf(TEXT("walked up to the named leader (%.0f cm away, its place %.0f)"), Away, Place), FMath::Abs(Away - Place) < 40.0 && Place < 550.0);

    // Controlling the leader keeps it the leader; controlling another group does not change it either.
    C->SelectGroup(1);
    TestEqual(TEXT("still named"), C->GetFollowLeader(2), 1);
    // F follows the Commander.
    C->SelectGroup(0);
    Choose(C, { 2 });
    C->FollowCommander();
    TestEqual(TEXT("F clears the name"), C->GetFollowLeader(2), static_cast<int32>(INDEX_NONE));
    TestTrue(TEXT("and keeps following"), OrderOf(C, 2) == EGroupOrder::Follow);

    Choose(C, { 2 });
    C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 1), 1));
    for (ASandboxDummy* Member : C->GetGroupMembers(1)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestTrue(TEXT("leader lost: defends"), OrderOf(C, 2) == EGroupOrder::Defend);
    TestEqual(TEXT("leader forgotten"), C->GetFollowLeader(2), static_cast<int32>(INDEX_NONE));
    TestTrue(TEXT("the chain behind it still follows"), OrderOf(C, 3) == EGroupOrder::Follow);
    return true;
}

ORDER_TEST(FFollowerAttackTest, "Orders.AttackingFollowerKeepsOrderAndPace")
bool FFollowerAttackTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Choose(C, { 1 });
    C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 2), 2));
    Sandbox.Tick(2);   // far behind: catching up
    ASandboxDummy* Anchor = C->GetGroupAnchor(1);
    const float Own = Anchor->GetReach().SpeedCmPerSecond;
    TestTrue(TEXT("catching up"), Anchor->GetCharacterMovement()->MaxWalkSpeed > Own * 1.1f);
    ASandboxDummy* Enemy = SpawnEnemy(Sandbox, FVector2D(900.f, -600.f));
    C->OrderContext(Aim(ESandboxAim::Enemy, Enemy->GetActorLocation(), INDEX_NONE, Enemy));
    Sandbox.Tick(5);
    TestTrue(TEXT("no catch-up pace on the attack"), Anchor->GetCharacterMovement()->MaxWalkSpeed <= Own + 1.f);
    for (ASandboxDummy* Member : C->GetGroupMembers(2)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestTrue(TEXT("losing the leader it had changes nothing"), OrderOf(C, 1) == EGroupOrder::AttackTarget);
    TestTrue(TEXT("the attack goes on"), Anchor->GetPriorityTarget() == Enemy);
    return true;
}

ORDER_TEST(FRecipientHudTest, "UI.Hud.RecipientsAndFollowShow")
bool FRecipientHudTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Choose(C, { 2 });
    C->OrderContext(Aim(ESandboxAim::Friendly, At(C, 1), 1));
    const FSandboxHudState State = BuildHudState(*C);
    TestTrue(TEXT("recipient marked"), State.Groups[2].bCommanded && !State.Groups[1].bCommanded);
    TestEqual(TEXT("follows group number 1"), State.Groups[2].FollowNumber, 1);
    TestEqual(TEXT("others follow nobody"), State.Groups[1].FollowNumber, 0);
    bool bValid = false;
    const FString Prompt = C->DescribeOrder(Aim(ESandboxAim::Friendly, At(C, 1), 1), bValid);
    TestEqual(TEXT("prompt names who and what"), bValid ? Prompt : FString(), FString(TEXT("2 follow group 1")));
    return true;
}

#endif
