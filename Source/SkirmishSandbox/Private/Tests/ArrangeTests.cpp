#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "GeneratedMap.h"
#include "MapPlan.h"
#include "Engine/TargetPoint.h"
#include "UI/SandboxHudState.h"

#define ARRANGE_TEST(Class, Name) ORDER_TEST(Class, "Arrange." Name)

namespace
{
    // From the builder to the arranging step, on a named map. Codes as in TeamFrom.
    bool OpenArranging(FSandboxTestWorld& Sandbox, const TCHAR* Codes, int32 Seed = 5)
    {
        if (!Sandbox.IsReady()) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->EnterTeamBuilder();
        C->SetTeam(TeamFrom(Codes));
        Sandbox.GameMode->SetNextSeed(Seed);
        return C->BuilderStart() && C->IsArranging();
    }

    FVector2D SpotOf(const ASandboxController* C, int32 Group) { return FVector2D(C->GetGroupAnchor(Group)->GetActorLocation()); }
    float YawOf(const ASandboxController* C, int32 Group) { return C->GetGroupAnchor(Group)->GetActorRotation().Yaw; }

    TArray<FVector> Everyone(const ASandboxController* C)
    {
        TArray<FVector> Out;
        for (const ASandboxDummy* Dummy : C->GetSquad()) { Out.Add(Dummy->GetActorLocation()); }
        return Out;
    }

    double Furthest(const TArray<FVector>& Before, const TArray<FVector>& After)
    {
        double Most = 0.0;
        for (int32 i = 0; i < Before.Num() && i < After.Num(); ++i) { Most = FMath::Max(Most, FVector::Dist2D(Before[i], After[i])); }
        return Most;
    }

    // Moves a Group to the first spot, well away from where it is, that is accepted.
    bool Shift(ASandboxController* C, int32 Group)
    {
        const FBox2D Zone = AGeneratedMap::Find(C->GetWorld())->GetPlan().StartZones[0];
        const FVector2D From = SpotOf(C, Group);
        for (double X = Zone.Min.X + 200.0; X < Zone.Max.X; X += 100.0)
        {
            for (double Y = Zone.Min.Y + 200.0; Y < Zone.Max.Y; Y += 100.0)
            {
                if (FVector2D::Distance(FVector2D(X, Y), From) < 500.0) { continue; }
                if (C->MoveArranged(Group, FVector2D(X, Y)) == EArmyDrop::Ok) { return true; }
            }
        }
        return false;
    }
}

ARRANGE_TEST(FArrangeOpenTest, "StartOpensArranging")
bool FArrangeOpenTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!Sandbox.IsReady()) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->GetSight()->bRevealAll = false;
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M3")))) { return false; }
    TestTrue(TEXT("both Teams on the field"), C->GetGroupCount() == 4 && C->GetEnemyCommands()->GetGroupCount() > 0);
    for (int32 Group = 0; Group < C->GetEnemyCommands()->GetGroupCount(); ++Group)
    {
        TestFalse(TEXT("no enemy seen"), C->GetEnemyCommands()->GetAnchor(Group)->IsSeen());
    }
    const TArray<FVector> Before = Everyone(C);
    Sandbox.Tick(180);
    TestTrue(TEXT("nobody moved"), Furthest(Before, Everyone(C)) < 5.0);
    TestEqual(TEXT("no quiet time counted"), C->GetSight()->GetQuiet().QuietSeconds, 0.f);
    C->GamepadMenuPressed();   // as Enter does
    TestTrue(TEXT("the second START begins the match"), C->GetStep() == ESandboxStep::Match);
    return true;
}

ARRANGE_TEST(FArrangeMoveTest, "MoveAndTurn")
bool FArrangeMoveTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M2")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const TArray<ASandboxDummy*> Members = C->GetGroupMembers(1);
    const FVector2D Behind = FVector2D(Members[1]->GetActorLocation()) - SpotOf(C, 1);
    if (!TestTrue(TEXT("a legal move"), Shift(C, 1))) { return false; }
    TestTrue(TEXT("formation kept"), FVector2D::Distance(FVector2D(Members[1]->GetActorLocation()) - SpotOf(C, 1), Behind) < 5.0);
    TestTrue(TEXT("turned"), C->TurnArranged(1, 90.f));
    TestEqual(TEXT("the anchor faces it"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("the formation turned with it"),
        FVector2D::Distance(FVector2D(Members[1]->GetActorLocation()) - SpotOf(C, 1), Behind.GetRotated(90.0)) < 5.0);
    Sandbox.Tick(60);
    TestEqual(TEXT("and it stays turned"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("the Commander turns too"), C->TurnArranged(0, -90.f));
    Sandbox.Tick(60);
    TestEqual(TEXT("and stays so"), YawOf(C, 0), -90.f, 1.f);

    const FVector2D Was = SpotOf(C, 1);
    TestTrue(TEXT("outside"), C->MoveArranged(1, FVector2D(0, 0)) == EArmyDrop::Outside);
    TestTrue(TEXT("onto another Group"), C->MoveArranged(1, SpotOf(C, 2)) == EArmyDrop::Overlaps);
    TestTrue(TEXT("refused moves change nothing"), FVector2D::Distance(SpotOf(C, 1), Was) < 1.0);
    TestFalse(TEXT("and are explained"), C->GetNotice().IsEmpty());
    return true;
}

ARRANGE_TEST(FArrangeBlockedTest, "SolidObjectRefused")
bool FArrangeBlockedTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!Sandbox.IsReady()) { return false; }
    ASandboxController* C = Sandbox.Controller;
    bool bTried = false;
    for (int32 Seed = 1; Seed < 200 && !bTried; ++Seed)
    {
        if (!OpenArranging(Sandbox, TEXT("M1"), Seed)) { return false; }
        const FMapPlan& Plan = AGeneratedMap::Find(Sandbox.World)->GetPlan();
        const FBox2D Well = Plan.StartZones[0].ExpandBy(-500.0);
        for (const FMapObject& Object : Plan.Objects)
        {
            if (!IsBlockingKind(Object.Kind) || !Well.IsInside(Object.Position)) { continue; }
            if (FVector2D::Distance(Object.Position, SpotOf(C, 0)) < 900.0) { continue; }
            const FVector2D Was = SpotOf(C, 1);
            TestTrue(TEXT("on a solid object"), C->MoveArranged(1, Object.Position) == EArmyDrop::Blocked);
            TestTrue(TEXT("nothing moved"), FVector2D::Distance(SpotOf(C, 1), Was) < 1.0);
            bTried = true;
            break;
        }
    }
    TestTrue(TEXT("a map with an object in the start area"), bTried);
    return true;
}

ARRANGE_TEST(FArrangeConcealedTest, "ConcealedWhileArranging")
bool FArrangeConcealedTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const auto Concealed = [C]()
    {
        for (const FSandboxGroupView& View : BuildHudState(*C).Groups) { if (View.Number == C->NumberForGroup(1)) { return View.bConcealed; } }
        return false;
    };
    TestFalse(TEXT("in the open"), Concealed());
    for (const ASandboxDummy* Member : C->GetGroupMembers(1))
    {
        AActor* Tree = Sandbox.World->SpawnActor<ATargetPoint>(Member->GetActorLocation(), FRotator::ZeroRotator);
        Tree->Tags.Add(TEXT("SandboxPine"));
    }
    TestTrue(TEXT("among pines at once"), Concealed());
    TestTrue(TEXT("moved away"), Shift(C, 1));
    TestFalse(TEXT("in the open again"), Concealed());
    return true;
}

ARRANGE_TEST(FArrangeOrdersTest, "OrdersHeld")
bool FArrangeOrdersTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M4")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const EGroupOrder Kinds[] = { EGroupOrder::Move, EGroupOrder::Scout, EGroupOrder::Defend, EGroupOrder::AttackMove };
    for (int32 i = 0; i < 4; ++i)
    {
        const int32 Group = i + 1;
        C->ToggleCommandGroup(Group);
        const FVector Goal = AGeneratedMap::Find(Sandbox.World)->GroundPoint(SpotOf(C, Group) + FVector2D(2500.0, 0.0));
        TestEqual(TEXT("ordered"), C->OrderMoveTo(Goal, TOptional<float>(), Kinds[i]), 1);
        C->ToggleCommandGroup(Group);
    }
    const TArray<FVector> Before = Everyone(C);
    Sandbox.Tick(180);
    TestTrue(TEXT("nobody moved"), Furthest(Before, Everyone(C)) < 5.0);
    for (int32 i = 0; i < 4; ++i) { TestTrue(TEXT("the order is kept"), C->GetCommands()->GetOrder(i + 1).Kind == Kinds[i]); }
    TArray<FVector2D> Start;
    for (int32 Group = 0; Group < 5; ++Group) { Start.Add(SpotOf(C, Group)); }
    C->BeginMatch();
    Sandbox.Tick(180);
    for (int32 Group = 1; Group < 5; ++Group)
    {
        TestTrue(FString::Printf(TEXT("group %d is under way"), Group), FVector2D::Distance(SpotOf(C, Group), Start[Group]) > 300.0);
    }
    return true;
}

ARRANGE_TEST(FArrangeFollowersTest, "FollowersHold")
bool FArrangeFollowersTest::RunTest(const FString&)
{
    for (const bool bStruck : { false, true })
    {
        FSandboxTestWorld Sandbox(true);
        if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M3")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        TestTrue(TEXT("turned"), C->TurnArranged(1, 90.f));
        C->ToggleCommandGroup(3);
        FSandboxAim Friend;
        Friend.Kind = ESandboxAim::Friendly;
        Friend.Group = 2;
        TestTrue(TEXT("a follow chosen by name"), C->OrderContext(Friend));
        const FVector2D Second = SpotOf(C, 1), Third = SpotOf(C, 3);
        C->BeginMatch();
        Sandbox.Tick(180);
        TestTrue(TEXT("a default follower stands"), FVector2D::Distance(SpotOf(C, 1), Second) < 5.0);
        TestEqual(TEXT("facing as arranged"), YawOf(C, 1), 90.f, 1.f);
        TestTrue(TEXT("one told to follow another Group goes at once"), FVector2D::Distance(SpotOf(C, 3), Third) > 50.0);

        if (bStruck) { C->GetCommands()->DamageGroup(0, 1); }
        else
        {
            const FVector2D From = SpotOf(C, 0);
            for (int32 Frame = 0; Frame < 300 && FVector2D::Distance(SpotOf(C, 0), From) < 250.0; ++Frame)
            {
                C->GetGroupAnchor(0)->AddMovementInput(FVector::XAxisVector, 1.f);
                Sandbox.Tick(1);
            }
        }
        Sandbox.Tick(240);
        TestTrue(bStruck ? TEXT("struck: they follow") : TEXT("the Commander walked: they follow"), FVector2D::Distance(SpotOf(C, 1), Second) > 100.0);
    }
    return true;
}

ARRANGE_TEST(FArrangeBackTest, "BackKeepsTheMatch")
bool FArrangeBackTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M2")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const auto Enemy = [C]()
    {
        FString Out;
        for (int32 Group = 0; Group < C->GetEnemyCommands()->GetGroupCount(); ++Group)
        {
            Out += C->GetEnemyCommands()->GetUnit(Group)->Id.ToString() + TEXT(",");
        }
        return Out;
    };
    if (!TestTrue(TEXT("moved"), Shift(C, 1)) || !TestTrue(TEXT("turned"), C->TurnArranged(1, 90.f))) { return false; }
    const FVector2D Laid = SpotOf(C, 1);
    const FString Theirs = Enemy();
    const int32 Seed = AGeneratedMap::Find(Sandbox.World)->GetPlan().Seed;

    C->CancelPressed();
    TestTrue(TEXT("Esc goes back to the builder"), C->GetStep() == ESandboxStep::Builder);
    TestTrue(TEXT("start again"), C->BuilderStart());
    TestEqual(TEXT("same map"), AGeneratedMap::Find(Sandbox.World)->GetPlan().Seed, Seed);
    TestEqual(TEXT("same enemy"), Enemy(), Theirs);
    TestTrue(TEXT("same layout"), FVector2D::Distance(SpotOf(C, 1), Laid) < 5.0);
    TestEqual(TEXT("same facing"), YawOf(C, 1), 90.f, 1.f);

    C->LeaveArranging();
    C->SetTeam(TeamFrom(TEXT("M3")));
    TestTrue(TEXT("start with another Team"), C->BuilderStart());
    TestEqual(TEXT("laid out afresh"), YawOf(C, 1), 0.f, 1.f);
    return true;
}

ARRANGE_TEST(FArrangeRematchTest, "RematchKeepsLayout")
bool FArrangeRematchTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M2")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    if (!TestTrue(TEXT("moved"), Shift(C, 1)) || !TestTrue(TEXT("turned"), C->TurnArranged(1, 90.f))) { return false; }
    const FVector2D Laid = SpotOf(C, 1);
    C->ToggleCommandGroup(1);
    C->StopSelected();   // a Defend order, to see it gone
    C->BeginMatch();
    C->GiveUp();
    // The same map again, so that the same spot is surely open.
    Sandbox.GameMode->SetNextSeed(5);
    C->Rematch();
    TestTrue(TEXT("arranging again"), C->IsArranging());
    TestTrue(TEXT("same layout"), FVector2D::Distance(SpotOf(C, 1), Laid) < 5.0);
    TestEqual(TEXT("same facing"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("orders back to Follow"), C->GetCommands()->GetOrder(1).Kind == EGroupOrder::Follow);
    return true;
}

ARRANGE_TEST(FArrangeKeysTest, "MatchKeysAreSafe")
bool FArrangeKeysTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Sandbox, TEXT("M2")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const TArray<FVector> Before = Everyone(C);
    C->SelectAllForCommand();
    C->StopSelected();
    C->SelectAllForCommand();
    C->FollowCommander();
    C->ToggleHoldFire();
    C->TakeCommander();
    C->TacticalPressed(10.0);
    C->StartJump();
    C->TapNumber(1, false, 10.0);
    C->TapNumber(1, false, 10.1);
    C->SelectNext();
    C->MoveForward(1.f);
    Sandbox.Tick(120);
    TestTrue(TEXT("nobody moved"), Furthest(Before, Everyone(C)) < 5.0);
    TestEqual(TEXT("still the Commander"), C->GetActiveGroup(), C->GetCommanderGroup());
    C->BeginMatch();
    C->TapNumber(1, false, 20.0);
    C->TapNumber(1, false, 20.1);
    TestEqual(TEXT("control passes once the match runs"), C->GetActiveGroup(), C->GroupForNumber(1));
    return true;
}

ARRANGE_TEST(FArrangeFlagTest, "FlagSkipsArranging")
bool FArrangeFlagTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!Sandbox.IsReady()) { return false; }
    // As -SandboxTeam= does.
    const FArmyTeam Team = TeamFrom(TEXT("M1"));
    Sandbox.GameMode->SpawnTeams(Sandbox.Controller, Team, Team);
    TestFalse(TEXT("straight into the match"), Sandbox.Controller->IsArranging());
    return true;
}

#endif
