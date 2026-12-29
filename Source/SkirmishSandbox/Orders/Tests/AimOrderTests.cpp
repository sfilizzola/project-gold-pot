#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "TestSupport/RecipientTestHelpers.h"
#include "Sight/SkirmishSightComponent.h"
#include "UI/SkirmishHudState.h"

ORDER_TEST(FRecipientMoveTest, "Orders.GroundOrderReachesOnlyRecipients")
bool FRecipientMoveTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,L1,S1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FSkirmishAim Ground = AimAt(C, FVector(400.f, 0.f, 0.f));
    TestTrue(TEXT("ground resolves"), Ground.Kind == ESkirmishAim::Ground);
    bool bValid = false;
    TestEqual(TEXT("without recipients it is for the controlled group"), C->GetOrderInput()->DescribeOrder(Ground, bValid), FString(TEXT("Move C here")));
    TestTrue(TEXT("and valid"), bValid);
    TestTrue(TEXT("which is sent"), C->GetOrderInput()->OrderContext(Ground));
    TestTrue(TEXT("alone"), OrderOf(C, 0) == EGroupOrder::Move && OrderOf(C, 1) == EGroupOrder::Defend);
    C->GetOrderInput()->StopSelected();   // back in hand

    Choose(C, { 1, 2 });
    const FVector Own = At(C, 0), Fourth = At(C, 3), Second = At(C, 1);
    TestTrue(TEXT("ordered"), C->GetOrderInput()->OrderContext(Ground));
    Skirmish.Tick(90);
    TestTrue(TEXT("recipient walks"), FVector::Dist2D(At(C, 1), Second) > 100.0);
    TestTrue(TEXT("controlled group stays"), FVector::Dist2D(At(C, 0), Own) < 10.0);
    TestTrue(TEXT("group 4 stays"), FVector::Dist2D(At(C, 3), Fourth) < 10.0);
    const FVector Goal = C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetMoveGoal();
    C->CancelPressed();
    TestTrue(TEXT("cancel leaves the order"), C->GetSelection()->GetGroupAnchor(1)->GetMover()->HasMoveOrder() && C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetMoveGoal() == Goal);
    return true;
}

ORDER_TEST(FAimResolveTest, "Orders.AimFindsFriendsAndOnlySeenEnemies")
bool FAimResolveTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FSkirmishAim Friend = AimAt(C, At(C, 1));
    TestTrue(TEXT("friendly group"), Friend.Kind == ESkirmishAim::Friendly && Friend.Group == 1);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(600.f, 0.f));
    const FSkirmishAim Seen = AimAt(C, Enemy->GetActorLocation());
    TestTrue(TEXT("seen enemy"), Seen.Kind == ESkirmishAim::Enemy && Seen.Enemy == Enemy);
    // A tall wall between every friend and the enemy; the aim ray comes from above it.
    SpawnWall(Skirmish.World, FVector(350.f, 0.f, 300.f), FVector(0.5f, 60.f, 6.f));
    C->GetMatch()->GetSight()->bRevealAll = false;
    C->GetMatch()->GetSight()->Refresh(0.f);
    const FVector Target = Enemy->GetActorLocation();
    const FVector Eye = Target + FVector(-100.f, 0.f, 1500.f);
    const FSkirmishAim Hidden = C->GetOrderInput()->ResolveAim(Eye, (Target - Eye).GetSafeNormal());
    TestTrue(TEXT("an unseen enemy reads as ground"), Hidden.Kind == ESkirmishAim::Ground && !Hidden.Enemy.IsValid());
    Choose(C, { 1 });
    TestFalse(TEXT("and cannot be targeted"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, Target, INDEX_NONE, Enemy)));
    return true;
}

ORDER_TEST(FPriorityAttackTest, "Orders.PriorityAttackThenDefends")
bool FPriorityAttackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Choose(C, { 1, 2 });
    C->GetOrderInput()->StopSelected();
    Choose(C, { 1 });
    ASkirmishCharacter* Near = SpawnEnemy(Skirmish, FVector2D(-1200.f, -600.f));
    ASkirmishCharacter* Far = SpawnEnemy(Skirmish, FVector2D(900.f, -600.f));
    TestTrue(TEXT("ordered"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, Far->GetActorLocation(), INDEX_NONE, Far)));
    TestTrue(TEXT("target set on every member"), C->GetSelection()->GetGroupMembers(1).Last()->GetAttack()->GetPriorityTarget() == Far);
    TestTrue(TEXT("group 3 has none"), C->GetSelection()->GetGroupAnchor(2)->GetAttack()->GetPriorityTarget() == nullptr);
    TestTrue(TEXT("it is the group's order"), OrderOf(C, 1) == EGroupOrder::AttackTarget);
    TestTrue(TEXT("group 3 keeps its own"), OrderOf(C, 2) == EGroupOrder::Defend);
    Skirmish.Tick(30);
    TestTrue(TEXT("attacks the named target, not the closest"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetAttackTarget() == Far);
    // Its own blow: the Archers may have shot it long before.
    const auto Struck = [&]() { return C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetAttackedEnemy() == Far; };
    for (int32 i = 0; i < 40 && !Struck(); ++i) { Skirmish.Tick(30); }
    TestTrue(TEXT("target attacked"), Struck());
    Far->Fall();
    Skirmish.Tick(30);
    TestTrue(TEXT("order over"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == nullptr);
    TestTrue(TEXT("attacks from there"), OrderOf(C, 1) == EGroupOrder::Attack);
    TestFalse(TEXT("on its feet"), C->GetSelection()->GetGroupAnchor(1)->bIsCrouched);
    const FVector Held = At(C, 1);
    Skirmish.Tick(90);
    TestTrue(TEXT("and does not chase one out of its sight"), FVector::Dist2D(At(C, 1), Held) < 20.0);

    // A new order replaces it: a move, then Defend.
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, Near->GetActorLocation(), INDEX_NONE, Near));
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Ground, FVector(0, 0, 0)));
    TestTrue(TEXT("a move replaces the attack"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == nullptr);
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, Near->GetActorLocation(), INDEX_NONE, Near));
    C->GetOrderInput()->StopSelected();
    TestEqual(TEXT("X clears the selection"), C->GetSelection()->GetRecipients().Num(), 0);
    Choose(C, { 1 });
    TestTrue(TEXT("Defend replaces the attack"), C->GetSelection()->GetGroupMembers(1).Last()->GetAttack()->GetPriorityTarget() == nullptr);
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, Near->GetActorLocation(), INDEX_NONE, Near));
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("taking control keeps it"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == Near);
    C->GetMatch()->GetCommands()->TakeControlledInHand();
    TestTrue(TEXT("taking it in hand drops it"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == nullptr);
    TestFalse(TEXT("a dead target is refused"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, FVector::ZeroVector, INDEX_NONE, nullptr)));
    return true;
}

ORDER_TEST(FNamedFollowTest, "Orders.FollowNamedGroup")
bool FNamedFollowTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Choose(C, { 2 });
    TestFalse(TEXT("cannot follow itself"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 2), 2)));
    TestTrue(TEXT("follow group 2"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 1), 1)));
    TestEqual(TEXT("leader named"), C->GetOrderInput()->GetFollowLeader(2), 1);
    TestTrue(TEXT("follow order"), OrderOf(C, 2) == EGroupOrder::Follow);
    Choose(C, { 1 });
    TestFalse(TEXT("no cycle"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 2), 2)));
    Choose(C, { 3 });
    TestTrue(TEXT("a chain is fine"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 2), 2)));
    Choose(C, { 1 });
    TestFalse(TEXT("no longer cycle"), C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 3), 3)));

    Skirmish.Tick(240);
    // Its place is clear of the leader's own members.
    const double Away = FVector::Dist2D(At(C, 2), At(C, 1)), Place = C->GetSelection()->GetGroupAnchor(2)->GetMover()->GetFollowOffset().Size();
    TestTrue(FString::Printf(TEXT("walked up to the named leader (%.0f cm away, its place %.0f)"), Away, Place), FMath::Abs(Away - Place) < 40.0 && Place < 550.0);

    // Controlling the leader keeps it the leader; controlling another group does not change it either.
    C->GetSelection()->SelectGroup(1);
    TestEqual(TEXT("still named"), C->GetOrderInput()->GetFollowLeader(2), 1);
    // F follows the Commander.
    C->GetSelection()->SelectGroup(0);
    Choose(C, { 2 });
    C->GetOrderInput()->FollowCommander();
    TestEqual(TEXT("F clears the name"), C->GetOrderInput()->GetFollowLeader(2), static_cast<int32>(INDEX_NONE));
    TestTrue(TEXT("and keeps following"), OrderOf(C, 2) == EGroupOrder::Follow);

    Choose(C, { 2 });
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 1), 1));
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestTrue(TEXT("leader lost: defends"), OrderOf(C, 2) == EGroupOrder::Defend);
    TestEqual(TEXT("leader forgotten"), C->GetOrderInput()->GetFollowLeader(2), static_cast<int32>(INDEX_NONE));
    TestTrue(TEXT("the chain behind it still follows"), OrderOf(C, 3) == EGroupOrder::Follow);
    return true;
}

ORDER_TEST(FFollowerAttackTest, "Orders.AttackingFollowerKeepsOrderAndPace")
bool FFollowerAttackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Choose(C, { 1 });
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Friendly, At(C, 2), 2));
    Skirmish.Tick(2);   // far behind: catching up
    ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(1);
    const float Own = Anchor->GetReach().SpeedCmPerSecond;
    TestTrue(TEXT("catching up"), Anchor->GetCharacterMovement()->MaxWalkSpeed > Own * 1.1f);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(900.f, -600.f));
    C->GetOrderInput()->OrderContext(Aim(ESkirmishAim::Enemy, Enemy->GetActorLocation(), INDEX_NONE, Enemy));
    Skirmish.Tick(5);
    TestTrue(TEXT("no catch-up pace on the attack"), Anchor->GetCharacterMovement()->MaxWalkSpeed <= Own + 1.f);
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(2)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestTrue(TEXT("losing the leader it had changes nothing"), OrderOf(C, 1) == EGroupOrder::AttackTarget);
    TestTrue(TEXT("the attack goes on"), Anchor->GetAttack()->GetPriorityTarget() == Enemy);
    return true;
}

#endif
