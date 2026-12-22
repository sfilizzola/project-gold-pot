// Who orders reach, and what a click on the world means. The rest of the controller is in SandboxController.cpp.
#include "SandboxController.h"
#include "GeneratedMap.h"
#include "SandboxDummy.h"
#include "SandboxEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    constexpr double AimRangeCm = 50000.0;
    // Bodies are small from the tactical camera; the ray may miss by this much.
    constexpr double AimSlackCm = 20.0;
    // A press that moves less than this is a click, not a box.
    constexpr double ClickSlackPixels = 8.0;
    constexpr double NoticeSeconds = 2.5;
    const TCHAR* const SelectHint = TEXT("Select groups first: Shift+1-8 or R");

    FString Numbers(const TArray<int32>& Groups)
    {
        FString Out;
        for (const int32 Group : Groups) { Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + FString::FromInt(Group + 1); }
        return Out;
    }
}

TArray<int32> ASandboxController::GetRecipients() const
{
    TArray<int32> Out;
    for (int32 Group = 0; Group < GroupIds.Num(); ++Group)
    {
        if (IsInCommandGroup(Group) && Group != GetActiveGroup() && GetGroupAnchor(Group)) { Out.Add(Group); }
    }
    return Out;
}

void ASandboxController::ClickRecipient(int32 Group, bool bModify)
{
    if (Group == INDEX_NONE)
    {
        if (!bModify) { CommandMask = 0; }
        return;
    }
    if (Group == GetActiveGroup() || !GetGroupAnchor(Group) || Group >= 32) { return; }
    if (bModify) { ToggleCommandGroup(Group); }
    else { CommandMask = 1u << Group; }
}

void ASandboxController::BoxRecipients(TConstArrayView<int32> Groups, bool bModify)
{
    if (!bModify) { CommandMask = 0; }
    for (const int32 Group : Groups)
    {
        if (!IsInCommandGroup(Group)) { ToggleCommandGroup(Group); }
    }
}

TArray<int32> ASandboxController::GroupsInBox(const FBox2D& Box, TFunctionRef<bool(const FVector&, FVector2D&)> ToScreen) const
{
    TArray<int32> Out;
    for (const ASandboxDummy* Dummy : Squad)
    {
        FVector2D Screen;
        const int32 Group = GroupIndexOf(Dummy);
        if (Group != INDEX_NONE && Group != GetActiveGroup() && ToScreen(Dummy->GetActorLocation(), Screen) && Box.IsInsideOrOn(Screen))
        {
            Out.AddUnique(Group);
        }
    }
    Out.Sort();
    return Out;
}

void ASandboxController::CancelPressed()
{
    if (bInBuilder) { return; }
    if (bSelecting || bMiddleDown)
    {
        bSelecting = false;
        bMiddleDown = false;
        return;
    }
    CommandMask = 0;
}

bool ASandboxController::HasSight(const ASandboxEnemy& Enemy) const
{
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy) && Dummy->CanSee(&Enemy)) { return true; }
    }
    return false;
}

FSandboxAim ASandboxController::ResolveAim(const FVector& Start, const FVector& Direction) const
{
    FSandboxAim Aim;
    UWorld* World = GetWorld();
    if (!World) { return Aim; }
    const FVector End = Start + Direction.GetSafeNormal() * AimRangeCm;
    // Friends are tested by hand below. An enemy nobody can see is not there, so that the cursor gives nothing away.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SandboxAim), false);
    for (const ASandboxDummy* Dummy : Squad) { Params.AddIgnoredActor(Dummy); }
    FHitResult Hit;
    bool bHit = false;
    for (;;)
    {
        bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
        const ASandboxEnemy* Enemy = bHit ? Cast<ASandboxEnemy>(Hit.GetActor()) : nullptr;
        if (!Enemy || (!Enemy->IsDead() && HasSight(*Enemy))) { break; }
        Params.AddIgnoredActor(Enemy);
    }
    const FVector Reach = bHit ? Hit.ImpactPoint : End;

    double Nearest = TNumericLimits<double>::Max();
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (!IsValid(Dummy)) { continue; }
        const UCapsuleComponent* Capsule = Dummy->GetCapsuleComponent();
        const double Radius = Capsule->GetScaledCapsuleRadius();
        const FVector Spine(0.0, 0.0, FMath::Max(0.0, Capsule->GetScaledCapsuleHalfHeight() - Radius));
        const FVector At = Dummy->GetActorLocation();
        FVector OnRay, OnBody;
        FMath::SegmentDistToSegmentSafe(Start, Reach, At - Spine, At + Spine, OnRay, OnBody);
        const double Along = FVector::Dist(Start, OnRay);
        if (FVector::Dist(OnRay, OnBody) <= Radius + AimSlackCm && Along < Nearest)
        {
            Nearest = Along;
            Aim.Kind = ESandboxAim::Friendly;
            Aim.Group = GroupIndexOf(Dummy);
            Aim.Point = At;
        }
    }
    if (Aim.Kind == ESandboxAim::Friendly || !bHit) { return Aim; }

    if (ASandboxEnemy* Enemy = Cast<ASandboxEnemy>(Hit.GetActor()))
    {
        Aim.Kind = ESandboxAim::Enemy;
        Aim.Enemy = Enemy;
        Aim.Point = Enemy->GetActorLocation();
        return Aim;
    }
    // Walls and ceilings are not destinations, except on a generated map, where the order goes to the ground beside them.
    if (Hit.ImpactNormal.Z >= 0.7f || Cast<AGeneratedMap>(Hit.GetActor()))
    {
        Aim.Kind = ESandboxAim::Ground;
        Aim.Point = Hit.ImpactPoint;
    }
    return Aim;
}

bool ASandboxController::GetAimRay(FVector& Start, FVector& Direction) const
{
    if (bTactical) { return DeprojectMousePositionToWorld(Start, Direction); }
    FRotator Look;
    GetPlayerViewPoint(Start, Look);
    Direction = Look.Vector();
    return true;
}

TArray<int32> ASandboxController::FollowersFor(int32 Leader) const
{
    TArray<int32> Out;
    for (const int32 Group : GetRecipients())
    {
        // Walk the leader's chain of named leaders: reaching this group would close a ring.
        bool bCycle = false;
        for (int32 Link = Leader, Steps = 0; Link != INDEX_NONE && Steps <= GroupIds.Num(); Link = GetFollowLeader(Link), ++Steps)
        {
            bCycle |= Link == Group;
        }
        if (!bCycle) { Out.Add(Group); }
    }
    return Out;
}

bool ASandboxController::OrderFollow(int32 Leader)
{
    if (!GetGroupAnchor(Leader)) { return false; }
    const TArray<int32> Followers = FollowersFor(Leader);
    if (Followers.Num() == 0)
    {
        Notify(TEXT("A group cannot follow itself or its own followers"));
        return false;
    }
    for (const int32 Group : Followers)
    {
        for (ASandboxDummy* Member : GetGroupMembers(Group))
        {
            Member->ClearMoveOrder();
            Member->SetStance(EDummyStance::Follow);
        }
        FollowLeaders[Group] = Leader;
    }
    UpdateFollow();
    return true;
}

bool ASandboxController::OrderPriorityAttack(ASandboxEnemy* Enemy)
{
    if (!IsValid(Enemy) || Enemy->IsDead() || !HasSight(*Enemy))
    {
        Notify(TEXT("Target lost"));
        return false;
    }
    bool bAny = false;
    for (const int32 Group : GetRecipients())
    {
        const ASandboxDummy* Anchor = GetGroupAnchor(Group);
        if (!Anchor->CanAttack()) { continue; }
        for (ASandboxDummy* Member : GetGroupMembers(Group)) { Member->SetPriorityTarget(Enemy); }
        bAny = true;
    }
    if (!bAny) { Notify(TEXT("These groups cannot attack")); }
    return bAny;
}

bool ASandboxController::OrderContext(const FSandboxAim& Aim)
{
    if (bInBuilder || Aim.Kind == ESandboxAim::None) { return false; }
    if (GetRecipients().Num() == 0)
    {
        Notify(SelectHint);
        return false;
    }
    switch (Aim.Kind)
    {
    case ESandboxAim::Friendly: return OrderFollow(Aim.Group);
    case ESandboxAim::Enemy: return OrderPriorityAttack(Aim.Enemy.Get());
    default: return OrderMoveTo(Aim.Point) > 0;
    }
}

FString ASandboxController::DescribeOrder(const FSandboxAim& Aim, bool& bValid) const
{
    bValid = false;
    const TArray<int32> Recipients = GetRecipients();
    if (Recipients.Num() == 0) { return SelectHint; }
    switch (Aim.Kind)
    {
    case ESandboxAim::Ground:
        bValid = true;
        return FString::Printf(TEXT("Move %s here"), *Numbers(Recipients));
    case ESandboxAim::Enemy:
        bValid = true;
        return FString::Printf(TEXT("%s attack this enemy"), *Numbers(Recipients));
    case ESandboxAim::Friendly:
    {
        const TArray<int32> Followers = FollowersFor(Aim.Group);
        bValid = Followers.Num() > 0;
        return bValid ? FString::Printf(TEXT("%s follow group %d"), *Numbers(Followers), Aim.Group + 1)
            : FString::Printf(TEXT("X  Cannot follow group %d"), Aim.Group + 1);
    }
    default: return TEXT("X  No order here");
    }
}

void ASandboxController::Notify(const TCHAR* Text)
{
    Notice = Text;
    NoticeUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + NoticeSeconds : 0.0;
}

FString ASandboxController::GetNotice() const
{
    return GetWorld() && GetWorld()->GetTimeSeconds() < NoticeUntil ? Notice : FString();
}

bool ASandboxController::GetSelectionBox(FBox2D& OutBox) const
{
    FVector2D Now;
    return GetMousePosition(Now.X, Now.Y) && BoxTo(Now, OutBox);
}

bool ASandboxController::BoxTo(const FVector2D& End, FBox2D& OutBox) const
{
    if (!bSelecting || FVector2D::Distance(End, SelectStart) < ClickSlackPixels) { return false; }
    OutBox = FBox2D(FVector2D::Min(SelectStart, End), FVector2D::Max(SelectStart, End));
    return true;
}

void ASandboxController::SelectPressed()
{
    if (bInBuilder)
    {
        BuilderClick();
        return;
    }
    // In action view the left button is left free.
    if (bTactical)
    {
        bSelecting = true;
        SelectStart = LeftPressedAt;
    }
}

void ASandboxController::SelectReleased()
{
    if (!bSelecting) { return; }
    FBox2D Box;
    const bool bBox = BoxTo(LeftReleasedAt, Box);
    bSelecting = false;
    const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
    if (bBox)
    {
        BoxRecipients(GroupsInBox(Box, [this](const FVector& World, FVector2D& Screen) { return ProjectWorldLocationToScreen(World, Screen); }), bShift);
        return;
    }
    FVector Start, Direction;
    if (!DeprojectScreenPositionToWorld(LeftReleasedAt.X, LeftReleasedAt.Y, Start, Direction)) { return; }
    const FSandboxAim Aim = ResolveAim(Start, Direction);
    ClickRecipient(Aim.Kind == ESandboxAim::Friendly ? Aim.Group : INDEX_NONE, bShift);
}

void ASandboxController::ContextPressed()
{
    FVector Start, Direction;
    if (!bInBuilder && GetAimRay(Start, Direction)) { OrderContext(ResolveAim(Start, Direction)); }
}
