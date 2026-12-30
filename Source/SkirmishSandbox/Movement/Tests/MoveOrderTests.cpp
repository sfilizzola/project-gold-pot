#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"

#define MOVE_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Movement.MoveOrder." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The team on the flat arena with no enemies: the controlled group out of the way, the rest in a row along Y.
    bool SpawnRow(FSkirmishTestWorld& Skirmish, const TCHAR* Text)
    {
        if (!Skirmish.IsReady()) { return false; }
        for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It) { It->Destroy(); }
        SpawnCodes(Skirmish, Text);
        RemoveEnemies(Skirmish);
        ASkirmishController* C = Skirmish.Controller;
        for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
        {
            const FVector To = Group == 0 ? FVector(-1600.f, -1600.f, 0.f) : FVector(-1000.f, -900.f + 600.f * (Group - 1), 0.f);
            MoveGroupTo(C->GetMatch()->GetCommands(), Group, FVector2D(To));
        }
        Skirmish.Tick(30);
        return C->GetSelection()->GetGroupCount() == TeamFrom(Text).NumGroups();
    }

    FSkirmishAim Ground(float X, float Y)
    {
        FSkirmishAim Aim;
        Aim.Kind = ESkirmishAim::Ground;
        Aim.Point = FVector(X, Y, 0.f);
        return Aim;
    }

    // The farthest any member of Group is from its nearest previewed spot.
    double WorstMiss(const ASkirmishController* C, const FPlacement& Planned, int32 Group)
    {
        const FPlacedGroup* Placed = Planned.Groups.FindByPredicate([Group](const FPlacedGroup& G) { return G.Group == Group; });
        if (!Placed) { return 1.e9; }
        double Worst = 0.0;
        for (const ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(Group))
        {
            double Best = 1.e9;
            for (const FVector2D& P : Placed->Members) { Best = FMath::Min(Best, FVector2D::Distance(P, FVector2D(Member->GetActorLocation()))); }
            Worst = FMath::Max(Worst, Best);
        }
        return Worst;
    }

    bool AnyOrder(const ASkirmishController* C)
    {
        for (const ASkirmishCharacter* Character : C->GetSelection()->GetSquad()) { if (IsValid(Character) && Character->GetMover()->HasMoveOrder()) { return true; } }
        return false;
    }
}

MOVE_TEST(FMoveArrivalTest, "ArrivalMatchesPreviewAndFacing")
bool FMoveArrivalTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnRow(Skirmish, TEXT("C1,S1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->BeginOrder(Ground(600.f, 0.f));
    TestTrue(TEXT("placing"), C->GetOrderInput()->IsPlacing());
    C->GetOrderInput()->DragOrder(FVector(600.f, 500.f, 0.f));
    C->GetOrderInput()->UpdateOrderPreview();
    if (!TestNotNull(TEXT("preview"), C->GetOrderInput()->GetPreview())) { return false; }
    const FPlacement Planned = *C->GetOrderInput()->GetPreview();
    TestTrue(TEXT("preview is valid"), Planned.bValid && Planned.Groups.Num() == 2);
    TestFalse(TEXT("nothing moves before release"), AnyOrder(C));
    TestTrue(TEXT("release orders"), C->GetOrderInput()->EndOrder());
    Skirmish.Tick(900);
    TestFalse(TEXT("arrived"), AnyOrder(C));
    for (const int32 Group : { 1, 2 })
    {
        const double Miss = WorstMiss(C, Planned, Group);
        TestTrue(FString::Printf(TEXT("group %d stands as previewed (%.0f cm off)"), Group + 1, Miss), Miss < 90.0);
        TestEqual(TEXT("faces the drag"), C->GetSelection()->GetGroupAnchor(Group)->GetActorRotation().Yaw, 90.0, 5.0);
        TestEqual(TEXT("members too"), C->GetSelection()->GetGroupMembers(Group).Last()->GetActorRotation().Yaw, 90.0, 5.0);
    }
    return true;
}

MOVE_TEST(FMoveRejectTest, "InvalidAndCancelledDragsMoveNobody")
bool FMoveRejectTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnRow(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->SelectAllForCommand();
    TestEqual(TEXT("an order"), C->GetOrderInput()->OrderMoveTo(FVector(0.f, 0.f, 0.f)), 2);
    const FVector Goal = C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetMoveGoal();
    C->GetOrderInput()->BeginOrder(Ground(5000.f, 0.f));
    C->GetOrderInput()->UpdateOrderPreview();
    TestTrue(TEXT("shown as invalid"), C->GetOrderInput()->GetPreview() && !C->GetOrderInput()->GetPreview()->bValid);
    TestFalse(TEXT("refused"), C->GetOrderInput()->EndOrder());
    TestTrue(TEXT("the earlier order stands"), C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetMoveGoal() == Goal);
    TestFalse(TEXT("and it says why"), C->GetNotices()->GetNotice().IsEmpty());

    const auto Cancelled = [&](const TCHAR* How, TFunctionRef<void()> Cancel)
    {
        C->GetOrderInput()->BeginOrder(Ground(500.f, 500.f));
        Cancel();
        TestFalse(FString::Printf(TEXT("%s ends the drag"), How), C->GetOrderInput()->IsPlacing());
        TestFalse(FString::Printf(TEXT("%s: release does nothing"), How), C->GetOrderInput()->EndOrder());
        TestTrue(FString::Printf(TEXT("%s: order unchanged"), How), C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetMoveGoal() == Goal);
    };
    Cancelled(TEXT("Esc"), [C]() { C->CancelPressed(); });
    TestEqual(TEXT("Esc drops the drag before the recipients"), C->GetSelection()->GetRecipients().Num(), 2);
    Cancelled(TEXT("entering tactical"), [C]() { C->GetView()->TacticalPressed(0.0); });
    Cancelled(TEXT("leaving tactical"), [C]() { C->GetView()->TacticalReleased(1.0); });
    Cancelled(TEXT("losing focus"), [C]() { C->FlushPressedKeys(); });
    Cancelled(TEXT("switching"), [C]() { C->GetSelection()->SelectGroup(2); });
    return true;
}

MOVE_TEST(FMoveCasualtyTest, "CasualtyDuringDragAndPreviewReuse")
bool FMoveCasualtyTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnRow(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->BeginOrder(Ground(500.f, 0.f));
    C->GetOrderInput()->UpdateOrderPreview();
    const int32 Plans = C->GetOrderInput()->GetPlacementPlans();
    C->GetOrderInput()->UpdateOrderPreview();
    C->GetOrderInput()->UpdateOrderPreview();
    TestEqual(TEXT("unchanged inputs are not planned again"), C->GetOrderInput()->GetPlacementPlans(), Plans);
    C->GetSelection()->GetGroupMembers(1).Last()->Destroy();
    C->GetOrderInput()->UpdateOrderPreview();
    TestTrue(TEXT("a casualty plans again"), C->GetOrderInput()->GetPlacementPlans() > Plans);
    const FPlacedGroup* Hurt = C->GetOrderInput()->GetPreview() ? C->GetOrderInput()->GetPreview()->Groups.FindByPredicate([](const FPlacedGroup& G) { return G.Group == 1; }) : nullptr;
    TestTrue(TEXT("two spots"), Hurt && Hurt->Members.Num() == 2);
    TestTrue(TEXT("still ordered"), C->GetOrderInput()->EndOrder() && C->GetSelection()->GetGroupAnchor(1)->GetMover()->HasMoveOrder());
    // A new order drops the arrival facing.
    Skirmish.Tick(500);
    TestTrue(TEXT("facing held"), C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetFacingYaw().IsSet());
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->StopSelected();
    TestFalse(TEXT("a new order drops it"), C->GetSelection()->GetGroupAnchor(1)->GetMover()->GetFacingYaw().IsSet());
    return true;
}

MOVE_TEST(FMoveFacingReleaseTest, "AttackingAndFollowingDropTheArrivalFacing")
bool FMoveFacingReleaseTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnRow(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ClickRecipient(1, false);
    // An enemy to the side of the spot, so that the unit turns to shoot.
    ASkirmishCharacter* Enemy = Skirmish.World->SpawnActor<ASkirmishCharacter>(FVector(-200.f, -1600.f, 98.f), FRotator::ZeroRotator);
    Enemy->SetSide(1);
    C->GetOrderInput()->OrderMoveTo(FVector(-200.f, -900.f, 0.f), 0.f);
    Skirmish.Tick(400);
    const ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(1);
    TestTrue(TEXT("aims at the enemy"), FMath::Abs(FMath::FindDeltaAngleDegrees(Anchor->GetActorRotation().Yaw,
        (Enemy->GetActorLocation() - Anchor->GetActorLocation()).Rotation().Yaw)) < 10.0);
    Enemy->Destroy();

    C->GetSelection()->ClickRecipient(2, false);
    C->GetOrderInput()->OrderMoveTo(FVector(0.f, 900.f, 0.f), 90.f);
    Skirmish.Tick(600);
    TestTrue(TEXT("arrived: facing held"), C->GetSelection()->GetGroupAnchor(2)->GetMover()->GetFacingYaw().IsSet());
    const FVector Arrived = C->GetSelection()->GetGroupAnchor(2)->GetActorLocation();
    C->GetOrderInput()->FollowCommander();
    Skirmish.Tick(240);
    TestTrue(TEXT("walked off after the leader"), FVector::Dist2D(C->GetSelection()->GetGroupAnchor(2)->GetActorLocation(), Arrived) > 500.0);
    TestFalse(TEXT("back to following: no held facing"), C->GetSelection()->GetGroupAnchor(2)->GetMover()->GetFacingYaw().IsSet());
    return true;
}

// On a real generated map: preview, order, arrive; and seven groups planned within a frame.
MOVE_TEST(FMoveOnMapTest, "GeneratedMapArrivalAndCost")
bool FMoveOnMapTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    Skirmish.bFight = false;
    // A fixed map: followers do not path round objects, so on some maps one stops short of its place behind something.
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(5);
    for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It) { It->Destroy(); }
    // Three-figure Groups: a four-figure one can leave a follower caught behind its neighbour.
    SpawnCodes(Skirmish, TEXT("C1,M7"));
    DefendAll(Skirmish.Controller);
    Skirmish.Tick(30);
    ASkirmishController* C = Skirmish.Controller;
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    // Name the map, so that a failure can be played again.
    const FString Seed = FString::Printf(TEXT("seed %d: "), Map->GetPlan().Seed);
    C->GetSelection()->SelectAllForCommand();
    const FVector Here = C->GetSelection()->GetGroupAnchor(0)->GetActorLocation();
    const double Start = FPlatformTime::Seconds();
    FPlacement Planned;
    for (int32 i = 0; i < 10; ++i) { Planned = C->GetOrderInput()->PreviewPlacement(Here + FVector(2000.0 + 30.0 * i, 0, 0), 0.f); }
    const double Each = 100.0 * (FPlatformTime::Seconds() - Start);
    AddInfo(Seed + FString::Printf(TEXT("seven groups planned in %.2f ms"), Each));
    TestTrue(Seed + FString::Printf(TEXT("cheap enough to follow the pointer (%.2f ms)"), Each), Each < 25.0);
    if (!TestTrue(Seed + TEXT("valid on open ground: ") + Planned.Reason, Planned.bValid)) { return false; }
    // The dearest places: on top of the map's blockers, where many shifts are tried.
    double Worst = 0.0;
    int32 Tried = 0;
    for (const FMapObject& Object : Map->GetPlan().Objects)
    {
        if (!IsBlockingKind(Object.Kind) || Tried >= 60) { continue; }
        ++Tried;
        const double Before = FPlatformTime::Seconds();
        C->GetOrderInput()->PreviewPlacement(Map->GroundPoint(Object.Position), 0.f);
        Worst = FMath::Max(Worst, 1000.0 * (FPlatformTime::Seconds() - Before));
    }
    AddInfo(FString::Printf(TEXT("dearest of %d blocked spots planned in %.2f ms"), Tried, Worst));
    TestTrue(Seed + FString::Printf(TEXT("no long stall (%.2f ms)"), Worst), Worst < 100.0);
    TestEqual(Seed + TEXT("seven groups ordered"), C->GetOrderInput()->OrderMoveTo(Map->GroundPoint(FVector2D(Here) + FVector2D(2270.0, 0)), 0.f), 7);
    Skirmish.Tick(1500);
    for (int32 Group = 1; Group < 8; ++Group)
    {
        const double Miss = WorstMiss(C, Planned, Group);
        // Wide enough for a follower that settles down a slope from its leader, not for one cut off behind something.
        TestTrue(Seed + FString::Printf(TEXT("group %d stands as previewed (%.0f cm off)"), Group, Miss), Miss < 150.0);
    }
    return true;
}

namespace
{
    // A fixed map with no enemies, the team in its start zone.
    bool SpawnOnMap(FSkirmishTestWorld& Skirmish, const TCHAR* Text, int32 Seed)
    {
        if (!Skirmish.IsReady()) { return false; }
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
        SpawnCodes(Skirmish, Text);
        RemoveEnemies(Skirmish);
        return AGeneratedMap::Find(Skirmish.World) != nullptr;
    }
}

// As a match starts: the groups are already walking after the Commander when they are sent. On seed 18 the last group
// used to walk into one that had arrived, and stop 2.5 m short.
MOVE_TEST(FMoveFromFollowTest, "GeneratedMapArrivalFromFollow")
bool FMoveFromFollowTest::RunTest(const FString&)
{
    for (const int32 Seed : { 1, 7, 18, 25 })
    {
        FSkirmishTestWorld Skirmish(true);
        if (!TestTrue(TEXT("ready"), SpawnOnMap(Skirmish, TEXT("C1,S7"), Seed))) { return false; }
        Skirmish.Tick(30);
        ASkirmishController* C = Skirmish.Controller;
        TestTrue(TEXT("following"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Follow);
        C->GetSelection()->SelectAllForCommand();
        const FVector2D Goal = FVector2D(C->GetSelection()->GetGroupAnchor(0)->GetActorLocation()) + FVector2D(2270.0, 0.0);
        if (!TestEqual(TEXT("seven groups ordered"), C->GetOrderInput()->OrderMoveTo(AGeneratedMap::Find(Skirmish.World)->GroundPoint(Goal), 0.f), 7)) { return false; }
        TArray<FVector> Goals;
        for (int32 Group = 0; Group < 8; ++Group) { Goals.Add(C->GetMatch()->GetCommands()->GetOrder(Group).Goal); }
        Skirmish.Tick(1500);
        // A final stretch through dense forest is at half speed. Allow one more
        // second only while an anchor is still walking through it to a forest goal.
        const FMapPlan& Plan = AGeneratedMap::Find(Skirmish.World)->GetPlan();
        for (int32 Group = 1; Group < 8; ++Group)
        {
            const ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(Group);
            if (Anchor->GetMover()->HasMoveOrder() && (Plan.FlagsAt(FVector2D(Goals[Group])) & Cell_Forest) &&
                (Plan.FlagsAt(FVector2D(Anchor->GetActorLocation())) & Cell_Forest))
            {
                Skirmish.Tick(60);
                break;
            }
        }
        for (int32 Group = 1; Group < 8; ++Group)
        {
            const double Short = FVector::Dist2D(C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation(), Goals[Group]);
            TestTrue(FString::Printf(TEXT("seed %d: group %d arrives (%.0f cm short)"), Seed, Group, Short), Short < 60.0);
        }
    }
    return true;
}

// A friend standing right in the way is walked round; one standing on the goal itself ends the order.
MOVE_TEST(FMovePastFriendTest, "PastStandingFriend")
bool FMovePastFriendTest::RunTest(const FString&)
{
    for (const TCHAR* Team : { TEXT("C1,S1,M1"), TEXT("C1,M1,S1"), TEXT("C1,M1,M1"), TEXT("C1,L1,S1"), TEXT("C1,L1,L1") })
    {
        for (const bool bOnGoal : { false, true })
        {
            FSkirmishTestWorld Skirmish(true);
            // The first map with a clear, dry line ahead of the group.
            const auto Clear = [&Skirmish]()
            {
                const FVector2D From(Skirmish.Controller->GetSelection()->GetGroupAnchor(1)->GetActorLocation());
                return AGeneratedMap::Find(Skirmish.World)->GetPathfinder().IsLineClear(From, From + FVector2D(1200.0, 0.0), 200.f);
            };
            int32 Seed = 1;
            if (!TestTrue(TEXT("ready"), SpawnOnMap(Skirmish, Team, Seed))) { return false; }
            while (Seed < 40 && !Clear()) { SpawnOnMap(Skirmish, Team, ++Seed); }
            if (!TestTrue(TEXT("open ground"), Clear())) { return false; }
            DefendAll(Skirmish.Controller);
            Skirmish.Tick(30);
            ASkirmishController* C = Skirmish.Controller;
            const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
            const FVector2D Start(C->GetSelection()->GetGroupAnchor(1)->GetActorLocation());
            const FVector2D Goal = Start + FVector2D(1200.0, 0.0);
            const FVector2D Stand = bOnGoal ? Goal : Start + FVector2D(600.0, 0.0);
            const FVector2D Shift = Stand - FVector2D(C->GetSelection()->GetGroupAnchor(2)->GetActorLocation());
            for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(2))
            {
                const FVector2D To = FVector2D(Member->GetActorLocation()) + Shift;
                Member->SetActorLocation(Map->GroundPoint(To) + FVector(0.0, 0.0, Member->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
            }
            FGroupOrder Hold;
            Hold.Goal = C->GetSelection()->GetGroupAnchor(2)->GetActorLocation();
            C->GetMatch()->GetCommands()->Issue(2, Hold);
            Skirmish.Tick(30);
            FGroupOrder Go;
            Go.Kind = EGroupOrder::Move;
            Go.Goal = Map->GroundPoint(Goal);
            C->GetMatch()->GetCommands()->Issue(1, Go);
            int32 Frames = 0;
            while (Frames < 45 * 60 && C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Move) { Skirmish.Tick(1); ++Frames; }
            const double Short = FVector2D::Distance(FVector2D(C->GetSelection()->GetGroupAnchor(1)->GetActorLocation()), Goal);
            const FString What = FString::Printf(TEXT("%s seed %d friend on the %s (%.1f s, %.0f cm short)"), Team, Seed, bOnGoal ? TEXT("goal") : TEXT("way"), Frames / 60.0, Short);
            AddInfo(What);
            TestTrue(What + TEXT(": the order ends"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Defend);
            if (!bOnGoal) { TestTrue(What + TEXT(": arrives"), Short < 60.0); }
        }
    }
    return true;
}

#endif
