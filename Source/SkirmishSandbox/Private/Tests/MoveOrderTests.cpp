#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "SandboxEnemy.h"
#include "SkirmishTeam.h"

#define MOVE_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.MoveOrder." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The team on the flat arena with no enemies: the controlled group out of the way, the rest in a row along Y.
    bool SpawnRow(FSandboxTestWorld& Sandbox, const TCHAR* Text)
    {
        if (!Sandbox.IsReady()) { return false; }
        for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { It->Destroy(); }
        FSkirmishTeam Team;
        FSkirmishTeam::Parse(Text, FSkirmishRules(), Team);
        Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
        ASandboxController* C = Sandbox.Controller;
        for (int32 Group = 0; Group < C->GetGroupCount(); ++Group)
        {
            const FVector To = Group == 0 ? FVector(-1600.f, -1600.f, 0.f) : FVector(-1000.f, -900.f + 600.f * (Group - 1), 0.f);
            const FVector Delta = To - FVector(1, 1, 0) * C->GetGroupAnchor(Group)->GetActorLocation();
            for (ASandboxDummy* Member : C->GetGroupMembers(Group)) { Member->SetActorLocation(Member->GetActorLocation() + Delta); }
        }
        Sandbox.Tick(30);
        return C->GetGroupCount() == Team.Num();
    }

    FSandboxAim Ground(float X, float Y)
    {
        FSandboxAim Aim;
        Aim.Kind = ESandboxAim::Ground;
        Aim.Point = FVector(X, Y, 0.f);
        return Aim;
    }

    // The farthest any member of Group is from its nearest previewed spot.
    double WorstMiss(const ASandboxController* C, const FPlacement& Planned, int32 Group)
    {
        const FPlacedGroup* Placed = Planned.Groups.FindByPredicate([Group](const FPlacedGroup& G) { return G.Group == Group; });
        if (!Placed) { return 1.e9; }
        double Worst = 0.0;
        for (const ASandboxDummy* Member : C->GetGroupMembers(Group))
        {
            double Best = 1.e9;
            for (const FVector2D& P : Placed->Members) { Best = FMath::Min(Best, FVector2D::Distance(P, FVector2D(Member->GetActorLocation()))); }
            Worst = FMath::Max(Worst, Best);
        }
        return Worst;
    }

    bool AnyOrder(const ASandboxController* C)
    {
        for (const ASandboxDummy* Dummy : C->GetSquad()) { if (IsValid(Dummy) && Dummy->HasMoveOrder()) { return true; } }
        return false;
    }
}

MOVE_TEST(FMoveArrivalTest, "ArrivalMatchesPreviewAndFacing")
bool FMoveArrivalTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnRow(Sandbox, TEXT("C1,S1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SelectAllForCommand();
    C->BeginOrder(Ground(600.f, 0.f));
    TestTrue(TEXT("placing"), C->IsPlacing());
    C->DragOrder(FVector(600.f, 500.f, 0.f));
    C->UpdateOrderPreview();
    if (!TestNotNull(TEXT("preview"), C->GetPreview())) { return false; }
    const FPlacement Planned = *C->GetPreview();
    TestTrue(TEXT("preview is valid"), Planned.bValid && Planned.Groups.Num() == 2);
    TestFalse(TEXT("nothing moves before release"), AnyOrder(C));
    TestTrue(TEXT("release orders"), C->EndOrder());
    Sandbox.Tick(600);
    TestFalse(TEXT("arrived"), AnyOrder(C));
    for (const int32 Group : { 1, 2 })
    {
        const double Miss = WorstMiss(C, Planned, Group);
        TestTrue(FString::Printf(TEXT("group %d stands as previewed (%.0f cm off)"), Group + 1, Miss), Miss < 90.0);
        TestEqual(TEXT("faces the drag"), C->GetGroupAnchor(Group)->GetActorRotation().Yaw, 90.0, 5.0);
        TestEqual(TEXT("members too"), C->GetGroupMembers(Group).Last()->GetActorRotation().Yaw, 90.0, 5.0);
    }
    return true;
}

MOVE_TEST(FMoveRejectTest, "InvalidAndCancelledDragsMoveNobody")
bool FMoveRejectTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnRow(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SelectAllForCommand();
    TestEqual(TEXT("an order"), C->OrderMoveTo(FVector(0.f, 0.f, 0.f)), 2);
    const FVector Goal = C->GetGroupAnchor(1)->GetMoveGoal();
    C->BeginOrder(Ground(5000.f, 0.f));
    C->UpdateOrderPreview();
    TestTrue(TEXT("shown as invalid"), C->GetPreview() && !C->GetPreview()->bValid);
    TestFalse(TEXT("refused"), C->EndOrder());
    TestTrue(TEXT("the earlier order stands"), C->GetGroupAnchor(1)->GetMoveGoal() == Goal);
    TestFalse(TEXT("and it says why"), C->GetNotice().IsEmpty());

    const auto Cancelled = [&](const TCHAR* How, TFunctionRef<void()> Cancel)
    {
        C->BeginOrder(Ground(500.f, 500.f));
        Cancel();
        TestFalse(FString::Printf(TEXT("%s ends the drag"), How), C->IsPlacing());
        TestFalse(FString::Printf(TEXT("%s: release does nothing"), How), C->EndOrder());
        TestTrue(FString::Printf(TEXT("%s: order unchanged"), How), C->GetGroupAnchor(1)->GetMoveGoal() == Goal);
    };
    Cancelled(TEXT("Esc"), [C]() { C->CancelPressed(); });
    TestEqual(TEXT("Esc drops the drag before the recipients"), C->GetRecipients().Num(), 2);
    Cancelled(TEXT("entering tactical"), [C]() { C->TacticalPressed(); });
    Cancelled(TEXT("leaving tactical"), [C]() { C->TacticalReleased(); });
    Cancelled(TEXT("losing focus"), [C]() { C->FlushPressedKeys(); });
    Cancelled(TEXT("switching"), [C]() { C->SelectGroup(2); });
    return true;
}

MOVE_TEST(FMoveCasualtyTest, "CasualtyDuringDragAndPreviewReuse")
bool FMoveCasualtyTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnRow(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SelectAllForCommand();
    C->BeginOrder(Ground(500.f, 0.f));
    C->UpdateOrderPreview();
    const int32 Plans = C->GetPlacementPlans();
    C->UpdateOrderPreview();
    C->UpdateOrderPreview();
    TestEqual(TEXT("unchanged inputs are not planned again"), C->GetPlacementPlans(), Plans);
    C->GetGroupMembers(1).Last()->Destroy();
    C->UpdateOrderPreview();
    TestTrue(TEXT("a casualty plans again"), C->GetPlacementPlans() > Plans);
    const FPlacedGroup* Hurt = C->GetPreview() ? C->GetPreview()->Groups.FindByPredicate([](const FPlacedGroup& G) { return G.Group == 1; }) : nullptr;
    TestTrue(TEXT("two spots"), Hurt && Hurt->Members.Num() == 2);
    TestTrue(TEXT("still ordered"), C->EndOrder() && C->GetGroupAnchor(1)->HasMoveOrder());
    // A new order drops the arrival facing.
    Sandbox.Tick(500);
    TestTrue(TEXT("facing held"), C->GetGroupAnchor(1)->GetFacingYaw().IsSet());
    C->SelectAllForCommand();
    C->StopSelected();
    TestFalse(TEXT("a new order drops it"), C->GetGroupAnchor(1)->GetFacingYaw().IsSet());
    return true;
}

MOVE_TEST(FMoveFacingReleaseTest, "AttackingAndFollowingDropTheArrivalFacing")
bool FMoveFacingReleaseTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnRow(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->ClickRecipient(1, false);
    // An enemy to the side of the spot, so that the unit turns to shoot.
    ASandboxEnemy* Enemy = Sandbox.World->SpawnActor<ASandboxEnemy>(FVector(-200.f, -1600.f, 60.f), FRotator::ZeroRotator);
    Enemy->SetHitPoints(100000);
    C->OrderMoveTo(FVector(-200.f, -900.f, 0.f), 0.f);
    Sandbox.Tick(400);
    const ASandboxDummy* Anchor = C->GetGroupAnchor(1);
    TestTrue(TEXT("aims at the enemy"), FMath::Abs(FMath::FindDeltaAngleDegrees(Anchor->GetActorRotation().Yaw,
        (Enemy->GetActorLocation() - Anchor->GetActorLocation()).Rotation().Yaw)) < 10.0);
    Enemy->Destroy();

    C->ClickRecipient(2, false);
    C->OrderMoveTo(FVector(0.f, 900.f, 0.f), 90.f);
    Sandbox.Tick(600);
    TestTrue(TEXT("arrived: facing held"), C->GetGroupAnchor(2)->GetFacingYaw().IsSet());
    const FVector Arrived = C->GetGroupAnchor(2)->GetActorLocation();
    C->FollowCommander();
    Sandbox.Tick(240);
    TestTrue(TEXT("walked off after the leader"), FVector::Dist2D(C->GetGroupAnchor(2)->GetActorLocation(), Arrived) > 500.0);
    TestFalse(TEXT("back to following: no held facing"), C->GetGroupAnchor(2)->GetFacingYaw().IsSet());
    return true;
}

// On a real generated map: preview, order, arrive; and seven groups planned within a frame.
MOVE_TEST(FMoveOnMapTest, "GeneratedMapArrivalAndCost")
bool FMoveOnMapTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("ready"), Sandbox.IsReady())) { return false; }
    for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { It->Destroy(); }
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(TEXT("C1,S7"), FSkirmishRules(), Team);
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
    DefendAll(Sandbox.Controller);
    Sandbox.Tick(30);
    ASandboxController* C = Sandbox.Controller;
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    C->SelectAllForCommand();
    const FVector Here = C->GetGroupAnchor(0)->GetActorLocation();
    const double Start = FPlatformTime::Seconds();
    FPlacement Planned;
    for (int32 i = 0; i < 10; ++i) { Planned = C->PreviewPlacement(Here + FVector(2000.0 + 30.0 * i, 0, 0), 0.f); }
    const double Each = 100.0 * (FPlatformTime::Seconds() - Start);
    AddInfo(FString::Printf(TEXT("seven groups planned in %.2f ms"), Each));
    TestTrue(FString::Printf(TEXT("cheap enough to follow the pointer (%.2f ms)"), Each), Each < 25.0);
    if (!TestTrue(TEXT("valid on open ground"), Planned.bValid)) { AddInfo(Planned.Reason); return false; }
    // The dearest places: on top of the map's blockers, where many shifts are tried.
    double Worst = 0.0;
    int32 Tried = 0;
    for (const FMapObject& Object : Map->GetPlan().Objects)
    {
        if (!IsBlockingKind(Object.Kind) || Tried >= 60) { continue; }
        ++Tried;
        const double Before = FPlatformTime::Seconds();
        C->PreviewPlacement(Map->GroundPoint(Object.Position), 0.f);
        Worst = FMath::Max(Worst, 1000.0 * (FPlatformTime::Seconds() - Before));
    }
    AddInfo(FString::Printf(TEXT("dearest of %d blocked spots planned in %.2f ms"), Tried, Worst));
    TestTrue(FString::Printf(TEXT("no long stall (%.2f ms)"), Worst), Worst < 100.0);
    TestEqual(TEXT("seven groups ordered"), C->OrderMoveTo(Map->GroundPoint(FVector2D(Here) + FVector2D(2270.0, 0)), 0.f), 7);
    Sandbox.Tick(1500);
    int32 Placed = 0;
    for (int32 Group = 1; Group < 8; ++Group) { Placed += WorstMiss(C, Planned, Group) < 120.0 ? 1 : 0; }
    TestEqual(TEXT("all seven stand as previewed"), Placed, 7);
    return true;
}

#endif
