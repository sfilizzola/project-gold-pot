#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Match/SkirmishFieldComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPlan.h"
#include "Engine/TargetPoint.h"
#include "UI/SkirmishHudState.h"
#include "UI/SkirmishMatchScreens.h"
#include "UI/SkirmishMenuWidgets.h"
#include "Camera/CameraActor.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define ARRANGE_TEST(Class, Name) ORDER_TEST(Class, "Player.Arrange." Name)

namespace
{
    FVector2D SpotOf(const ASkirmishController* C, int32 Group) { return FVector2D(C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation()); }
    float YawOf(const ASkirmishController* C, int32 Group) { return C->GetSelection()->GetGroupAnchor(Group)->GetActorRotation().Yaw; }

    TArray<FVector> Everyone(const ASkirmishController* C)
    {
        TArray<FVector> Out;
        for (const ASkirmishCharacter* Character : C->GetSelection()->GetSquad()) { Out.Add(Character->GetActorLocation()); }
        return Out;
    }

    double Furthest(const TArray<FVector>& Before, const TArray<FVector>& After)
    {
        double Most = 0.0;
        for (int32 i = 0; i < Before.Num() && i < After.Num(); ++i) { Most = FMath::Max(Most, FVector::Dist2D(Before[i], After[i])); }
        return Most;
    }

    // Moves a Group to the first spot, well away from where it is, that is accepted.
    bool Shift(ASkirmishController* C, int32 Group)
    {
        const FBox2D Zone = AGeneratedMap::Find(C->GetWorld())->GetPlan().StartZones[0];
        const FVector2D From = SpotOf(C, Group);
        for (double X = Zone.Min.X + 200.0; X < Zone.Max.X; X += 100.0)
        {
            for (double Y = Zone.Min.Y + 200.0; Y < Zone.Max.Y; Y += 100.0)
            {
                if (FVector2D::Distance(FVector2D(X, Y), From) < 500.0) { continue; }
                if (C->GetArrange()->MoveArranged(Group, FVector2D(X, Y)) == ESkirmishDrop::Ok) { return true; }
            }
        }
        return false;
    }

    FVector FigureAt(const ASkirmishController* C, int32 Group) { return C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation(); }
    bool Chosen(const ASkirmishController* C, int32 Group) { return C->GetSelection()->GetRecipients().Contains(Group); }

    // A spot MoveArranged accepts for the Group, which is left where it was.
    bool LegalSpot(ASkirmishController* C, int32 Group, FVector2D& Out)
    {
        const FVector2D Was = SpotOf(C, Group);
        if (!Shift(C, Group)) { return false; }
        Out = SpotOf(C, Group);
        return C->GetArrange()->MoveArranged(Group, Was) == ESkirmishDrop::Ok;
    }

    // Opens arranging on a map with something solid well inside the start area, clear of the Commander.
    bool OpenByObstacle(FSkirmishTestWorld& Skirmish, const TCHAR* Codes, FVector2D& Out)
    {
        for (int32 Seed = 1; Seed < 200; ++Seed)
        {
            if (!OpenArranging(Skirmish, Codes, Seed)) { return false; }
            const FMapPlan& Plan = AGeneratedMap::Find(Skirmish.World)->GetPlan();
            const FBox2D Well = Plan.StartZones[0].ExpandBy(-500.0);
            for (const FMapObject& Object : Plan.Objects)
            {
                if (!IsBlockingKind(Object.Kind) || !Well.IsInside(Object.Position)) { continue; }
                if (FVector2D::Distance(Object.Position, SpotOf(Skirmish.Controller, 0)) < 900.0) { continue; }
                Out = Object.Position;
                return true;
            }
        }
        return false;
    }
}

ARRANGE_TEST(FArrangeOpenTest, "StartOpensArranging")
bool FArrangeOpenTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!Skirmish.IsReady()) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->GetSight()->bRevealAll = false;
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M3")))) { return false; }
    TestTrue(TEXT("both Teams on the field"), C->GetSelection()->GetGroupCount() == 4 && C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount() > 0);
    for (int32 Group = 0; Group < C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
    {
        TestFalse(TEXT("no enemy seen"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetAnchor(Group)->IsSeen());
    }
    const TArray<FVector> Before = Everyone(C);
    Skirmish.Tick(180);
    TestTrue(TEXT("nobody moved"), Furthest(Before, Everyone(C)) < 5.0);
    TestEqual(TEXT("no quiet time counted"), C->GetMatch()->GetSight()->GetQuiet().QuietSeconds, 0.f);
    C->GamepadMenuPressed();   // as Enter does
    TestTrue(TEXT("the second START begins the match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    return true;
}

ARRANGE_TEST(FArrangeMoveTest, "MoveAndTurn")
bool FArrangeMoveTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const TArray<ASkirmishCharacter*> Members = C->GetSelection()->GetGroupMembers(1);
    const FVector2D Behind = FVector2D(Members[1]->GetActorLocation()) - SpotOf(C, 1);
    if (!TestTrue(TEXT("a legal move"), Shift(C, 1))) { return false; }
    TestTrue(TEXT("formation kept"), FVector2D::Distance(FVector2D(Members[1]->GetActorLocation()) - SpotOf(C, 1), Behind) < 5.0);
    TestTrue(TEXT("turned"), C->GetArrange()->TurnArranged(1, 90.f));
    TestEqual(TEXT("the anchor faces it"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("the formation turned with it"),
        FVector2D::Distance(FVector2D(Members[1]->GetActorLocation()) - SpotOf(C, 1), Behind.GetRotated(90.0)) < 5.0);
    Skirmish.Tick(60);
    TestEqual(TEXT("and it stays turned"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("the Commander turns too"), C->GetArrange()->TurnArranged(0, -90.f));
    Skirmish.Tick(60);
    TestEqual(TEXT("and stays so"), YawOf(C, 0), -90.f, 1.f);

    const FVector2D Was = SpotOf(C, 1);
    TestTrue(TEXT("outside"), C->GetArrange()->MoveArranged(1, FVector2D(0, 0)) == ESkirmishDrop::Outside);
    TestTrue(TEXT("onto another Group"), C->GetArrange()->MoveArranged(1, SpotOf(C, 2)) == ESkirmishDrop::Overlaps);
    TestTrue(TEXT("refused moves change nothing"), FVector2D::Distance(SpotOf(C, 1), Was) < 1.0);
    TestFalse(TEXT("and are explained"), C->GetNotices()->GetNotice().IsEmpty());
    return true;
}

ARRANGE_TEST(FArrangeBlockedTest, "SolidObjectRefused")
bool FArrangeBlockedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!Skirmish.IsReady()) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    bool bTried = false;
    for (int32 Seed = 1; Seed < 200 && !bTried; ++Seed)
    {
        if (!OpenArranging(Skirmish, TEXT("M1"), Seed)) { return false; }
        const FMapPlan& Plan = AGeneratedMap::Find(Skirmish.World)->GetPlan();
        const FBox2D Well = Plan.StartZones[0].ExpandBy(-500.0);
        for (const FMapObject& Object : Plan.Objects)
        {
            if (!IsBlockingKind(Object.Kind) || !Well.IsInside(Object.Position)) { continue; }
            if (FVector2D::Distance(Object.Position, SpotOf(C, 0)) < 900.0) { continue; }
            const FVector2D Was = SpotOf(C, 1);
            TestTrue(TEXT("on a solid object"), C->GetArrange()->MoveArranged(1, Object.Position) == ESkirmishDrop::Blocked);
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
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const auto Concealed = [C]()
    {
        for (const FSkirmishGroupView& View : BuildHudState(*C).Groups) { if (View.Number == C->GetSelection()->NumberForGroup(1)) { return View.bConcealed; } }
        return false;
    };
    TestFalse(TEXT("in the open"), Concealed());
    for (const ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1))
    {
        AActor* Tree = Skirmish.World->SpawnActor<ATargetPoint>(Member->GetActorLocation(), FRotator::ZeroRotator);
        Tree->Tags.Add(TEXT("SkirmishPine"));
    }
    TestTrue(TEXT("among pines at once"), Concealed());
    TestTrue(TEXT("moved away"), Shift(C, 1));
    TestFalse(TEXT("in the open again"), Concealed());
    return true;
}

ARRANGE_TEST(FArrangeOrdersTest, "OrdersHeld")
bool FArrangeOrdersTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M4")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const EGroupOrder Kinds[] = { EGroupOrder::Move, EGroupOrder::Scout, EGroupOrder::Defend, EGroupOrder::AttackMove };
    for (int32 i = 0; i < 4; ++i)
    {
        const int32 Group = i + 1;
        C->GetSelection()->ToggleCommandGroup(Group);
        const FVector Goal = AGeneratedMap::Find(Skirmish.World)->GroundPoint(SpotOf(C, Group) + FVector2D(2500.0, 0.0));
        TestEqual(TEXT("ordered"), C->GetOrderInput()->OrderMoveTo(Goal, TOptional<float>(), Kinds[i]), 1);
        C->GetSelection()->ToggleCommandGroup(Group);
    }
    const TArray<FVector> Before = Everyone(C);
    Skirmish.Tick(180);
    TestTrue(TEXT("nobody moved"), Furthest(Before, Everyone(C)) < 5.0);
    for (int32 i = 0; i < 4; ++i) { TestTrue(TEXT("the order is kept"), C->GetMatch()->GetCommands()->GetOrder(i + 1).Kind == Kinds[i]); }
    TArray<FVector2D> Start;
    for (int32 Group = 0; Group < 5; ++Group) { Start.Add(SpotOf(C, Group)); }
    C->GetArrange()->BeginMatch();
    Skirmish.Tick(180);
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
        FSkirmishTestWorld Skirmish(true);
        if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M3")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        TestTrue(TEXT("turned"), C->GetArrange()->TurnArranged(1, 90.f));
        C->GetSelection()->ToggleCommandGroup(3);
        FSkirmishAim Friend;
        Friend.Kind = ESkirmishAim::Friendly;
        Friend.Group = 2;
        TestTrue(TEXT("a follow chosen by name"), C->GetOrderInput()->OrderContext(Friend));
        const FVector2D Second = SpotOf(C, 1), Third = SpotOf(C, 3);
        C->GetArrange()->BeginMatch();
        Skirmish.Tick(180);
        TestTrue(TEXT("a default follower stands"), FVector2D::Distance(SpotOf(C, 1), Second) < 5.0);
        TestEqual(TEXT("facing as arranged"), YawOf(C, 1), 90.f, 1.f);
        TestTrue(TEXT("one told to follow another Group goes at once"), FVector2D::Distance(SpotOf(C, 3), Third) > 50.0);

        if (bStruck) { C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(0, 1); }
        else
        {
            const FVector2D From = SpotOf(C, 0);
            for (int32 Frame = 0; Frame < 300 && FVector2D::Distance(SpotOf(C, 0), From) < 250.0; ++Frame)
            {
                C->GetSelection()->GetGroupAnchor(0)->AddMovementInput(FVector::XAxisVector, 1.f);
                Skirmish.Tick(1);
            }
        }
        Skirmish.Tick(240);
        TestTrue(bStruck ? TEXT("struck: they follow") : TEXT("the Commander walked: they follow"), FVector2D::Distance(SpotOf(C, 1), Second) > 100.0);
    }
    return true;
}

ARRANGE_TEST(FArrangeBackTest, "BackKeepsTheMatch")
bool FArrangeBackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const auto Enemy = [C]()
    {
        FString Out;
        for (int32 Group = 0; Group < C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
        {
            Out += C->GetMatch()->GetEnemyCommands()->GetRoster()->GetUnit(Group)->Id.ToString() + TEXT(",");
        }
        return Out;
    };
    if (!TestTrue(TEXT("moved"), Shift(C, 1)) || !TestTrue(TEXT("turned"), C->GetArrange()->TurnArranged(1, 90.f))) { return false; }
    const FVector2D Laid = SpotOf(C, 1);
    const FString Theirs = Enemy();
    const int32 Seed = AGeneratedMap::Find(Skirmish.World)->GetPlan().Seed;

    C->CancelPressed();
    TestTrue(TEXT("Esc goes back to the builder"), C->GetFlow()->GetStep() == ESkirmishStep::Builder);
    TestTrue(TEXT("start again"), C->GetBuilder()->BuilderStart());
    TestEqual(TEXT("same map"), AGeneratedMap::Find(Skirmish.World)->GetPlan().Seed, Seed);
    TestEqual(TEXT("same enemy"), Enemy(), Theirs);
    TestTrue(TEXT("same layout"), FVector2D::Distance(SpotOf(C, 1), Laid) < 5.0);
    TestEqual(TEXT("same facing"), YawOf(C, 1), 90.f, 1.f);

    C->GetArrange()->LeaveArranging();
    C->GetBuilder()->SetTeam(TeamFrom(TEXT("M3")));
    TestTrue(TEXT("start with another Team"), C->GetBuilder()->BuilderStart());
    TestEqual(TEXT("laid out afresh"), YawOf(C, 1), 0.f, 1.f);
    return true;
}

ARRANGE_TEST(FArrangeRematchTest, "RematchKeepsLayout")
bool FArrangeRematchTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    if (!TestTrue(TEXT("moved"), Shift(C, 1)) || !TestTrue(TEXT("turned"), C->GetArrange()->TurnArranged(1, 90.f))) { return false; }
    const FVector2D Laid = SpotOf(C, 1);
    C->GetSelection()->ToggleCommandGroup(1);
    C->GetOrderInput()->StopSelected();   // a Defend order, to see it gone
    C->GetArrange()->BeginMatch();
    C->GetFlow()->GiveUp();
    // The same map again, so that the same spot is surely open.
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(5);
    C->GetFlow()->Rematch();
    TestTrue(TEXT("arranging again"), C->GetFlow()->IsArranging());
    TestTrue(TEXT("same layout"), FVector2D::Distance(SpotOf(C, 1), Laid) < 5.0);
    TestEqual(TEXT("same facing"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("orders back to Follow"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Follow);
    return true;
}

ARRANGE_TEST(FArrangeKeysTest, "MatchKeysAreSafe")
bool FArrangeKeysTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const TArray<FVector> Before = Everyone(C);
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->StopSelected();
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->FollowCommander();
    C->GetOrderInput()->ToggleHoldFire();
    C->GetSelection()->TakeCommander();
    C->GetView()->TacticalPressed(10.0);
    C->StartJump();
    C->GetSelection()->TapNumber(1, false, 10.0);
    C->GetSelection()->TapNumber(1, false, 10.1);
    C->GetSelection()->SelectNext();
    C->MoveForward(1.f);
    Skirmish.Tick(120);
    TestTrue(TEXT("nobody moved"), Furthest(Before, Everyone(C)) < 5.0);
    TestEqual(TEXT("still the Commander"), C->GetSelection()->GetActiveGroup(), C->GetSelection()->GetCommanderGroup());
    C->GetArrange()->BeginMatch();
    C->GetSelection()->TapNumber(1, false, 20.0);
    C->GetSelection()->TapNumber(1, false, 20.1);
    TestEqual(TEXT("control passes once the match runs"), C->GetSelection()->GetActiveGroup(), C->GetSelection()->GroupForNumber(1));
    return true;
}

// Before the fight nobody stands in for the recipients, and an armed click orders instead of dragging a Group.
ARRANGE_TEST(FArrangeArmedTest, "ArmedOrdersNeedRecipients")
bool FArrangeArmedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishOrderInputComponent& Input = *C->GetOrderInput();
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    const FGroupOrder Held = Commands->GetOrder(0);
    const auto CommanderKept = [&]() { return Commands->GetOrder(0).Kind == Held.Kind && Commands->GetOrder(0).Goal == Held.Goal; };
    const FVector2D Middle = AGeneratedMap::Find(Skirmish.World)->GetPlan().StartZones[0].GetCenter();
    const FVector Ground = AGeneratedMap::Find(Skirmish.World)->GroundPoint(Middle);

    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    TestFalse(TEXT("nothing to arm for"), Input.IsArmed());
    TestEqual(TEXT("and says so"), C->GetNotices()->GetNotice(), C->GetGamepad()->SelectHint());
    TestEqual(TEXT("nobody"), Input.EffectiveRecipients().Num(), 0);
    C->GetArrange()->ArrangePress(true, Ground);
    C->GetArrange()->ArrangeRelease();
    Input.StopSelected();
    Input.FollowCommander();
    TestTrue(TEXT("the Commander is given nothing"), CommanderKept());

    C->GetSelection()->ToggleCommandGroup(1);
    // A controller aims with the screen centre, which needs no mouse: the test world has none.
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->PlayerCameraManager->UpdateCamera(0.1f);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.SelectPressed();
    TestFalse(TEXT("no Group is dragged"), C->GetArrange()->HasGesture());
    TestTrue(TEXT("an order is placed"), Input.IsPlacing());
    Input.SelectReleased();
    TestTrue(TEXT("a first order"), Commands->GetOrder(1).Kind == EGroupOrder::AttackMove);
    TestTrue(TEXT("disarmed"), !Input.IsArmed() && CommanderKept());
    return true;
}

ARRANGE_TEST(FArrangeFlagTest, "FlagSkipsArranging")
bool FArrangeFlagTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!Skirmish.IsReady()) { return false; }
    // As -SandboxTeam= does.
    const FArmyTeam Team = TeamFrom(TEXT("M1"));
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), Team, Team);
    TestFalse(TEXT("straight into the match"), Skirmish.Controller->GetFlow()->IsArranging());
    return true;
}


ARRANGE_TEST(FArrangeDragTest, "LeftDragMoves")
bool FArrangeDragTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    FVector2D Rock;
    if (!Skirmish.IsReady() || !TestTrue(TEXT("a map with an obstacle"), OpenByObstacle(Skirmish, TEXT("M2"), Rock))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector2D Was = SpotOf(C, 1);
    FVector2D Open;
    if (!TestTrue(TEXT("an open spot"), LegalSpot(C, 1, Open))) { return false; }

    C->GetArrange()->ArrangePress(false, FigureAt(C, 1));
    C->GetArrange()->ArrangeDrag(FVector(Open, 0.0));
    TestTrue(TEXT("it follows the pointer"), FVector2D::Distance(SpotOf(C, 1), Open) < 5.0);
    C->GetArrange()->ArrangeRelease();
    TestTrue(TEXT("and stays"), FVector2D::Distance(SpotOf(C, 1), Open) < 5.0);
    TestFalse(TEXT("a drag selects nothing"), Chosen(C, 1));

    C->GetArrange()->ArrangePress(false, FigureAt(C, 1));
    C->GetArrange()->ArrangeDrag(FVector(Was, 0.0));
    C->GetArrange()->ArrangeDrag(FVector(Rock, 0.0));
    C->GetArrange()->ArrangeRelease();
    TestTrue(TEXT("released on a rock, it goes back"), FVector2D::Distance(SpotOf(C, 1), Open) < 5.0);
    TestFalse(TEXT("and says why"), C->GetNotices()->GetNotice().IsEmpty());

    C->GetArrange()->ArrangePress(false, FigureAt(C, 1));
    C->GetArrange()->ArrangeRelease();
    TestTrue(TEXT("a click selects"), Chosen(C, 1));
    TestTrue(TEXT("and moves nothing"), FVector2D::Distance(SpotOf(C, 1), Open) < 5.0);
    return true;
}

ARRANGE_TEST(FArrangeRightDragTest, "RightDragTurns")
bool FArrangeRightDragTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ToggleCommandGroup(2);
    const FVector2D Was = SpotOf(C, 1);
    const FVector Press = FigureAt(C, 1);
    C->GetArrange()->ArrangePress(true, Press);
    C->GetArrange()->ArrangeDrag(Press + FVector(0.0, 100.0, 0.0));
    C->GetArrange()->ArrangeRelease();
    TestEqual(TEXT("it faces east"), YawOf(C, 1), 90.f, 1.f);
    TestTrue(TEXT("where it stood"), FVector2D::Distance(SpotOf(C, 1), Was) < 5.0);
    TestTrue(TEXT("no follow Order"), C->GetMatch()->GetCommands()->GetOrder(2).Kind == EGroupOrder::Follow && C->GetOrderInput()->GetFollowLeader(2) == INDEX_NONE);
    TestTrue(TEXT("the selection is kept"), Chosen(C, 2));
    return true;
}

ARRANGE_TEST(FArrangeRightClickTest, "RightClick")
bool FArrangeRightClickTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M3")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ToggleCommandGroup(2);
    const FVector Goal = AGeneratedMap::Find(Skirmish.World)->GroundPoint(SpotOf(C, 2) + FVector2D(2500.0, 0.0));
    const FVector2D Was = SpotOf(C, 2);
    C->GetArrange()->ArrangePress(true, Goal);
    C->GetArrange()->ArrangeRelease();
    Skirmish.Tick(60);
    TestTrue(TEXT("a Move is held"), C->GetMatch()->GetCommands()->GetOrder(2).Kind == EGroupOrder::Move);
    TestTrue(TEXT("nobody moved"), FVector2D::Distance(SpotOf(C, 2), Was) < 5.0);

    C->GetSelection()->ToggleCommandGroup(3);
    C->GetArrange()->ArrangePress(true, FigureAt(C, 1));
    C->GetArrange()->ArrangeRelease();
    TestEqual(TEXT("a right click on a friend holds a follow"), C->GetOrderInput()->GetFollowLeader(3), 1);
    return true;
}

ARRANGE_TEST(FArrangeScreenTest, "Screen")
bool FArrangeScreenTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    UClass* Class = LoadClass<USkirmishArrangeWidget>(nullptr, TEXT("/Game/UI/WBP_Arrange.WBP_Arrange_C"));
    USkirmishArrangeWidget* Screen = Class ? CreateWidget<USkirmishArrangeWidget>(Skirmish.World, Class) : nullptr;
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    if (!TestTrue(TEXT("complete"), Screen->IsComplete())) { return false; }
    Screen->SetController(C);
    const FString Enemy = Screen->EnemyText->GetText().ToString();
    TestTrue(TEXT("names their Army and nothing else"),
        Enemy == TEXT("Enemy: Dwarves") || Enemy == TEXT("Enemy: Orcs & Goblins") || Enemy == TEXT("Enemy: Elves"));
    TestEqual(TEXT("the cards are built"), BuildHudState(*C).Groups.Num(), C->GetSelection()->GetGroupCount());
    Screen->StartButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("START begins the match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    return true;
}

ARRANGE_TEST(FArrangeCameraTest, "Camera")
bool FArrangeCameraTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FMapPlan& Plan = AGeneratedMap::Find(Skirmish.World)->GetPlan();
    ACameraActor* Camera = Cast<ACameraActor>(C->GetViewTarget());
    if (!TestNotNull(TEXT("an arranging camera"), Camera)) { return false; }
    TestEqual(TEXT("straight down"), static_cast<float>(Camera->GetActorRotation().Pitch), -90.f, 0.1f);
    TestEqual(TEXT("the enemy's end up"), static_cast<float>(Camera->GetActorUpVector().X), 1.f, 0.01f);
    // A 16:9 screen with a 90 degree view across.
    const auto Seen = [Camera](const FVector& Point)
    {
        const FVector Local = Camera->GetActorTransform().InverseTransformPosition(Point);
        return Local.X > 0.0 && FMath::Abs(Local.Y) <= Local.X && FMath::Abs(Local.Z) <= Local.X * 9.0 / 16.0;
    };
    const FBox2D Zone = Plan.StartZones[0];
    for (const FVector2D& Corner : { Zone.Min, Zone.Max, FVector2D(Zone.Min.X, Zone.Max.Y), FVector2D(Zone.Max.X, Zone.Min.Y) })
    {
        TestTrue(TEXT("corner on screen"), Seen(AGeneratedMap::Find(Skirmish.World)->GroundPoint(Corner)));
    }
    const float Facing = static_cast<float>(C->GetControlRotation().Yaw);
    C->GetView()->LookYaw(5.f);
    TestEqual(TEXT("the mouse does not turn the Commander"), static_cast<float>(C->GetControlRotation().Yaw), Facing, 0.1f);
    Skirmish.Tick(1);
    const FVector Start = Camera->GetActorLocation();
    C->MoveForward(1.f);
    TestTrue(TEXT("forward pans up the screen"), Camera->GetActorLocation().X > Start.X);
    for (int32 i = 0; i < 2000; ++i) { C->MoveForward(-1.f); C->MoveRight(1.f); }
    const FVector End = Camera->GetActorLocation();
    TestEqual(TEXT("stops at the west edge"), static_cast<float>(End.X), -Plan.SizeCm * 0.5f, 1.f);
    TestEqual(TEXT("and the side"), static_cast<float>(End.Y), Plan.SizeCm * 0.5f, 1.f);
    TestTrue(TEXT("the Commander did not walk"), FVector2D::Distance(SpotOf(C, 0), Zone.GetCenter()) < 3000.0);
    C->GetArrange()->BeginMatch();
    TestTrue(TEXT("the match is seen from the Commander"), C->GetViewTarget() == C->GetPawn());
    return true;
}


ARRANGE_TEST(FArrangeFacingTest, "CommanderIsFreeAfterStart")
bool FArrangeFacingTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    if (!TestTrue(TEXT("turned"), C->GetArrange()->TurnArranged(0, 90.f))) { return false; }
    C->GetArrange()->BeginMatch();
    // As after walking: the player faces another way and stops.
    C->SetControlRotation(FRotator::ZeroRotator);
    C->GetSelection()->GetGroupAnchor(0)->SetActorRotation(FRotator::ZeroRotator);
    Skirmish.Tick(60);
    TestEqual(TEXT("the Commander is not turned back"), YawOf(C, 0), 0.f, 1.f);
    return true;
}

ARRANGE_TEST(FArrangePointerTest, "DragPointsAtTheGround")
bool FArrangePointerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector Figure = FigureAt(C, 1);
    const FVector From = Figure + FVector(-1500.0, 0.0, 2000.0);
    const FVector Way = (Figure - From).GetSafeNormal();
    FVector Point;
    if (!TestTrue(TEXT("on the figure"), C->GetArrange()->ArrangeRayPoint(From, Way, Point))) { return false; }
    TestTrue(TEXT("a press finds the figure"), FVector::Dist(Point, Figure) < 1.0);
    C->GetArrange()->ArrangePress(false, Point);
    if (!TestTrue(TEXT("mid drag"), C->GetArrange()->ArrangeRayPoint(From, Way, Point))) { return false; }
    const double Ground = AGeneratedMap::Find(Skirmish.World)->GroundPoint(FVector2D(Point)).Z;
    TestEqual(TEXT("a drag sees past the figure to the ground"), static_cast<float>(Point.Z), static_cast<float>(Ground), 15.f);
    return true;
}

ARRANGE_TEST(FArrangeDefendShownTest, "HeldDefendIsDrawn")
bool FArrangeDefendShownTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ToggleCommandGroup(1);
    const FVector Goal = AGeneratedMap::Find(Skirmish.World)->GroundPoint(SpotOf(C, 1) + FVector2D(2500.0, 0.0));
    if (!TestEqual(TEXT("ordered"), C->GetOrderInput()->OrderMoveTo(Goal, TOptional<float>(), EGroupOrder::Defend), 1)) { return false; }
    bool bSeen = false;
    for (const FSkirmishGroupView& View : BuildHudState(*C).Groups)
    {
        if (View.Number != C->GetSelection()->NumberForGroup(1)) { continue; }
        bSeen = true;
        TestTrue(TEXT("where it is bound"), View.Destination.IsSet() && View.Route.Num() >= 2);
    }
    TestTrue(TEXT("its view"), bSeen);
    return true;
}

ARRANGE_TEST(FArrangeHeldRoomTest, "HeldAttackMoveTakesRoom")
bool FArrangeHeldRoomTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("M2")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector Goal = AGeneratedMap::Find(Skirmish.World)->GroundPoint(SpotOf(C, 1) + FVector2D(2500.0, 0.0));
    C->GetSelection()->ToggleCommandGroup(1);
    if (!TestEqual(TEXT("first"), C->GetOrderInput()->OrderMoveTo(Goal, TOptional<float>(), EGroupOrder::AttackMove), 1)) { return false; }
    C->GetSelection()->ToggleCommandGroup(1);
    C->GetSelection()->ToggleCommandGroup(2);
    C->GetOrderInput()->OrderMoveTo(Goal, TOptional<float>(), EGroupOrder::AttackMove);
    const FGroupOrder& Second = C->GetMatch()->GetCommands()->GetOrder(2);
    TestTrue(TEXT("not onto the first"), Second.Kind != EGroupOrder::AttackMove
        || FVector::Dist2D(Second.Goal, C->GetMatch()->GetCommands()->GetOrder(1).Goal) > 100.0);
    return true;
}

ARRANGE_TEST(FArrangeBuilderCameraTest, "BuilderCameraClearsTheHills")
bool FArrangeBuilderCameraTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!Skirmish.IsReady()) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    for (int32 Seed = 1; Seed < 100; ++Seed)
    {
        C->GetFlow()->EnterMainMenu();
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
        C->GetFlow()->EnterNewGame();
        const AActor* Camera = C->GetViewTarget();
        const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
        if (!Camera || !Map) { return false; }
        const double Ground = Map->GroundPoint(FVector2D(Camera->GetActorLocation())).Z;
        if (Ground < 150.0) { continue; }
        TestTrue(TEXT("well above the hill it stands on"), Camera->GetActorLocation().Z >= Ground + 600.0);
        return true;
    }
    AddError(TEXT("no map with a hill under the camera"));
    return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArrangeWheelZoomTest, "SkirmishSandbox.Player.ZoomMovesTheArrangeCamera",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FArrangeWheelZoomTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging opens"), OpenArranging(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const AActor* Camera = C->GetViewTarget();
    const FVector Before = Camera->GetActorLocation();
    C->GetView()->ZoomCamera(1);
    TestFalse(TEXT("the overview camera moved"), Camera->GetActorLocation().Equals(Before, 1.0));
    return true;
}

#endif
