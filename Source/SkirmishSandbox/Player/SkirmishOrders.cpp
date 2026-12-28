// Who orders reach, and what a click on the world means. The rest of the controller is in SkirmishController.cpp.
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishController.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Characters/SkirmishCharacter.h"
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

    EGroupOrder OrderFor(EOrderVerb Verb)
    {
        switch (Verb)
        {
        case EOrderVerb::AttackMove: return EGroupOrder::AttackMove;
        case EOrderVerb::Defend: return EGroupOrder::Defend;
        case EOrderVerb::Scout: return EGroupOrder::Scout;
        default: return EGroupOrder::Move;
        }
    }

    // Only a smart order is about what stands there; for the other verbs it is just a place.
    bool IsPlace(ESkirmishAim Kind, EOrderVerb Verb)
    {
        return Kind == ESkirmishAim::Ground || (Verb != EOrderVerb::Smart && Kind != ESkirmishAim::None);
    }

    FString Labels(const ASkirmishController& Controller, const TArray<int32>& Groups)
    {
        FString Out;
        for (const int32 Group : Groups) { Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + Controller.GroupLabel(Group); }
        return Out;
    }

    TArray<int32> Holding(const ASkirmishController& Controller, const TArray<int32>& Groups)
    {
        return Groups.FilterByPredicate([&Controller](int32 Group) { return Controller.GetMatch()->GetCommands()->IsHoldingFire(Group); });
    }
}

TArray<int32> ASkirmishController::GetRecipients() const
{
    TArray<int32> Out;
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        if (IsInCommandGroup(Group) && Group != HandGroup() && GetGroupAnchor(Group)) { Out.Add(Group); }
    }
    return Out;
}

void ASkirmishController::ClickRecipient(int32 Group, bool bModify)
{
    if (Group == INDEX_NONE)
    {
        if (!bModify) { CommandMask = 0; }
        return;
    }
    if (Group == HandGroup() || Group == ShieldedGroup() || !GetGroupAnchor(Group) || Group >= 32) { return; }
    if (bModify) { ToggleCommandGroup(Group); }
    else { SetSelection(1u << Group); }
}

void ASkirmishController::BoxRecipients(TConstArrayView<int32> Groups, bool bModify)
{
    if (!bModify) { CommandMask = 0; }
    for (const int32 Group : Groups)
    {
        if (!IsInCommandGroup(Group)) { ToggleCommandGroup(Group); }
    }
}

TArray<int32> ASkirmishController::GroupsInBox(const FBox2D& Box, TFunctionRef<bool(const FVector&, FVector2D&)> ToScreen) const
{
    TArray<int32> Out;
    for (const ASkirmishCharacter* Who : Squad)
    {
        FVector2D Screen;
        const int32 Group = GroupIndexOf(Who);
        if (Group != INDEX_NONE && Group != HandGroup() && Group != ShieldedGroup() && ToScreen(Who->GetActorLocation(), Screen) && Box.IsInsideOrOn(Screen))
        {
            Out.AddUnique(Group);
        }
    }
    Out.Sort();
    return Out;
}

void ASkirmishController::CancelPressed()
{
    if (Gesture.IsSet())
    {
        DropArrangeGesture(true);
        bSelecting = false;
        bOrdering = false;
        return;
    }
    if (Flow->Step != ESkirmishStep::Match && !Flow->IsArranging())
    {
        MenuBack();
        return;
    }
    if (bSelecting || View->IsMiddleDown() || bOrdering)
    {
        bSelecting = false;
        bOrdering = false;
        View->DropMiddle();
        return;
    }
    if (CommandMask != 0) { CommandMask = 0; }
    else if (Flow->IsArranging()) { LeaveArranging(); }
    else { OpenMatchMenu(); }
}

bool ASkirmishController::HasSight(const ASkirmishCharacter& Enemy) const
{
    return Enemy.IsSeen();
}

bool ASkirmishController::TraceAim(const FVector& Start, const FVector& Direction, FHitResult& Hit) const
{
    const UWorld* World = GetWorld();
    if (!World) { return false; }
    // Bodies ignore this trace, friend and enemy alike; they are picked by the ray passing near them.
    return World->LineTraceSingleByChannel(Hit, Start, Start + Direction.GetSafeNormal() * AimRangeCm, ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(SkirmishAim), false));
}

FSkirmishAim ASkirmishController::ResolveAim(const FVector& Start, const FVector& Direction) const
{
    FSkirmishAim Aim;
    FHitResult Hit;
    const bool bHit = TraceAim(Start, Direction, Hit);
    const FVector Reach = bHit ? Hit.ImpactPoint : Start + Direction.GetSafeNormal() * AimRangeCm;
    // Friends, which the trace leaves out.

    double Nearest = TNumericLimits<double>::Max();
    const auto Under = [&Start, &Reach, &Nearest](const ASkirmishCharacter& Who)
    {
        const UCapsuleComponent* Capsule = Who.GetCapsuleComponent();
        const double Radius = Capsule->GetScaledCapsuleRadius();
        const FVector Spine(0.0, 0.0, FMath::Max(0.0, Capsule->GetScaledCapsuleHalfHeight() - Radius));
        const FVector At = Who.GetActorLocation();
        FVector OnRay, OnBody;
        FMath::SegmentDistToSegmentSafe(Start, Reach, At - Spine, At + Spine, OnRay, OnBody);
        const double Along = FVector::Dist(Start, OnRay);
        if (FVector::Dist(OnRay, OnBody) > Radius + AimSlackCm || Along >= Nearest) { return false; }
        // A body the eye is inside (the camera pushed into it) hides nothing behind it.
        if (FMath::PointDistToSegment(Start, At - Spine, At + Spine) > Radius) { Nearest = Along; }
        return true;
    };
    for (const ASkirmishCharacter* Who : Squad)
    {
        if (!IsValid(Who) || !Under(*Who)) { continue; }
        Aim.Kind = ESkirmishAim::Friendly;
        Aim.Group = GroupIndexOf(Who);
        Aim.Point = Who->GetActorLocation();
    }
    // An enemy nobody can see is not there, so that the cursor gives nothing away.
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsDead() || It->GetSide() == 0 || !HasSight(**It) || !Under(**It)) { continue; }
        Aim = FSkirmishAim();
        Aim.Kind = ESkirmishAim::Enemy;
        Aim.Enemy = *It;
        Aim.Point = It->GetActorLocation();
    }
    if (Aim.Kind != ESkirmishAim::None || !bHit) { return Aim; }

    // Walls and ceilings are not destinations, except on a generated map, where the order goes to the ground beside them.
    if (Hit.ImpactNormal.Z >= 0.7f || Cast<AGeneratedMap>(Hit.GetActor()))
    {
        Aim.Kind = ESkirmishAim::Ground;
        Aim.Point = Hit.ImpactPoint;
    }
    return Aim;
}

bool ASkirmishController::GetAimRay(FVector& Start, FVector& Direction) const
{
    if ((View->IsTacticalView() || Flow->IsArranging()) && !Gamepad->IsUsingGamepad()) { return DeprojectMousePositionToWorld(Start, Direction); }
    int32 Width = 0, Height = 0;
    if (View->IsTacticalView()) { GetViewportSize(Width, Height); }
    if (Width > 0 && Height > 0) { return DeprojectScreenPositionToWorld(0.5f * Width, Gamepad->GetPadAimHeight() * Height, Start, Direction); }
    FRotator Look;
    GetPlayerViewPoint(Start, Look);
    Direction = Look.Vector();
    return true;
}

TArray<int32> ASkirmishController::FollowersFor(int32 Leader) const
{
    return GetRecipients().FilterByPredicate([this, Leader](int32 Group) { return Commands->CanFollow(Group, Leader); });
}

int32 ASkirmishController::GetFollowLeader(int32 Group) const
{
    const FGroupOrder& Order = Commands->GetOrder(Group);
    return Order.Kind == EGroupOrder::Follow && Order.Leader != GetCommanderGroup() ? Order.Leader : INDEX_NONE;
}

bool ASkirmishController::OrderFollow(int32 Leader)
{
    if (!GetGroupAnchor(Leader)) { return false; }
    const TArray<int32> Followers = FollowersFor(Leader);
    if (Followers.Num() == 0)
    {
        Notify(TEXT("A group cannot follow itself or its own followers"));
        return false;
    }
    FGroupOrder Order;
    Order.Kind = EGroupOrder::Follow;
    Order.Leader = Leader;
    for (const int32 Group : Followers) { Commands->Issue(Group, Order); }
    return true;
}

void ASkirmishController::StopSelected()
{
    if (!Flow->IsOrdering()) { return; }
    const TArray<int32> Recipients = GetRecipients();
    if (Recipients.Num() == 0)
    {
        NotifySelectFirst();
        return;
    }
    for (const int32 Group : Recipients)
    {
        FGroupOrder Order;
        Order.Goal = GetGroupAnchor(Group)->GetActorLocation();
        Commands->Issue(Group, Order);
    }
    CommandMask = 0;
}

void ASkirmishController::FollowCommander()
{
    if (!Flow->IsOrdering()) { return; }
    const TArray<int32> Recipients = GetRecipients();
    if (Recipients.Num() == 0)
    {
        NotifySelectFirst();
        return;
    }
    FGroupOrder Order;
    Order.Kind = EGroupOrder::Follow;
    Order.Leader = GetCommanderGroup();
    if (Order.Leader == INDEX_NONE)
    {
        Notify(TEXT("No Commander to follow"));
        return;
    }
    bool bAny = false;
    // Refused for the Commander itself, which so keeps whatever it was doing.
    for (const int32 Group : Recipients) { bAny |= Commands->Issue(Group, Order); }
    if (bAny) { CommandMask = 0; }
    else { Notify(TEXT("The Commander cannot follow itself")); }
}

void ASkirmishController::ToggleHoldFire()
{
    if (!Flow->IsOrdering()) { return; }
    TArray<int32> Groups = GetRecipients();
    if (Groups.Num() == 0 && GetGroupAnchor(GetActiveGroup())) { Groups.Add(GetActiveGroup()); }
    if (Groups.Num() == 0) { return; }
    const bool bHold = Groups.ContainsByPredicate([this](int32 Group) { return !Commands->IsHoldingFire(Group); });
    for (const int32 Group : Groups) { Commands->SetHoldFire(Group, bHold); }
    Notify(*(Labels(*this, Groups) + (bHold ? TEXT(": holding fire") : TEXT(": free to fire"))));
    CommandMask = 0;
}

bool ASkirmishController::OrderPriorityAttack(ASkirmishCharacter* Enemy)
{
    if (!IsValid(Enemy) || Enemy->IsDead() || !HasSight(*Enemy))
    {
        Notify(TEXT("Target lost"));
        return false;
    }
    bool bAny = false;
    FGroupOrder Order;
    Order.Kind = EGroupOrder::AttackTarget;
    Order.Target = Enemy;
    const TArray<int32> Recipients = GetRecipients();
    const TArray<int32> Held = Holding(*this, Recipients);
    for (const int32 Group : Recipients) { bAny |= Commands->Issue(Group, Order); }
    if (!bAny) { Notify(TEXT("These groups cannot attack")); }
    NotifyReleased(Held);
    return bAny;
}

bool ASkirmishController::PickEnemy(const ASkirmishCharacter* Enemy)
{
    const int32 Group = GetActiveGroup();
    const int32 Target = IsValid(Enemy) && !Enemy->IsDead() ? EnemyCommands->GetRoster()->GroupIndexOf(Enemy) : INDEX_NONE;
    if (!GetGroupAnchor(Group) || Target == INDEX_NONE || !HasSight(*Enemy)) { return false; }
    Battle->Pick(Group, Target);
    Notify(*(Labels(*this, TArray<int32>{ Group }) + TEXT(": attacking that enemy")));
    return true;
}

bool ASkirmishController::OrderContext(const FSkirmishAim& Aim)
{
    if ((Flow->Step != ESkirmishStep::Match && !Flow->IsArranging()) || Aim.Kind == ESkirmishAim::None) { return false; }
    if (GetRecipients().Num() == 0)
    {
        // With nobody selected an enemy is for the group being controlled.
        if (Aim.Kind == ESkirmishAim::Enemy) { return PickEnemy(Aim.Enemy.Get()); }
        NotifySelectFirst();
        return false;
    }
    switch (Aim.Kind)
    {
    case ESkirmishAim::Friendly: return OrderFollow(Aim.Group);
    case ESkirmishAim::Enemy: return OrderPriorityAttack(Aim.Enemy.Get());
    default: return OrderMoveTo(Aim.Point) > 0;
    }
}

FString ASkirmishController::DescribeOrder(const FSkirmishAim& Aim, bool& bValid, EOrderVerb Verb) const
{
    bValid = false;
    const TArray<int32> Recipients = GetRecipients();
    if (Recipients.Num() == 0) { return Gamepad->SelectHint(); }
    switch (IsPlace(Aim.Kind, Verb) ? ESkirmishAim::Ground : Aim.Kind)
    {
    case ESkirmishAim::Ground:
    {
        bValid = true;
        const FString Who = Labels(*this, Recipients);
        switch (Verb)
        {
        case EOrderVerb::AttackMove: return FString::Printf(TEXT("Attack-move %s here"), *Who);
        case EOrderVerb::Defend: return FString::Printf(TEXT("%s defend here"), *Who);
        case EOrderVerb::Scout: return FString::Printf(TEXT("%s scout here"), *Who);
        default: return FString::Printf(TEXT("Move %s here"), *Who);
        }
    }
    case ESkirmishAim::Enemy:
        bValid = true;
        return FString::Printf(TEXT("%s attack this enemy"), *Labels(*this, Recipients));
    case ESkirmishAim::Friendly:
    {
        const TArray<int32> Followers = FollowersFor(Aim.Group);
        bValid = Followers.Num() > 0;
        const FString Leader = Aim.Group == UnnumberedGroup() ? FString(TEXT("the Commander")) : TEXT("group ") + GroupLabel(Aim.Group);
        return bValid ? FString::Printf(TEXT("%s follow %s"), *Labels(*this, Followers), *Leader)
            : FString::Printf(TEXT("X  Cannot follow %s"), *Leader);
    }
    default: return TEXT("X  No order here");
    }
}

FString ASkirmishController::OrderPrompt(bool& bValid) const
{
    bValid = false;
    if (GetRecipients().Num() == 0) { return FString(); }
    // A held button keeps what it went down on.
    const FSkirmishAim* Pressed = GetPressAim();
    FVector Start, Direction;
    if (!Pressed && !GetAimRay(Start, Direction)) { return FString(); }
    // While placing, or over ground where not everyone fits, say so instead.
    const FPlacement* Planned = GetPreview();
    if (Planned && !Planned->bValid) { return TEXT("X  ") + Planned->Reason; }
    const EOrderVerb Verb = Pressed ? PressVerb : EOrderVerb::Smart;
    if (IsPlacing())
    {
        static const TCHAR* Verbs[] = { TEXT("move"), TEXT("attack-move"), TEXT("defend"), TEXT("scout") };
        bValid = true;
        return FString::Printf(TEXT("Release to %s; drag to face"), Verbs[static_cast<int32>(Verb)]);
    }
    return DescribeOrder(Pressed ? *Pressed : ResolveAim(Start, Direction), bValid, Verb);
}

void ASkirmishController::SetSelection(uint32 Mask)
{
    CommandMask = Mask;
    if (Mask != 0 && bNoticeAsksToSelect) { NoticeUntil = 0.0; }   // done as it asked
}

void ASkirmishController::NotifySelectFirst()
{
    Notify(*Gamepad->SelectHint());
    bNoticeAsksToSelect = true;
}

void ASkirmishController::Notify(const TCHAR* Text)
{
    Notice = Text;
    bNoticeAsksToSelect = false;
    NoticeUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + NoticeSeconds : 0.0;
}

void ASkirmishController::NotifyReleased(const TArray<int32>& Held)
{
    const TArray<int32> Released = Held.FilterByPredicate([this](int32 Group) { return !Commands->IsHoldingFire(Group); });
    if (Released.Num() > 0) { Notify(*(Labels(*this, Released) + TEXT(": attacking, hold fire off"))); }
}

FString ASkirmishController::GetNotice() const
{
    return GetWorld() && GetWorld()->GetTimeSeconds() < NoticeUntil ? Notice : FString();
}

bool ASkirmishController::GetSelectionBox(FBox2D& OutBox) const
{
    FVector2D Now;
    return GetMousePosition(Now.X, Now.Y) && BoxTo(Now, OutBox);
}

bool ASkirmishController::BoxTo(const FVector2D& End, FBox2D& OutBox) const
{
    if (!bSelecting || FVector2D::Distance(End, SelectStart) < ClickSlackPixels) { return false; }
    OutBox = FBox2D(FVector2D::Min(SelectStart, End), FVector2D::Max(SelectStart, End));
    return true;
}

void ASkirmishController::SelectPressed()
{
    if (Flow->IsArranging())
    {
        FVector Point;
        if (ArrangePoint(LeftPressedAt, Point)) { ArrangePress(false, Point); }
        return;
    }
    if (!Flow->IsPlaying()) { return; }
    // In the action view the click is on whatever the crosshair is on.
    if (!View->IsTacticalView())
    {
        FVector Start, Direction;
        if (!GetAimRay(Start, Direction)) { return; }
        const FSkirmishAim Aim = ResolveAim(Start, Direction);
        if (Aim.Kind == ESkirmishAim::Enemy) { PickEnemy(Aim.Enemy.Get()); }
        return;
    }
    bSelecting = true;
    SelectStart = LeftPressedAt;
}

void ASkirmishController::SelectReleased()
{
    if (Flow->IsArranging() && Gesture.IsSet())
    {
        if (!Gesture->bRight) { ArrangeReleaseAt(LeftReleasedAt); }
        return;
    }
    FinishSelection();
}

void ASkirmishController::FinishSelection()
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
    const FSkirmishAim Aim = ResolveAim(Start, Direction);
    if (Aim.Kind == ESkirmishAim::Enemy)
    {
        PickEnemy(Aim.Enemy.Get());
        return;
    }
    ClickRecipient(Aim.Kind == ESkirmishAim::Friendly ? Aim.Group : INDEX_NONE, bShift);
}


void ASkirmishController::GatherPlacement(TArray<FPlacementGroup>& OutGroups, FPlacementWorld& OutWorld) const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (Map)
    {
        OutWorld.Paths = &Map->GetPathfinder();
        OutWorld.Plan = &Map->GetPlan();
    }
    // Enemy bodies take room like anyone standing.
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsDead() || It->GetSide() == 0 || !It->IsSeen()) { continue; }
        const FVector At = It->GetActorLocation();
        OutWorld.Occupied.Emplace(At.X, At.Y, It->GetCapsuleComponent()->GetScaledCapsuleRadius());
    }
    const TArray<int32> Recipients = GetRecipients();
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        const TArray<ASkirmishCharacter*> Members = GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const ASkirmishCharacter* Anchor = Members[0];
        if (Recipients.Contains(Group))
        {
            FPlacementGroup& Out = OutGroups.AddDefaulted_GetRef();
            Out.Group = Group;
            Out.Number = NumberForGroup(Group);
            Out.Members = Members.Num();
            Out.BodyScale = Anchor->GetBodyScale();
            Out.RadiusCm = Anchor->GetCapsuleComponent()->GetScaledCapsuleRadius();
            Out.Anchor = FVector2D(Anchor->GetActorLocation());
            FVector2D Centre = FVector2D::ZeroVector;
            for (const ASkirmishCharacter* Member : Members) { Centre += FVector2D(Member->GetActorLocation()) / Members.Num(); }
            Out.Centre = Centre;
            Out.Yaw = Anchor->GetActorRotation().Yaw;
        }
        // Groups that stay where they are take room; the controlled group and groups on the move do not.
        else if (Group != HandGroup() && !Anchor->GetMover()->HasMoveOrder()
            && (Flow->IsArranging() || Commands->GetOrder(Group).Kind != EGroupOrder::AttackMove))
        {
            // While arranging, a Group with an order elsewhere takes its room there, not where it stands.
            const FGroupOrder& Held = Commands->GetOrder(Group);
            const FVector Away = Flow->IsArranging() && Held.Kind != EGroupOrder::Follow && Held.Kind != EGroupOrder::AttackTarget
                ? Held.Goal - Anchor->GetActorLocation() : FVector::ZeroVector;
            for (const ASkirmishCharacter* Member : Members)
            {
                const FVector At = Member->GetActorLocation() + Away;
                OutWorld.Occupied.Emplace(At.X, At.Y, Member->GetCapsuleComponent()->GetScaledCapsuleRadius());
            }
        }
    }
}

FPlacement ASkirmishController::PlanOrder(const FVector& Destination, TOptional<float> Yaw) const
{
    TArray<FPlacementGroup> Groups;
    FPlacementWorld World;
    GatherPlacement(Groups, World);
    return PlanPlacement(Groups, FVector2D(Destination), Yaw, World);
}

const FPlacement& ASkirmishController::PreviewPlacement(const FVector& Destination, TOptional<float> Yaw)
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

int32 ASkirmishController::OrderMoveTo(const FVector& Goal, TOptional<float> Yaw, EGroupOrder Kind)
{
    if (GetRecipients().Num() == 0)
    {
        NotifySelectFirst();
        return 0;
    }
    // Orders go to a group's anchor; its members follow it in formation. Planned afresh: the preview may be stale.
    const FPlacement Planned = PlanOrder(Goal, Yaw);
    if (!Planned.bValid)
    {
        if (!Planned.Reason.IsEmpty()) { Notify(*Planned.Reason); }
        return 0;
    }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const TArray<int32> Held = Holding(*this, GetRecipients());
    for (const FPlacedGroup& Group : Planned.Groups)
    {
        FGroupOrder Order;
        Order.Kind = Kind;
        Order.Goal = Map ? Map->GroundPoint(Group.Anchor) : FVector(Group.Anchor, Goal.Z);
        Order.Yaw = Group.Yaw;
        Commands->Issue(Group.Group, Order);
    }
    NotifyReleased(Held);
    return Planned.Groups.Num();
}

void ASkirmishController::BeginOrder(const FSkirmishAim& Aim, EOrderVerb Verb)
{
    if (!Flow->IsOrdering() || Aim.Kind == ESkirmishAim::None || bOrdering) { return; }
    bOrdering = true;
    bPressedOnPad = Gamepad->IsUsingGamepad();
    PressAim = Aim;
    PressVerb = Verb;
    DragYaw.Reset();
    DragFrom.Reset();
    if (Aim.Kind == ESkirmishAim::Ground) { DragFrom = Aim.Point; }
    else if (IsPlace(Aim.Kind, Verb))
    {
        // The ground where it stands; the placement moves the groups beside it. The pointer is on the body, not there,
        // so a drag is measured from wherever the pointer first meets the ground.
        PressAim = FSkirmishAim();
        PressAim.Kind = ESkirmishAim::Ground;
        PressAim.Point = Aim.Point;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(SkirmishOrderGround), false, Aim.Enemy.Get());
        for (const ASkirmishCharacter* Who : Squad) { Params.AddIgnoredActor(Who); }
        FHitResult Hit;
        if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, Aim.Point, Aim.Point - FVector(0.0, 0.0, 2000.0), ECC_Visibility, Params))
        {
            PressAim.Point = Hit.ImpactPoint;
        }
    }
}

void ASkirmishController::DragOrder(const FVector& Pointer)
{
    // Another device's pointer is somewhere else altogether.
    if (!IsPlacing() || Gamepad->IsUsingGamepad() != bPressedOnPad) { return; }
    if (!DragFrom.IsSet())
    {
        DragFrom = Pointer;
        return;
    }
    const FVector2D Way = FVector2D(Pointer - DragFrom.GetValue());
    // Short of this it was a click, which leaves the facing to the direction of travel. In the action view a far spot
    // moves a long way for a small turn of the mouse, so it takes more there.
    double Click = FacingDragCm;
    if (!View->IsTacticalView() && !Flow->IsArranging() && GetLocalPlayer() && PlayerCameraManager)
    {
        Click = FMath::Max(Click, 0.05 * FVector::Dist(PlayerCameraManager->GetCameraLocation(), PressAim.Point));
    }
    if (Way.Size() < Click) { DragYaw.Reset(); }
    else { DragYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))); }
}

bool ASkirmishController::EndOrder()
{
    if (!bOrdering) { return false; }
    bOrdering = false;
    const bool bGiven = PressAim.Kind == ESkirmishAim::Ground
        ? OrderMoveTo(PressAim.Point, DragYaw, OrderFor(PressVerb)) > 0 : OrderContext(PressAim);
    // A refused order keeps the selection, so that it can be tried again.
    if (bGiven) { CommandMask = 0; }
    return bGiven;
}

void ASkirmishController::UpdateOrderPreview()
{
    // A button held on an enemy or a group previews no destination.
    if (!Flow->IsOrdering() || GetRecipients().Num() == 0 || (bOrdering && !IsPlacing()))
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
    const FSkirmishAim Aim = bRay && !bSelecting ? ResolveAim(Start, Direction) : FSkirmishAim();
    if (Aim.Kind == ESkirmishAim::Ground) { PreviewPlacement(Aim.Point, TOptional<float>()); }
    else { bHasPreview = false; }
}

void ASkirmishController::PressOrder(FKey Key, EOrderVerb Verb)
{
    FVector Start, Direction;
    if (Flow->IsArranging() && Key == EKeys::RightMouseButton)
    {
        FVector Point;
        if (ArrangePoint(RightPressedAt, Point)) { ArrangePress(true, Point); }
        return;
    }
    if (!Flow->IsOrdering() || bOrdering || Gesture.IsSet()) { return; }
    // A click in tactical view aims where the button went down; the cursor may have moved since.
    const bool bClick = Key == EKeys::RightMouseButton && View->IsTacticalView() && !Gamepad->IsUsingGamepad();
    const bool bRay = bClick ? DeprojectScreenPositionToWorld(RightPressedAt.X, RightPressedAt.Y, Start, Direction) : GetAimRay(Start, Direction);
    if (bRay) { BeginOrder(ResolveAim(Start, Direction), Verb); }
    if (bOrdering) { HeldOrderKey = Key; }
}

void ASkirmishController::ReleaseOrder(FKey Key)
{
    if (Flow->IsArranging() && Key == EKeys::RightMouseButton && Gesture.IsSet())
    {
        FVector2D Mouse = RightPressedAt;
        GetMousePosition(Mouse.X, Mouse.Y);
        if (Gesture->bRight) { ArrangeReleaseAt(Mouse); }
        return;
    }
    if (Key != HeldOrderKey) { return; }
    HeldOrderKey = FKey();
    if (IsPlacing()) { UpdateOrderPreview(); }
    EndOrder();
}
