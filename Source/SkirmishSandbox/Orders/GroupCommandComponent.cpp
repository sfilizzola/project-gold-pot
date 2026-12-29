#include "Orders/GroupCommandComponent.h"
#include "Combat/SkirmishCombat.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Movement/SkirmishFormation.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    ESkirmishPosture PostureFor(EGroupOrder Kind)
    {
        return Kind == EGroupOrder::Defend ? ESkirmishPosture::Guard : Kind == EGroupOrder::Follow ? ESkirmishPosture::Trail : ESkirmishPosture::Ready;
    }
    // A defender this near its goal is there: where a move order ends.
    constexpr double AtGoalCm = 50.0;
    // After giving up on an enemy an attack-move gets at least this much nearer its goal before it stops for one again.
    constexpr double PassCm = 500.0;
    // How far the Commander walks before the Groups waiting on it follow.
    constexpr double WaitEndsCm = 100.0;
    // How long a bodyguard leaves alone an enemy it found no way to attack.
    constexpr double UnreachableSeconds = 10.0;

    float EngageCm(const ASkirmishCharacter& Character)
    {
        return Character.GetReach().bShoots && Character.GetReach().bPrefersShooting ? Character.GetReach().RangeCm : Character.GetReach().SightCm;
    }
}

const TCHAR* GroupOrderName(EGroupOrder Kind)
{
    switch (Kind)
    {
    case EGroupOrder::Move: return TEXT("MOVE");
    case EGroupOrder::AttackMove: return TEXT("ATTACK");
    case EGroupOrder::AttackTarget: return TEXT("ENGAGE");
    case EGroupOrder::Scout: return TEXT("SCOUT");
    case EGroupOrder::Follow: return TEXT("FOLLOW");
    case EGroupOrder::Attack: return TEXT("ATTACK");
    default: return TEXT("DEFEND");
    }
}

void UGroupCommandComponent::Setup(USkirmishRosterComponent* InRoster)
{
    Roster = InRoster;
    Roster->OnReached.AddUObject(this, &UGroupCommandComponent::OnReached);
    Roster->Sought = [this](int32 Group) { return GetSoughtTarget(Group); };
}

void UGroupCommandComponent::SetCharacters(const TArray<ASkirmishCharacter*>& InCharacters, bool bFollowCommander)
{
    // A new army's orders are not the player's: nothing here goes to the host.
    TGuardValue<TFunction<void(const FSkirmishRequest&)>> Quiet(Send, nullptr);
    OnReset.Broadcast();
    Sightings.Reset();
    Controlled = INDEX_NONE;
    BrokenOffAt = -1.0;
    bHeld = false;
    bAwaiting = false;
    Roster->SetCharacters(InCharacters);
    Groups.Reset();
    Groups.SetNum(Roster->GetGroupCount());
    for (int32 Group = 0; Group < Groups.Num(); ++Group) { DefendHere(Group); }
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = Roster->GetCommanderGroup();
    // Refused for the Commander itself, and for everyone without one.
    for (int32 Group = 0; bFollowCommander && Group < Groups.Num(); ++Group)
    {
        if (Issue(Group, Follow)) { Groups[Group].bDefault = true; }
    }
    UpdateFormations();
}

void UGroupCommandComponent::Mirror(TConstArrayView<FGroupOrder> Orders, int32 InControlled)
{
    Groups.SetNum(Orders.Num());
    for (int32 Group = 0; Group < Groups.Num(); ++Group) { Groups[Group].Order = Orders[Group]; }
    Controlled = InControlled;
}

ASkirmishCharacter* UGroupCommandComponent::NextOfGroup(const ASkirmishCharacter& Fallen)
{
    ASkirmishCharacter* Best = nullptr;
    double Nearest = TNumericLimits<double>::Max();
    for (TActorIterator<ASkirmishCharacter> It(Fallen.GetWorld()); It; ++It)
    {
        if (It->IsDead() || It->GetSide() != Fallen.GetSide() || It->GetGroupId() != Fallen.GetGroupId()) { continue; }
        const double Distance = FVector::DistSquared2D(It->GetActorLocation(), Fallen.GetActorLocation());
        if (Distance < Nearest)
        {
            Nearest = Distance;
            Best = *It;
        }
    }
    return Best;
}

const FGroupOrder& UGroupCommandComponent::GetOrder(int32 Group) const
{
    static const FGroupOrder None;
    return Groups.IsValidIndex(Group) ? Groups[Group].Order : None;
}

bool UGroupCommandComponent::IsHoldingFire(int32 Group) const { return Roster->IsHoldingFire(Group); }

void UGroupCommandComponent::OnReached(int32 Group)
{
    if (!Groups.IsValidIndex(Group) || Group == Controlled) { return; }
    ASkirmishCharacter* Anchor = Roster->GetAnchor(Group);
    if (!Anchor) { return; }
    const FGroupOrder& Order = Groups[Group].Order;
    if (Order.Kind == EGroupOrder::AttackMove)
    {
        // It stops where it was caught, and marches on once rid of the enemy.
        if (Roster->At(Group).bReached) { Anchor->GetMover()->ClearMoveOrder(); }
        else if (!Groups[Group].bEngaged) { Anchor->GetMover()->SetMoveOrder(Order.Goal, Order.Yaw); }
    }
    UpdateFormations();
}

void UGroupCommandComponent::Stand(int32 Group, const FVector& Spot, float Yaw, TOptional<FVector> LeashAt, float LeashCm)
{
    if (!Groups.IsValidIndex(Group)) { return; }
    FGroupState& State = Groups[Group];
    State.LeashAt = LeashAt;
    State.LeashCm = LeashCm;
    State.Order = FGroupOrder();
    State.Order.Goal = Spot;
    State.Order.Yaw = Yaw;
    Apply(Group);
}

bool UGroupCommandComponent::Redirect(int32 Group, const FVector& Goal)
{
    Groups[Group].Order.Goal = Goal;
    return !Groups[Group].bEngaged && !Roster->At(Group).bReached;
}

const ASkirmishCharacter* UGroupCommandComponent::GetSoughtTarget(int32 Group) const
{
    if (!Groups.IsValidIndex(Group)) { return nullptr; }
    const FGroupState& State = Groups[Group];
    const ASkirmishCharacter* Target = State.Order.Kind == EGroupOrder::AttackTarget ? State.Order.Target.Get()
        : State.Order.Kind == EGroupOrder::Follow ? State.Joined.Get() : nullptr;
    return Target && !Target->IsDead() ? Target : nullptr;
}

bool UGroupCommandComponent::CanFollow(int32 Group, int32 Leader) const
{
    if (!Roster->GetAnchor(Leader)) { return false; }
    // Walk the leader's own chain of leaders: reaching this group would close a ring.
    for (int32 Link = Leader, Steps = 0; Link != INDEX_NONE && Steps <= Groups.Num(); ++Steps)
    {
        if (Link == Group) { return false; }
        const FGroupOrder& Order = GetOrder(Link);
        Link = Order.Kind == EGroupOrder::Follow ? Order.Leader : INDEX_NONE;
    }
    return true;
}

bool UGroupCommandComponent::Issue(int32 Group, const FGroupOrder& Order)
{
    const ASkirmishCharacter* Anchor = Roster->GetAnchor(Group);
    // A guest may have its figures before the host's first view has sized the orders.
    if (!Anchor || Group == Controlled || !Groups.IsValidIndex(Group)) { return false; }
    switch (Order.Kind)
    {
    case EGroupOrder::AttackTarget:
        if (!Order.Target.IsValid() || Order.Target->IsDead() || !Anchor->GetAttack()->CanAttack()) { return false; }
        break;
    case EGroupOrder::Follow:
        if (!CanFollow(Group, Order.Leader)) { return false; }
        break;
    default: break;
    }
    if (Order.Kind == EGroupOrder::Scout)
    {
        // A scout sent again still goes back to what it did before the first time.
        if (Groups[Group].Order.Kind != EGroupOrder::Scout) { Groups[Group].Before = Groups[Group].Order; }
        Groups[Group].ScoutHealth = Roster->GetHealth(Group);
        Groups[Group].Spotted.Reset();
    }
    // Told to attack, it attacks.
    if (Order.Kind == EGroupOrder::AttackMove || Order.Kind == EGroupOrder::AttackTarget) { Roster->At(Group).bHoldFire = false; }
    Groups[Group].Order = Order;
    Groups[Group].bDefault = false;
    if (Send)
    {
        FSkirmishRequest Request;
        Request.Kind = static_cast<uint8>(ESkirmishRequest::Order);
        Request.Group = Group;
        Request.Order = static_cast<uint8>(Order.Kind);
        Request.Goal = Order.Goal;
        Request.bHasYaw = Order.Yaw.IsSet();
        Request.Yaw = Order.Yaw.Get(0.f);
        Request.Leader = Order.Leader;
        Request.Target = Order.Target.Get();
        Send(Request);
        return true;
    }
    Apply(Group);
    UpdateFormations();
    return true;
}

void UGroupCommandComponent::Apply(int32 Group)
{
    FGroupState& State = Groups[Group];
    const TArray<ASkirmishCharacter*> Members = Roster->GetMembers(Group);
    if (Members.Num() == 0) { return; }
    State.Anchor = Members[0];
    State.bEngaged = false;
    State.Joined = nullptr;
    State.FightWithinCm = TNumericLimits<double>::Max();
    if (bHeld)
    {
        for (ASkirmishCharacter* Member : Members)
        {
            Member->GetMover()->ClearMoveOrder();
            Member->GetAttack()->SetPriorityTarget(nullptr);
            Member->SetPosture(PostureFor(State.Order.Kind));
        }
        ApplyFire(Group);
        return;
    }
    for (ASkirmishCharacter* Member : Members)
    {
        Member->GetMover()->ClearMoveOrder();
        Member->GetAttack()->SetPriorityTarget(nullptr);
        Member->GetMover()->ClearFacing();
        Member->SetPosture(PostureFor(State.Order.Kind));
    }
    ApplyFire(Group);
    if (State.Order.Kind == EGroupOrder::Defend) { TakePost(Group); }
    // Caught by an enemy, an attack-move waits until it is rid of it (SetReached sends it on).
    else if (State.Order.Kind == EGroupOrder::Move || State.Order.Kind == EGroupOrder::Scout
        || (State.Order.Kind == EGroupOrder::AttackMove && !Roster->At(Group).bReached))
    {
        Members[0]->GetMover()->SetMoveOrder(State.Order.Goal, State.Order.Yaw);
    }
}

void UGroupCommandComponent::ApplyFire(int32 Group)
{
    const FGroupState& State = Groups[Group];
    const EGroupOrder Kind = State.Order.Kind;
    const EFireRule Rule = Roster->At(Group).bHoldFire || bHeld ? EFireRule::None
        : Kind == EGroupOrder::Defend || Kind == EGroupOrder::Follow ? EFireRule::FromSpot
        : Kind == EGroupOrder::AttackMove || Kind == EGroupOrder::AttackTarget ? EFireRule::Seek : EFireRule::None;
    const ASkirmishCharacter* ByHand = Group == Controlled ? Roster->GetAnchor(Group) : nullptr;
    for (ASkirmishCharacter* Member : Roster->GetMembers(Group))
    {
        Member->GetAttack()->SetFireRule(Member == ByHand || Roster->IsPassive(Group) ? EFireRule::None : Rule, Kind == EGroupOrder::AttackMove ? EngageCm(*Member) : 0.f);
        Member->GetAttack()->SetLeash(State.LeashAt, State.LeashCm);
        if (Kind == EGroupOrder::AttackTarget) { Member->GetAttack()->SetPriorityTarget(Roster->At(Group).bHoldFire ? nullptr : State.Order.Target.Get()); }
    }
}

void UGroupCommandComponent::TakePost(int32 Group)
{
    const FGroupOrder& Order = Groups[Group].Order;
    ASkirmishCharacter* Anchor = Roster->GetAnchor(Group);
    if (!Anchor) { return; }
    // The player places and turns their own figure; a post would turn it back each time they stopped.
    if (Group == Controlled)
    {
        Anchor->GetMover()->ClearFacing();
        return;
    }
    if (FVector::Dist2D(Anchor->GetActorLocation(), Order.Goal) > AtGoalCm) { Anchor->GetMover()->SetMoveOrder(Order.Goal, Order.Yaw); }
    else { Anchor->GetMover()->HoldFacing(Order.Yaw); }
}

void UGroupCommandComponent::DefendHere(int32 Group)
{
    if (!Groups.IsValidIndex(Group)) { return; }
    FGroupOrder Order;
    if (const ASkirmishCharacter* Anchor = Roster->GetAnchor(Group))
    {
        Order.Goal = Anchor->GetActorLocation();
        Order.Yaw = Anchor->GetMover()->GetFacingYaw();
    }
    Groups[Group].Order = Order;
    Apply(Group);
}

void UGroupCommandComponent::SetControlled(int32 Group)
{
    const int32 Left = Controlled;
    Controlled = Groups.IsValidIndex(Group) ? Group : INDEX_NONE;
    if (Send) { return; }   // what follows from it is the host's to do
    if (Left != Controlled) { DefendHere(Left); }
    // Whatever the group was doing is over: it moves with whoever controls it.
    for (ASkirmishCharacter* Member : Roster->GetMembers(Controlled)) { Member->GetMover()->ClearFacing(); }
    DefendHere(Controlled);
    UpdateFormations();
}

void UGroupCommandComponent::SetHoldFire(int32 Group, bool bHold)
{
    if (!Groups.IsValidIndex(Group) || Roster->At(Group).bHoldFire == bHold) { return; }
    Roster->At(Group).bHoldFire = bHold;
    if (Send)
    {
        FSkirmishRequest Request;
        Request.Kind = static_cast<uint8>(ESkirmishRequest::HoldFire);
        Request.Group = Group;
        Request.bOn = bHold;
        Send(Request);
        return;
    }
    ApplyFire(Group);
    // A melee defender may be out of its post.
    if (Groups[Group].Order.Kind == EGroupOrder::Defend && Group != Controlled && !bHeld) { TakePost(Group); }
}

void UGroupCommandComponent::Hold()
{
    bHeld = true;
    bAwaiting = false;
    for (int32 Group = 0; Group < Groups.Num(); ++Group) { Apply(Group); }
    UpdateFormations();
}

void UGroupCommandComponent::Release()
{
    if (!bHeld) { return; }
    bHeld = false;
    const ASkirmishCharacter* Commander = Roster->GetAnchor(Roster->GetCommanderGroup());
    bAwaiting = Commander != nullptr;
    AwaitedFrom = Commander ? Commander->GetActorLocation() : FVector::ZeroVector;
    ReleasedAt = GetWorld()->GetTimeSeconds();
    for (int32 Group = 0; Group < Groups.Num(); ++Group) { Apply(Group); }
    UpdateFormations();
}

void UGroupCommandComponent::Relocated(int32 Group, const FVector& From)
{
    const ASkirmishCharacter* Anchor = Roster->GetAnchor(Group);
    // A guest may place one before the host's first view has sized the orders.
    if (!Anchor || !Groups.IsValidIndex(Group) || Groups[Group].Order.Kind != EGroupOrder::Defend) { return; }
    FGroupOrder& Order = Groups[Group].Order;
    if (FVector::Dist2D(Order.Goal, From) > AtGoalCm) { return; }
    Order.Goal = Anchor->GetActorLocation();
    Order.Yaw = static_cast<float>(Anchor->GetActorRotation().Yaw);
}

void UGroupCommandComponent::EndWait()
{
    if (!bAwaiting) { return; }
    const int32 Lead = Roster->GetCommanderGroup();
    const ASkirmishCharacter* Commander = Roster->GetAnchor(Lead);
    const bool bStruck = Commander && Roster->At(Lead).HurtAt.IsSet() && Roster->At(Lead).HurtAt.GetValue() >= ReleasedAt;
    const bool bStrikes = Commander && Commander->GetAttack()->GetAttackedEnemy() && Commander->GetAttack()->GetAttackedAt() >= ReleasedAt;
    if (!Commander || bStruck || bStrikes || FVector::Dist2D(Commander->GetActorLocation(), AwaitedFrom) >= WaitEndsCm) { bAwaiting = false; }
}

void UGroupCommandComponent::TickOrders(float DeltaSeconds)
{
    EndWait();
    ASkirmishCharacter* CommandersEnemy = FindBodyguardTarget();
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        ASkirmishCharacter* Anchor = Roster->GetAnchor(Group);
        if (!Anchor || Group == Controlled) { continue; }
        const FGroupState& State = Groups[Group];
        // Whoever carried the order fell: the next in line takes it up.
        if (State.Anchor != Anchor) { Apply(Group); }
        if (!bHeld) { OnTickGroup.Broadcast(Group); }
        // While held an order waits: nobody has set off, which is not the same as having arrived.
        if (bHeld) { continue; }
        switch (State.Order.Kind)
        {
        case EGroupOrder::Move:
            if (!Anchor->GetMover()->HasMoveOrder()) { DefendHere(Group); }
            break;
        case EGroupOrder::AttackMove:
            if (!Roster->At(Group).bReached) { TickAttackMove(Group, *Anchor); }
            break;
        case EGroupOrder::AttackTarget:
        {
            ASkirmishCharacter* Target = State.Order.Target.Get(true);
            // The named figure fell: the order is on its Group.
            if (Target && Target->IsDead())
            {
                Target = NextOfGroup(*Target);
                Groups[Group].Order.Target = Target;
                if (Target) { ApplyFire(Group); }
            }
            // Gone from sight: the order is over, and it goes to where the target was last seen.
            if (Target && !Target->IsDead() && !Target->IsSeen())
            {
                FGroupOrder Go;
                Go.Kind = EGroupOrder::Move;
                Go.Goal = Target->GetLastSeen();
                Go.Yaw = static_cast<float>((Go.Goal - Anchor->GetActorLocation()).Rotation().Yaw);
                if (!Issue(Group, Go)) { DefendHere(Group); }
                break;
            }
            // The anchor drops a target it finds no way to attack.
            if (!Target || Target->IsDead() || (!Roster->At(Group).bHoldFire && !Anchor->GetAttack()->GetPriorityTarget())) { DefendHere(Group); }
            break;
        }
        case EGroupOrder::Follow:
            if (!Roster->GetAnchor(State.Order.Leader)) { DefendHere(Group); }
            else { TickBodyguard(Group, *Anchor, CommandersEnemy); }
            break;
        case EGroupOrder::Scout:
            TickScout(Group, *Anchor);
            break;
        default: break;
        }
    }
    UpdateFormations();
}

ASkirmishCharacter* UGroupCommandComponent::FindBodyguardTarget()
{
    const ASkirmishCharacter* Commander = Roster->GetAnchor(Roster->GetCommanderGroup());
    ASkirmishCharacter* Enemy = Commander ? Commander->GetAttack()->GetAttackedEnemy() : nullptr;
    if (!Enemy) { return nullptr; }
    // Once they are too far apart it takes a new attack to join.
    if (Enemy->DistanceToSurface2D(Commander->GetActorLocation()) > BodyguardCm) { BrokenOffAt = Commander->GetAttack()->GetAttackedAt(); }
    return Commander->GetAttack()->GetAttackedAt() > BrokenOffAt ? Enemy : nullptr;
}

void UGroupCommandComponent::TickBodyguard(int32 Group, const ASkirmishCharacter& Anchor, ASkirmishCharacter* Target)
{
    FGroupState& State = Groups[Group];
    const double Now = GetWorld()->GetTimeSeconds();
    if (Roster->At(Group).bHoldFire || State.Order.Leader != Roster->GetCommanderGroup() || !Anchor.GetAttack()->CanAttack() || (Target && !Target->IsSeen())) { Target = nullptr; }
    // The anchor drops a target it finds no way to attack.
    if (Target && Target == State.Joined && Anchor.GetAttack()->GetPriorityTarget() != Target)
    {
        State.Unreachable = Target;
        State.UnreachableUntil = Now + UnreachableSeconds;
    }
    if (Target && Target == State.Unreachable && Now < State.UnreachableUntil) { Target = nullptr; }
    if (Target == State.Joined.Get()) { return; }
    State.Joined = Target;
    // Without one, each goes back to its formation spot.
    for (ASkirmishCharacter* Member : Roster->GetMembers(Group)) { Member->GetAttack()->SetPriorityTarget(Target); }
}

void UGroupCommandComponent::NoteSpotted(int32 Group, const FVector& At)
{
    if (!Groups.IsValidIndex(Group) || Groups[Group].Order.Kind != EGroupOrder::Scout) { return; }
    if (!Groups[Group].Spotted) { Groups[Group].Spotted = At; }
}

void UGroupCommandComponent::Report(const FScoutSighting& Sighting)
{
    Sightings.Add(Sighting);
    OnSighting.Broadcast(Sighting.Group);
}

void UGroupCommandComponent::TickScout(int32 Group, const ASkirmishCharacter& Anchor)
{
    TOptional<FVector> Place = Groups[Group].Spotted;
    if (!Place && Roster->GetHealth(Group) >= Groups[Group].ScoutHealth)
    {
        if (!Anchor.GetMover()->HasMoveOrder()) { DefendHere(Group); }
        return;
    }
    // Hit: whoever did it has given itself away, so the nearest enemy in view is the one to mark.
    if (!Place)
    {
        if (const ASkirmishCharacter* Foe = Anchor.GetAttack()->NearestFoeInView(Anchor.GetActorLocation())) { Place = Foe->GetActorLocation(); }
    }
    if (Place)
    {
        Report({ *Place, GetWorld()->GetTimeSeconds(), Group, true });
    }
    const FGroupOrder Before = Groups[Group].Before;
    const bool bHeldFire = Roster->At(Group).bHoldFire;
    if (!Issue(Group, Before)) { DefendHere(Group); }
    // Going back to an attack is not being told to attack.
    SetHoldFire(Group, bHeldFire);
}

void UGroupCommandComponent::TickAttackMove(int32 Group, ASkirmishCharacter& Anchor)
{
    // A nearby special rule may have changed how far they see or shoot since the order was given.
    for (ASkirmishCharacter* Member : Roster->GetMembers(Group)) { Member->GetAttack()->SetEngageCm(EngageCm(*Member)); }
    FGroupState& State = Groups[Group];
    if (!State.bEngaged)
    {
        if (!Anchor.GetMover()->HasMoveOrder())
        {
            DefendHere(Group);
            return;
        }
        const double Left = FVector::Dist2D(Anchor.GetActorLocation(), State.Order.Goal);
        if (Left <= State.FightWithinCm && HasFight(Group, Anchor))
        {
            State.bEngaged = true;
            State.TurnedAsideCm = Left;
            Anchor.GetMover()->ClearMoveOrder();
        }
        return;
    }
    if (Anchor.GetAttack()->HasGivenUp()) { State.FightWithinCm = State.TurnedAsideCm - PassCm; }
    else if (HasFight(Group, Anchor)) { return; }
    State.bEngaged = false;
    Anchor.GetMover()->SetMoveOrder(State.Order.Goal, State.Order.Yaw);
}

bool UGroupCommandComponent::HasFight(int32 Group, const ASkirmishCharacter& Anchor) const
{
    if (Roster->At(Group).bHoldFire || !Anchor.GetAttack()->CanAttack()) { return false; }
    // Walking up to an enemy may take it out of sight for a while.
    const ASkirmishCharacter* Target = Anchor.GetAttack()->GetAttackTarget();
    if (Groups[Group].bEngaged && Target && !Target->IsDead() && Target->IsSeen() && Target->DistanceToSurface2D(Anchor.GetActorLocation()) <= EngageCm(Anchor)) { return true; }
    for (const ASkirmishCharacter* Member : Roster->GetMembers(Group))
    {
        // Only the anchor walks up to an enemy, so a melee member's sighting is no use to the group.
        if ((Member == &Anchor || Member->GetReach().bShoots) && Member->GetAttack()->FindSeenEnemy(EngageCm(*Member))) { return true; }
    }
    return false;
}

void UGroupCommandComponent::UpdateFormations()
{
    TArray<FFormationGroup> Formations;
    Formations.SetNum(Groups.Num());
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        FFormationGroup& Formation = Formations[Group];
        for (const ASkirmishCharacter* Member : Roster->GetMembers(Group))
        {
            Formation.Members.Add(Member->GetMover());
            Formation.Speeds.Add(Member->GetReach().SpeedCmPerSecond);
            if (Formation.Members.Num() == 1) { Formation.BodyScale = Member->GetBodyScale(); }
        }
        const FGroupOrder& Order = Groups[Group].Order;
        // A reached follower stands and fights before it goes on after its leader.
        // Nor does one still waiting for the Commander leave where it was put.
        const bool bWaits = bHeld || (bAwaiting && Groups[Group].bDefault && Order.Leader == Roster->GetCommanderGroup());
        if (Formation.Members.Num() > 0 && Order.Kind == EGroupOrder::Follow && !Roster->At(Group).bReached && !bWaits) { Formation.Leader = Order.Leader; }
    }
    SkirmishLayFormations(Formations);
}

void UGroupCommandComponent::SetPassive(int32 Group, bool bPassive)
{
    if (!Groups.IsValidIndex(Group)) { return; }
    Roster->At(Group).bPassive = bPassive;
    ApplyFire(Group);
}
