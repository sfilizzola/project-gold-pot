// Who orders reach, and what a click on the world means. The rest of the controller is in SandboxController.cpp.
#include "SandboxController.h"
#include "GeneratedMap.h"
#include "MapPath.h"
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
    constexpr double FacingDragCm = 100.0;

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
    if (CurrentStep != ESandboxStep::Match)
    {
        MenuBack();
        return;
    }
    if (CurrentStep != ESandboxStep::Match) { return; }
    if (bSelecting || bMiddleDown || bOrdering)
    {
        bSelecting = false;
        bOrdering = false;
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
    if (bTactical && !bUsingGamepad) { return DeprojectMousePositionToWorld(Start, Direction); }
    int32 Width = 0, Height = 0;
    if (bTactical) { GetViewportSize(Width, Height); }
    if (Width > 0 && Height > 0) { return DeprojectScreenPositionToWorld(0.5f * Width, PadAimHeight * Height, Start, Direction); }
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
            Member->ClearFacing();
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
    if (CurrentStep != ESandboxStep::Match || Aim.Kind == ESandboxAim::None) { return false; }
    if (GetRecipients().Num() == 0)
    {
        Notify(*SelectHint());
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
    if (Recipients.Num() == 0) { return SelectHint(); }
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
    if (CurrentStep == ESandboxStep::Builder)
    {
        BuilderClick();
        return;
    }
    if (CurrentStep != ESandboxStep::Match) { return; }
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


void ASandboxController::GatherPlacement(TArray<FPlacementGroup>& OutGroups, FPlacementWorld& OutWorld) const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (Map)
    {
        OutWorld.Paths = &Map->GetPathfinder();
        OutWorld.Plan = &Map->GetPlan();
    }
    else
    {
        // The map's paths know the enemy blocks; the flat arena has none.
        for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It)
        {
            const FVector At = It->GetActorLocation();
            OutWorld.Occupied.Emplace(At.X, At.Y, ASandboxEnemy::BlockSizeCm * 0.71f);
        }
    }
    const TArray<int32> Recipients = GetRecipients();
    for (int32 Group = 0; Group < GroupIds.Num(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const ASandboxDummy* Anchor = Members[0];
        if (Recipients.Contains(Group))
        {
            FPlacementGroup& Out = OutGroups.AddDefaulted_GetRef();
            Out.Group = Group;
            Out.Members = Members.Num();
            Out.BodyScale = Anchor->GetBodyScale();
            Out.RadiusCm = Anchor->GetCapsuleComponent()->GetScaledCapsuleRadius();
            Out.Anchor = FVector2D(Anchor->GetActorLocation());
            FVector2D Centre = FVector2D::ZeroVector;
            for (const ASandboxDummy* Member : Members) { Centre += FVector2D(Member->GetActorLocation()) / Members.Num(); }
            Out.Centre = Centre;
            Out.Yaw = Anchor->GetActorRotation().Yaw;
        }
        // Groups that stay where they are take room; the controlled group and groups on the move do not.
        else if (Group != GetActiveGroup() && !Anchor->HasMoveOrder())
        {
            for (const ASandboxDummy* Member : Members)
            {
                const FVector At = Member->GetActorLocation();
                OutWorld.Occupied.Emplace(At.X, At.Y, Member->GetCapsuleComponent()->GetScaledCapsuleRadius());
            }
        }
    }
}

FPlacement ASandboxController::PlanOrder(const FVector& Destination, TOptional<float> Yaw) const
{
    TArray<FPlacementGroup> Groups;
    FPlacementWorld World;
    GatherPlacement(Groups, World);
    return PlanPlacement(Groups, FVector2D(Destination), Yaw, World);
}

const FPlacement& ASandboxController::PreviewPlacement(const FVector& Destination, TOptional<float> Yaw)
{
    TArray<FPlacementGroup> Groups;
    FPlacementWorld World;
    GatherPlacement(Groups, World);
    // Rounded, so that a pointer at rest or a body shuffling in place does not plan again.
    const auto Mix = [](uint32& Key, double Value, double Step) { Key = HashCombineFast(Key, GetTypeHash(FMath::RoundToInt32(Value / Step))); };
    uint32 Key = World.Paths ? World.Paths->GetSerial() : 0;
    Mix(Key, Destination.X, 20.0);
    Mix(Key, Destination.Y, 20.0);
    Mix(Key, Yaw.IsSet() ? Yaw.GetValue() : 1000.0, 3.0);
    // A death takes a blocker off the map.
    int32 Enemies = 0;
    for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It) { Enemies += !It->IsDead(); }
    Mix(Key, Enemies, 1.0);
    for (const FPlacementGroup& Group : Groups)
    {
        Mix(Key, Group.Group * 100 + Group.Members, 1.0);
        Mix(Key, Group.Anchor.X, 100.0);
        Mix(Key, Group.Anchor.Y, 100.0);
        if (!Yaw.IsSet()) { Mix(Key, Group.Yaw, 15.0); }
    }
    for (const FVector& Other : World.Occupied)
    {
        Mix(Key, Other.X, 100.0);
        Mix(Key, Other.Y, 100.0);
    }
    if (!bHasPreview || Key != PreviewKey)
    {
        Preview = PlanPlacement(Groups, FVector2D(Destination), Yaw, World);
        PreviewKey = Key;
        bHasPreview = true;
        ++PlacementPlans;
    }
    return Preview;
}

int32 ASandboxController::OrderMoveTo(const FVector& Goal, TOptional<float> Yaw)
{
    // Orders go to a group's anchor; its members follow it in formation. Planned afresh: the preview may be stale.
    const FPlacement Planned = PlanOrder(Goal, Yaw);
    if (!Planned.bValid)
    {
        if (!Planned.Reason.IsEmpty()) { Notify(*Planned.Reason); }
        return 0;
    }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    for (const FPlacedGroup& Group : Planned.Groups)
    {
        const FVector At = Map ? Map->GroundPoint(Group.Anchor) : FVector(Group.Anchor, Goal.Z);
        for (ASandboxDummy* Member : GetGroupMembers(Group.Group))
        {
            Member->ClearFacing();
            Member->SetPriorityTarget(nullptr);
        }
        GetGroupAnchor(Group.Group)->SetMoveOrder(At, Group.Yaw);
    }
    return Planned.Groups.Num();
}

void ASandboxController::BeginOrder(const FSandboxAim& Aim)
{
    if (CurrentStep != ESandboxStep::Match || Aim.Kind == ESandboxAim::None) { return; }
    bOrdering = true;
    bPressedOnPad = bUsingGamepad;
    PressAim = Aim;
    DragYaw.Reset();
}

void ASandboxController::DragOrder(const FVector& Pointer)
{
    // Another device's pointer is somewhere else altogether.
    if (!IsPlacing() || bUsingGamepad != bPressedOnPad) { return; }
    const FVector2D Way = FVector2D(Pointer - PressAim.Point);
    // Short of this it was a click, which leaves the facing to the direction of travel. In the action view a far spot
    // moves a long way for a small turn of the mouse, so it takes more there.
    double Click = FacingDragCm;
    if (!bTactical && GetLocalPlayer() && PlayerCameraManager)
    {
        Click = FMath::Max(Click, 0.05 * FVector::Dist(PlayerCameraManager->GetCameraLocation(), PressAim.Point));
    }
    if (Way.Size() < Click) { DragYaw.Reset(); }
    else { DragYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))); }
}

bool ASandboxController::EndOrder()
{
    if (!bOrdering) { return false; }
    bOrdering = false;
    if (PressAim.Kind != ESandboxAim::Ground) { return OrderContext(PressAim); }
    if (GetRecipients().Num() == 0)
    {
        Notify(*SelectHint());
        return false;
    }
    return OrderMoveTo(PressAim.Point, DragYaw) > 0;
}

void ASandboxController::UpdateOrderPreview()
{
    // A button held on an enemy or a group previews no destination.
    if (CurrentStep != ESandboxStep::Match || GetRecipients().Num() == 0 || (bOrdering && !IsPlacing()))
    {
        bHasPreview = false;
        return;
    }
    FVector Start, Direction;
    // Without a player there is no pointer to follow.
    const bool bRay = GetLocalPlayer() && GetAimRay(Start, Direction);
    if (IsPlacing())
    {
        // The pointer on the level of the destination, whatever stands in the way.
        if (bRay && FMath::Abs(Direction.Z) > KINDA_SMALL_NUMBER)
        {
            const double Along = (PressAim.Point.Z - Start.Z) / Direction.Z;
            if (Along > 0.0) { DragOrder(Start + Direction * Along); }
        }
        PreviewPlacement(PressAim.Point, DragYaw);
        return;
    }
    const FSandboxAim Aim = bRay && !bSelecting ? ResolveAim(Start, Direction) : FSandboxAim();
    if (Aim.Kind == ESandboxAim::Ground) { PreviewPlacement(Aim.Point, TOptional<float>()); }
    else { bHasPreview = false; }
}

void ASandboxController::ContextPressed()
{
    FVector Start, Direction;
    if (CurrentStep != ESandboxStep::Match) { return; }
    // In tactical view, where the button went down; the cursor may have moved since.
    const bool bRay = bTactical && !bUsingGamepad ? DeprojectScreenPositionToWorld(RightPressedAt.X, RightPressedAt.Y, Start, Direction) : GetAimRay(Start, Direction);
    if (bRay) { BeginOrder(ResolveAim(Start, Direction)); }
}

void ASandboxController::ContextReleased()
{
    if (IsPlacing()) { UpdateOrderPreview(); }
    EndOrder();
}
