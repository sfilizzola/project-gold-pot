#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishGivenOrdersComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishViewComponent.h"

namespace
{
    constexpr double AimRangeCm = 50000.0;
    // Bodies are small from the tactical camera; the ray may miss by this much.
    constexpr double AimSlackCm = 20.0;
    // A press that moves less than this is a click, not a box.
    constexpr double ClickSlackPixels = 8.0;
    constexpr double FacingDragCm = 100.0;

    EGroupOrder OrderFor(EOrderVerb Verb)
    {
        switch (Verb)
        {
        case EOrderVerb::AttackMove: return EGroupOrder::AttackMove;
        case EOrderVerb::Scout: return EGroupOrder::Scout;
        default: return EGroupOrder::Move;
        }
    }

    // Only a smart order, or an attack-move at an enemy, is about what stands there; otherwise it is just a place.
    bool IsPlace(ESkirmishAim Kind, EOrderVerb Verb)
    {
        if (Kind == ESkirmishAim::Enemy && Verb == EOrderVerb::AttackMove) { return false; }
        return Kind == ESkirmishAim::Ground || (Verb != EOrderVerb::Smart && Kind != ESkirmishAim::None);
    }

    TArray<int32> Holding(const UGroupCommandComponent& Commands, const TArray<int32>& Groups)
    {
        return Groups.FilterByPredicate([&Commands](int32 Group) { return Commands.IsHoldingFire(Group); });
    }
}

APlayerController& USkirmishOrderInputComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }
USkirmishArrangeComponent& USkirmishOrderInputComponent::Arranger() const { return *GetOwner()->FindComponentByClass<USkirmishArrangeComponent>(); }
USkirmishFlowComponent& USkirmishOrderInputComponent::Flow() const { return *GetOwner()->FindComponentByClass<USkirmishFlowComponent>(); }
USkirmishGamepadComponent& USkirmishOrderInputComponent::Gamepad() const { return *GetOwner()->FindComponentByClass<USkirmishGamepadComponent>(); }
USkirmishMatchComponent& USkirmishOrderInputComponent::Match() const { return *USkirmishMatchComponent::Find(GetWorld()); }
USkirmishNoticeComponent& USkirmishOrderInputComponent::Notices() const { return *GetOwner()->FindComponentByClass<USkirmishNoticeComponent>(); }
USkirmishSelectionComponent& USkirmishOrderInputComponent::Selection() const { return *GetOwner()->FindComponentByClass<USkirmishSelectionComponent>(); }
USkirmishViewComponent& USkirmishOrderInputComponent::View() const { return *GetOwner()->FindComponentByClass<USkirmishViewComponent>(); }

bool USkirmishOrderInputComponent::HasSight(const ASkirmishCharacter& Enemy) const
{
    return Enemy.IsSeen();
}

bool USkirmishOrderInputComponent::TraceAim(const FVector& Start, const FVector& Direction, FHitResult& Hit) const
{
    const UWorld* World = GetWorld();
    if (!World) { return false; }
    // Bodies ignore this trace, friend and enemy alike; they are picked by the ray passing near them.
    return World->LineTraceSingleByChannel(Hit, Start, Start + Direction.GetSafeNormal() * AimRangeCm, ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(SkirmishAim), false));
}

FSkirmishAim USkirmishOrderInputComponent::ResolveAim(const FVector& Start, const FVector& Direction) const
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
    for (const ASkirmishCharacter* Who : Selection().GetSquad())
    {
        if (!IsValid(Who) || !Under(*Who)) { continue; }
        Aim.Kind = ESkirmishAim::Friendly;
        Aim.Group = Selection().GroupIndexOf(Who);
        Aim.Point = Who->GetActorLocation();
    }
    // An enemy nobody can see is not there, so that the cursor gives nothing away.
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsDead() || It->GetSide() == Match().GetLocalSide() || !HasSight(**It) || !Under(**It)) { continue; }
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

bool USkirmishOrderInputComponent::GetAimRay(FVector& Start, FVector& Direction) const
{
    if ((View().IsTacticalView() || Flow().IsArranging()) && !Gamepad().IsUsingGamepad()) { return PC().DeprojectMousePositionToWorld(Start, Direction); }
    int32 Width = 0, Height = 0;
    if (View().IsTacticalView()) { PC().GetViewportSize(Width, Height); }
    if (Width > 0 && Height > 0) { return PC().DeprojectScreenPositionToWorld(0.5f * Width, Gamepad().GetPadAimHeight() * Height, Start, Direction); }
    FRotator Look;
    PC().GetPlayerViewPoint(Start, Look);
    Direction = Look.Vector();
    return true;
}

TArray<int32> USkirmishOrderInputComponent::EffectiveRecipients() const
{
    TArray<int32> Out = Selection().GetRecipients();
    const int32 Mine = Selection().GetActiveGroup();
    if (Out.Num() == 0 && !Flow().IsArranging() && Selection().GetGroupAnchor(Mine)) { Out.Add(Mine); }
    return Out;
}

TArray<int32> USkirmishOrderInputComponent::FollowersFor(int32 Leader) const
{
    return EffectiveRecipients().FilterByPredicate([this, Leader](int32 Group) { return Match().GetCommands()->CanFollow(Group, Leader); });
}

int32 USkirmishOrderInputComponent::GetFollowLeader(int32 Group) const
{
    const FGroupOrder& Order = Match().GetCommands()->GetOrder(Group);
    return Order.Kind == EGroupOrder::Follow && Order.Leader != Selection().GetCommanderGroup() ? Order.Leader : INDEX_NONE;
}

bool USkirmishOrderInputComponent::OrderFollow(int32 Leader)
{
    if (!Selection().GetGroupAnchor(Leader)) { return false; }
    const TArray<int32> Followers = FollowersFor(Leader);
    if (Followers.Num() == 0)
    {
        Notices().Notify(TEXT("A group cannot follow itself or its own followers"));
        return false;
    }
    FGroupOrder Order;
    Order.Kind = EGroupOrder::Follow;
    Order.Leader = Leader;
    for (const int32 Group : Followers) { IssueNonPlacement(Group, Order); }
    return true;
}

void USkirmishOrderInputComponent::StopSelected()
{
    if (!Flow().IsOrdering() || bOrdering) { return; }
    Disarm();
    const TArray<int32> Recipients = EffectiveRecipients();
    if (Recipients.Num() == 0)
    {
        Notices().NotifySelectFirst();
        return;
    }
    // A unit the sandbox has let go of is nobody's to take in hand: it defends like a recipient.
    if (Selection().GetRecipients().Num() == 0 && !Selection().IsControlReleased())
    {
        Match().GetSideCommands(Match().GetLocalSide())->TakeControlledInHand();
        GetOwner()->FindComponentByClass<USkirmishGivenOrdersComponent>()->Left(Recipients[0]);
        return;
    }
    for (const int32 Group : Recipients)
    {
        FGroupOrder Order;
        Order.Goal = Selection().GetGroupAnchor(Group)->GetActorLocation();
        IssueNonPlacement(Group, Order);
    }
    Selection().OnOrderIssued();
}

void USkirmishOrderInputComponent::ChargeSelected()
{
    if (!Flow().IsOrdering() || bOrdering) { return; }
    Disarm();
    const TArray<int32> Recipients = EffectiveRecipients();
    if (Recipients.Num() == 0)
    {
        Notices().NotifySelectFirst();
        return;
    }
    FGroupOrder Order;
    Order.Kind = EGroupOrder::Charge;
    const TArray<int32> Held = Holding(*Match().GetCommands(), Recipients);
    bool bAny = false;
    for (const int32 Group : Recipients) { bAny |= IssueNonPlacement(Group, Order); }
    Notices().NotifyReleased(Held);
    if (!bAny) { return; }
    bool bSeesOne = false;
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It && !bSeesOne; ++It)
    {
        bSeesOne = !It->IsDead() && It->GetSide() != Match().GetLocalSide() && It->IsSeen();
    }
    // Arranging, nobody is in sight yet: nothing to say.
    if (!bSeesOne && !Flow().IsArranging()) { Notices().Notify(*(Selection().GroupLabels(Recipients) + TEXT(": no enemy in sight"))); }
    Selection().OnOrderIssued();
}

void USkirmishOrderInputComponent::FollowCommander()
{
    if (!Flow().IsOrdering() || bOrdering) { return; }
    Disarm();
    const TArray<int32> Recipients = EffectiveRecipients();
    if (Recipients.Num() == 0)
    {
        Notices().NotifySelectFirst();
        return;
    }
    FGroupOrder Order;
    Order.Kind = EGroupOrder::Follow;
    Order.Leader = Selection().GetCommanderGroup();
    if (Order.Leader == INDEX_NONE)
    {
        Notices().Notify(TEXT("No Commander to follow"));
        return;
    }
    bool bAny = false;
    // Refused for the Commander itself, which so keeps whatever it was doing.
    for (const int32 Group : Recipients) { bAny |= IssueNonPlacement(Group, Order); }
    if (bAny) { Selection().OnOrderIssued(); }
    else { Notices().Notify(TEXT("The Commander cannot follow itself")); }
}

void USkirmishOrderInputComponent::ToggleHoldFire()
{
    if (!Flow().IsOrdering() || bOrdering) { return; }
    Disarm();
    TArray<int32> Groups = Selection().GetRecipients();
    if (Groups.Num() == 0 && Selection().GetGroupAnchor(Selection().GetActiveGroup())) { Groups.Add(Selection().GetActiveGroup()); }
    if (Groups.Num() == 0) { return; }
    const bool bHold = Groups.ContainsByPredicate([this](int32 Group) { return !Match().GetCommands()->IsHoldingFire(Group); });
    for (const int32 Group : Groups) { Match().GetSideCommands(Match().GetLocalSide())->SetHoldFire(Group, bHold); }
    Notices().Notify(*(Selection().GroupLabels(Groups) + (bHold ? TEXT(": holding fire") : TEXT(": free to fire"))));
}

bool USkirmishOrderInputComponent::OrderPriorityAttack(ASkirmishCharacter* Enemy)
{
    if (!IsValid(Enemy) || Enemy->IsDead() || !HasSight(*Enemy))
    {
        Notices().Notify(TEXT("Target lost"));
        return false;
    }
    bool bAny = false;
    FGroupOrder Order;
    Order.Kind = EGroupOrder::AttackTarget;
    Order.Target = Enemy;
    const TArray<int32> Recipients = EffectiveRecipients();
    const TArray<int32> Held = Holding(*Match().GetCommands(), Recipients);
    for (const int32 Group : Recipients) { bAny |= IssueNonPlacement(Group, Order); }
    if (!bAny) { Notices().Notify(TEXT("These groups cannot attack")); }
    Notices().NotifyReleased(Held);
    return bAny;
}

bool USkirmishOrderInputComponent::OrderContext(const FSkirmishAim& Aim)
{
    if ((Flow().Step != ESkirmishStep::Match && !Flow().IsArranging()) || Aim.Kind == ESkirmishAim::None) { return false; }
    if (EffectiveRecipients().Num() == 0)
    {
        Notices().NotifySelectFirst();
        return false;
    }
    switch (Aim.Kind)
    {
    case ESkirmishAim::Friendly: return OrderFollow(Aim.Group);
    case ESkirmishAim::Enemy: return OrderPriorityAttack(Aim.Enemy.Get());
    default: return OrderMoveTo(Aim.Point) > 0;
    }
}

FString USkirmishOrderInputComponent::DescribeOrder(const FSkirmishAim& Aim, bool& bValid, EOrderVerb Verb) const
{
    bValid = false;
    const TArray<int32> Recipients = EffectiveRecipients();
    if (Recipients.Num() == 0) { return Gamepad().SelectHint(); }
    switch (IsPlace(Aim.Kind, Verb) ? ESkirmishAim::Ground : Aim.Kind)
    {
    case ESkirmishAim::Ground:
    {
        bValid = true;
        const FString Who = Selection().GroupLabels(Recipients);
        switch (Verb)
        {
        case EOrderVerb::AttackMove: return FString::Printf(TEXT("Attack-move %s here"), *Who);
        case EOrderVerb::Scout: return FString::Printf(TEXT("%s scout here"), *Who);
        default: return FString::Printf(TEXT("Move %s here"), *Who);
        }
    }
    case ESkirmishAim::Enemy:
        bValid = true;
        return FString::Printf(TEXT("%s attack this enemy"), *Selection().GroupLabels(Recipients));
    case ESkirmishAim::Friendly:
    {
        const TArray<int32> Followers = FollowersFor(Aim.Group);
        bValid = Followers.Num() > 0;
        const FString Leader = Aim.Group == Selection().UnnumberedGroup() ? FString(TEXT("the Commander")) : TEXT("group ") + Selection().GroupLabel(Aim.Group);
        return bValid ? FString::Printf(TEXT("%s follow %s"), *Selection().GroupLabels(Followers), *Leader)
            : FString::Printf(TEXT("X  Cannot follow %s"), *Leader);
    }
    default: return TEXT("X  No order here");
    }
}

FString USkirmishOrderInputComponent::OrderPrompt(bool& bValid) const
{
    bValid = false;
    // Nothing is said about the Controlled group until an order is armed or held for it.
    if (EffectiveRecipients().Num() == 0 || (Selection().GetRecipients().Num() == 0 && !IsArmed() && !bOrdering)) { return FString(); }
    // A held button keeps what it went down on.
    const FSkirmishAim* Pressed = GetPressAim();
    FVector Start, Direction;
    if (!Pressed && !GetAimRay(Start, Direction)) { return FString(); }
    // While placing, or over ground where not everyone fits, say so instead.
    const FPlacement* Planned = GetPreview();
    if (Planned && !Planned->bValid) { return TEXT("X  ") + Planned->Reason; }
    const EOrderVerb Verb = Pressed ? PressVerb : ArmedVerb.Get(EOrderVerb::Smart);
    if (IsPlacing())
    {
        static const TCHAR* Verbs[] = { TEXT("move"), TEXT("move"), TEXT("attack-move"), TEXT("scout") };
        bValid = true;
        return FString::Printf(TEXT("Release to %s; drag to face"), Verbs[static_cast<int32>(Verb)]);
    }
    FString Text = DescribeOrder(Pressed ? *Pressed : ResolveAim(Start, Direction), bValid, Verb);
    if (!Pressed && IsArmed() && bValid)
    {
        Text += FString::Printf(TEXT(". %s or click to place"), Verb == EOrderVerb::Move ? TEXT("T") : Verb == EOrderVerb::Scout ? TEXT("V") : TEXT("E"));
    }
    return Text;
}

bool USkirmishOrderInputComponent::GetSelectionBox(FBox2D& OutBox) const
{
    FVector2D Now;
    return PC().GetMousePosition(Now.X, Now.Y) && BoxTo(Now, OutBox);
}

bool USkirmishOrderInputComponent::BoxTo(const FVector2D& End, FBox2D& OutBox) const
{
    if (!bSelecting || FVector2D::Distance(End, SelectStart) < ClickSlackPixels) { return false; }
    OutBox = FBox2D(FVector2D::Min(SelectStart, End), FVector2D::Max(SelectStart, End));
    return true;
}

void USkirmishOrderInputComponent::NoteButton(const FKey& Key, EInputEvent Event)
{
    if (Key == EKeys::LeftMouseButton) { PC().GetMousePosition(Event == IE_Released ? LeftReleasedAt.X : LeftPressedAt.X, Event == IE_Released ? LeftReleasedAt.Y : LeftPressedAt.Y); }
    if (Key == EKeys::RightMouseButton && Event == IE_Pressed) { PC().GetMousePosition(RightPressedAt.X, RightPressedAt.Y); }
}

void USkirmishOrderInputComponent::SelectPressed()
{
    // Armed, the button only places: no pick, click, box or drag of a Group.
    if (IsArmed())
    {
        PressOrder(EKeys::LeftMouseButton, *ArmedVerb);
        return;
    }
    if (Flow().IsArranging())
    {
        FVector Point;
        if (Arranger().ArrangePoint(LeftPressedAt, Point)) { Arranger().ArrangePress(false, Point); }
        return;
    }
    if (!Flow().IsPlaying()) { return; }
    // In the action view there is nothing to select.
    if (!View().IsTacticalView()) { return; }
    bSelecting = true;
    SelectStart = LeftPressedAt;
}

void USkirmishOrderInputComponent::SelectReleased()
{
    if (HeldOrderKey == EKeys::LeftMouseButton)
    {
        ReleaseOrder(EKeys::LeftMouseButton);
        return;
    }
    if (Flow().IsArranging() && Arranger().HasGesture())
    {
        if (!Arranger().IsRightGesture()) { Arranger().ArrangeReleaseAt(LeftReleasedAt); }
        return;
    }
    FinishSelection();
}

void USkirmishOrderInputComponent::FinishSelection()
{
    if (!bSelecting) { return; }
    FBox2D Box;
    const bool bBox = BoxTo(LeftReleasedAt, Box);
    bSelecting = false;
    const bool bShift = PC().IsInputKeyDown(EKeys::LeftShift) || PC().IsInputKeyDown(EKeys::RightShift);
    if (bBox)
    {
        Selection().BoxRecipients(Selection().GroupsInBox(Box, [this](const FVector& World, FVector2D& Screen) { return PC().ProjectWorldLocationToScreen(World, Screen); }), bShift);
        return;
    }
    FVector Start, Direction;
    if (!PC().DeprojectScreenPositionToWorld(LeftReleasedAt.X, LeftReleasedAt.Y, Start, Direction)) { return; }
    const FSkirmishAim Aim = ResolveAim(Start, Direction);
    // A click on an enemy leaves the selection as it is.
    if (Aim.Kind == ESkirmishAim::Enemy) { return; }
    Selection().ClickRecipient(Aim.Kind == ESkirmishAim::Friendly ? Aim.Group : INDEX_NONE, bShift);
}

void USkirmishOrderInputComponent::GatherPlacement(TArray<FPlacementGroup>& OutGroups, FPlacementWorld& OutWorld) const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (Map)
    {
        OutWorld.Paths = &Map->GetPathfinder(Match().GetLocalSide());
        OutWorld.FreePaths = &Map->GetPathfinder(Match().GetLocalSide(), true);
        OutWorld.Plan = &Map->GetPlan();
    }
    // Enemy bodies take room like anyone standing.
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsDead() || It->GetSide() == Match().GetLocalSide() || !It->IsSeen()) { continue; }
        const FVector At = It->GetActorLocation();
        OutWorld.Occupied.Emplace(At.X, At.Y, It->GetCapsuleComponent()->GetScaledCapsuleRadius());
    }
    const TArray<int32> Recipients = EffectiveRecipients();
    for (int32 Group = 0; Group < Selection().GetGroupCount(); ++Group)
    {
        const TArray<ASkirmishCharacter*> Members = Selection().GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const ASkirmishCharacter* Anchor = Members[0];
        if (Recipients.Contains(Group))
        {
            FPlacementGroup& Out = OutGroups.AddDefaulted_GetRef();
            Out.Group = Group;
            Out.Number = Selection().NumberForGroup(Group);
            Out.Members = Members.Num();
            Out.BodyScale = Anchor->GetBodyScale();
            Out.bIgnoresSlow = Anchor->GetReach().bIgnoresSlow;
            Out.RadiusCm = Anchor->GetCapsuleComponent()->GetScaledCapsuleRadius();
            Out.Anchor = FVector2D(Anchor->GetActorLocation());
            FVector2D Centre = FVector2D::ZeroVector;
            for (const ASkirmishCharacter* Member : Members) { Centre += FVector2D(Member->GetActorLocation()) / Members.Num(); }
            Out.Centre = Centre;
            Out.Yaw = Anchor->GetActorRotation().Yaw;
        }
        // Groups that stay where they are take room; the controlled group and groups on the move do not.
        else if (Group != Selection().HandGroup() && !Anchor->GetMover()->HasMoveOrder()
            && (Flow().IsArranging() || Match().GetCommands()->GetOrder(Group).Kind != EGroupOrder::AttackMove))
        {
            // While arranging, a Group with an order elsewhere takes its room there, not where it stands.
            const FGroupOrder& Held = Match().GetCommands()->GetOrder(Group);
            const FVector Away = Flow().IsArranging() && Held.Kind != EGroupOrder::Follow && Held.Kind != EGroupOrder::AttackTarget && Held.Kind != EGroupOrder::Charge
                ? Held.Goal - Anchor->GetActorLocation() : FVector::ZeroVector;
            for (const ASkirmishCharacter* Member : Members)
            {
                const FVector At = Member->GetActorLocation() + Away;
                OutWorld.Occupied.Emplace(At.X, At.Y, Member->GetCapsuleComponent()->GetScaledCapsuleRadius());
            }
        }
    }
}

FPlacement USkirmishOrderInputComponent::PlanOrder(const FVector& Destination, TOptional<float> Yaw) const
{
    TArray<FPlacementGroup> Groups;
    FPlacementWorld World;
    GatherPlacement(Groups, World);
    return PlanPlacement(Groups, FVector2D(Destination), Yaw, World);
}

const FPlacement& USkirmishOrderInputComponent::PreviewPlacement(const FVector& Destination, TOptional<float> Yaw)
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
        Mix(Key, (Group.Group * 100 + Group.Members) * 2 + Group.bIgnoresSlow, 1.0);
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

int32 USkirmishOrderInputComponent::OrderMoveTo(const FVector& Goal, TOptional<float> Yaw, EGroupOrder Kind)
{
    if (EffectiveRecipients().Num() == 0)
    {
        Notices().NotifySelectFirst();
        return 0;
    }
    // Orders go to a group's anchor; its members follow it in formation. Planned afresh: the preview may be stale.
    const FPlacement Planned = PlanOrder(Goal, Yaw);
    if (!Planned.bValid)
    {
        if (!Planned.Reason.IsEmpty()) { Notices().Notify(*Planned.Reason); }
        return 0;
    }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const TArray<int32> Held = Holding(*Match().GetCommands(), EffectiveRecipients());
    int32 Accepted = 0;
    for (const FPlacedGroup& Group : Planned.Groups)
    {
        FGroupOrder Order;
        Order.Kind = Kind;
        Order.Goal = Map ? Map->GroundPoint(Group.Anchor) : FVector(Group.Anchor, Goal.Z);
        Order.Yaw = Group.Yaw;
        if (!Match().GetSideCommands(Match().GetLocalSide())->Issue(Group.Group, Order)) { continue; }
        ++Accepted;
        FVector2D Centre = FVector2D::ZeroVector;
        for (const FVector2D& P : Group.Members) { Centre += P / Group.Members.Num(); }
        GetOwner()->FindComponentByClass<USkirmishGivenOrdersComponent>()->Went(Group.Group, Kind, Group.Anchor,
            Map ? Map->GroundPoint(Centre) : FVector(Centre, 0.));
    }
    Notices().NotifyReleased(Held);
    return Accepted;
}

void USkirmishOrderInputComponent::BeginOrder(const FSkirmishAim& Aim, EOrderVerb Verb)
{
    if (!Flow().IsOrdering() || Aim.Kind == ESkirmishAim::None || bOrdering) { return; }
    bOrdering = true;
    bPressedOnPad = Gamepad().IsUsingGamepad();
    bForRecipients = Selection().GetRecipients().Num() > 0;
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
        for (const ASkirmishCharacter* Who : Selection().GetSquad()) { Params.AddIgnoredActor(Who); }
        FHitResult Hit;
        if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, Aim.Point, Aim.Point - FVector(0.0, 0.0, 2000.0), ECC_Visibility, Params))
        {
            PressAim.Point = Hit.ImpactPoint;
        }
    }
}

void USkirmishOrderInputComponent::DragOrder(const FVector& Pointer)
{
    // Another device's pointer is somewhere else altogether.
    if (!IsPlacing() || Gamepad().IsUsingGamepad() != bPressedOnPad) { return; }
    if (!DragFrom.IsSet())
    {
        DragFrom = Pointer;
        return;
    }
    const FVector2D Way = FVector2D(Pointer - DragFrom.GetValue());
    // Short of this it was a click, which leaves the facing to the direction of travel. In the action view a far spot
    // moves a long way for a small turn of the mouse, so it takes more there.
    double Click = FacingDragCm;
    if (!View().IsTacticalView() && !Flow().IsArranging() && PC().GetLocalPlayer() && PC().PlayerCameraManager)
    {
        Click = FMath::Max(Click, 0.05 * FVector::Dist(PC().PlayerCameraManager->GetCameraLocation(), PressAim.Point));
    }
    if (Way.Size() < Click) { DragYaw.Reset(); }
    else { DragYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))); }
}

bool USkirmishOrderInputComponent::EndOrder()
{
    if (!bOrdering) { return false; }
    bOrdering = false;
    // The recipients it was for are gone: it is not the Controlled group's instead.
    if (bForRecipients && Selection().GetRecipients().Num() == 0)
    {
        Notices().NotifySelectFirst();
        return false;
    }
    const bool bGiven = PressAim.Kind == ESkirmishAim::Ground
        ? OrderMoveTo(PressAim.Point, DragYaw, OrderFor(PressVerb)) > 0 : OrderContext(PressAim);
    // A refused order keeps the selection, so that it can be tried again.
    if (bGiven) { Selection().OnOrderIssued(); }
    return bGiven;
}

void USkirmishOrderInputComponent::ArmOrder(FKey Key, EOrderVerb Verb)
{
    // Nor while a Group is being dragged about; a selection box is simply dropped.
    if (!Flow().IsOrdering() || bOrdering || (Arranger().HasGesture() && !bSelecting)) { return; }
    if (EffectiveRecipients().Num() == 0)
    {
        Notices().NotifySelectFirst();
        return;
    }
    bSelecting = false;
    if (ArmedVerb == Verb)
    {
        PressOrder(Key, Verb);
        return;
    }
    ArmedVerb = Verb;
    UpdateOrderPreview();
}

void USkirmishOrderInputComponent::UpdateOrderPreview()
{
    // Armed for recipients who are gone, the click would be the Controlled group's instead. A held button stays: its
    // release is refused and says why.
    const bool bRecipients = Selection().GetRecipients().Num() > 0;
    if (bArmedForRecipients && !bRecipients) { Disarm(); }
    bArmedForRecipients = IsArmed() && bRecipients;
    // A button held on an enemy or a group previews no destination. The Controlled group's is shown only while armed
    // or placing.
    if (!WantsPreview())
    {
        bHasPreview = false;
        return;
    }
    FVector Start = FVector::ZeroVector, Direction = FVector::ZeroVector;
    // Without a player there is no pointer to follow.
    const bool bRay = PC().GetLocalPlayer() && GetAimRay(Start, Direction);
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

void USkirmishOrderInputComponent::PressOrder(FKey Key, EOrderVerb Verb)
{
    FVector Start, Direction;
    const bool bLeft = Key == EKeys::LeftMouseButton;
    if (Key == EKeys::RightMouseButton && IsArmed())
    {
        DropAll();   // no smart order, and no turning of a Group
        return;
    }
    if (Flow().IsArranging() && Key == EKeys::RightMouseButton)
    {
        FVector Point;
        if (Arranger().ArrangePoint(RightPressedAt, Point)) { Arranger().ArrangePress(true, Point); }
        return;
    }
    if (!Flow().IsOrdering() || bOrdering || Arranger().HasGesture()) { return; }
    // A click with a cursor aims where the button went down; the cursor may have moved since.
    const bool bClick = (bLeft || Key == EKeys::RightMouseButton) && (View().IsTacticalView() || Flow().IsArranging()) && !Gamepad().IsUsingGamepad();
    const FVector2D& Pressed = bLeft ? LeftPressedAt : RightPressedAt;
    const bool bRay = bClick ? PC().DeprojectScreenPositionToWorld(Pressed.X, Pressed.Y, Start, Direction) : GetAimRay(Start, Direction);
    if (bRay) { BeginOrder(ResolveAim(Start, Direction), Verb); }
    if (bOrdering) { HeldOrderKey = Key; }
}

void USkirmishOrderInputComponent::ReleaseOrder(FKey Key)
{
    if (Flow().IsArranging() && Key == EKeys::RightMouseButton && Arranger().HasGesture())
    {
        FVector2D Mouse = RightPressedAt;
        PC().GetMousePosition(Mouse.X, Mouse.Y);
        if (Arranger().IsRightGesture()) { Arranger().ArrangeReleaseAt(Mouse); }
        return;
    }
    if (Key != HeldOrderKey) { return; }
    HeldOrderKey = FKey();
    if (IsPlacing()) { UpdateOrderPreview(); }
    // Refused, it stays armed, so that another spot can be clicked.
    if (EndOrder()) { Disarm(); }
}

bool USkirmishOrderInputComponent::WantsPreview() const
{
    return Flow().IsOrdering() && EffectiveRecipients().Num() > 0 && (bOrdering ? IsPlacing() : IsArmed());
}

bool USkirmishOrderInputComponent::IssueNonPlacement(int32 Group, const FGroupOrder& Order)
{
    if (!Match().GetSideCommands(Match().GetLocalSide())->Issue(Group, Order)) { return false; }
    auto* Given = GetOwner()->FindComponentByClass<USkirmishGivenOrdersComponent>();
    if (Order.Kind == EGroupOrder::AttackTarget) { Given->Aimed(Group); }
    else { Given->Left(Group); }
    return true;
}
