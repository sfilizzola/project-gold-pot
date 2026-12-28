#include "Orders/GroupCommandComponent.h"
#include "Combat/ArmyCombat.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SandboxDummy.h"
#include "Movement/SkirmishFormation.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    // A defender this near its goal is there: where a move order ends.
    constexpr double AtGoalCm = 50.0;
    // How near the end of its beat a patrol turns back, and how near its goal an advance counts as there.
    constexpr double PatrolTurnCm = 60.0;
    constexpr double AdvanceSlackCm = 200.0;
    // After giving up on an enemy an attack-move gets at least this much nearer its goal before it stops for one again.
    constexpr double PassCm = 500.0;
    // How far the Commander walks before the Groups waiting on it follow.
    constexpr double WaitEndsCm = 100.0;
    // How long a bodyguard leaves alone an enemy it found no way to attack.
    constexpr double UnreachableSeconds = 10.0;
    // Following groups: from the leader's last body to the first of theirs, from one group to the next, and from the
    // leader's line to either column.
    constexpr double LeaderRoomCm = 100.0;
    constexpr double FollowGapCm = 100.0;
    constexpr double ColumnRoomCm = 90.0;

    float EngageCm(const ASandboxDummy& Dummy)
    {
        return Dummy.GetReach().bShoots && Dummy.GetReach().bPrefersShooting ? Dummy.GetReach().RangeCm : Dummy.GetReach().SightCm;
    }

    // The ground a group covers round its anchor, facing +X.
    FBox2D Footprint(const TArray<ASandboxDummy*>& Members)
    {
        const FBox2D Points(SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale()));
        return Points.ExpandBy(Members[0]->GetCapsuleComponent()->GetScaledCapsuleRadius());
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
    default: return TEXT("DEFEND");
    }
}

void UGroupCommandComponent::SetCharacters(const TArray<ASandboxDummy*>& InCharacters, bool bFollowCommander)
{
    Characters.Reset();
    Groups.Reset();
    Sightings.Reset();
    Controlled = INDEX_NONE;
    BrokenOffAt = -1.0;
    bHeld = false;
    bAwaiting = false;
    for (ASandboxDummy* Dummy : InCharacters)
    {
        if (!IsValid(Dummy)) { continue; }
        Characters.Add(Dummy);
        if (GroupIndexOf(Dummy) == INDEX_NONE) { Groups.AddDefaulted_GetRef().Id = Dummy->GetGroupId(); }
    }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = GetMembers(Group);
        Groups[Group].Unit = Members[0]->GetUnit();
        Groups[Group].Figures = Members.Num();
        Groups[Group].MaxHealth = ArmyMaxHealth(Groups[Group].Unit.Stats, Rules.Combat);
        Groups[Group].Health = Groups[Group].MaxHealth;
        DefendHere(Group);
    }
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = GetCommanderGroup();
    // Refused for the Commander itself, and for everyone without one.
    for (int32 Group = 0; bFollowCommander && Group < Groups.Num(); ++Group)
    {
        if (Issue(Group, Follow)) { Groups[Group].bDefault = true; }
    }
    UpdateFormations();
}

int32 UGroupCommandComponent::GetCommanderGroup() const
{
    for (const ASandboxDummy* Dummy : Characters)
    {
        if (IsValid(Dummy) && Dummy->IsCommander()) { return GroupIndexOf(Dummy); }
    }
    return INDEX_NONE;
}

ASandboxDummy* UGroupCommandComponent::NextOfGroup(const ASandboxDummy& Fallen)
{
    ASandboxDummy* Best = nullptr;
    double Nearest = TNumericLimits<double>::Max();
    for (TActorIterator<ASandboxDummy> It(Fallen.GetWorld()); It; ++It)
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

void UGroupCommandComponent::DamageGroup(int32 Group, int32 Damage)
{
    if (!Groups.IsValidIndex(Group) || Damage <= 0 || Groups[Group].Health <= 0) { return; }
    FGroupState& State = Groups[Group];
    State.Health = FMath::Max(0, State.Health - Damage);
    State.HurtAt = GetWorld()->GetTimeSeconds();
    TArray<ASandboxDummy*> Members = GetMembers(Group);
    if (Members.Num() == 0) { return; }
    const int32 Standing = State.Health > 0 ? FMath::DivideAndRoundUp(State.Health * State.Figures, State.MaxHealth) : 0;
    // The one the player leads, else the anchor, outlasts the others.
    ASandboxDummy* const* Led = Members.FindByPredicate([](const ASandboxDummy* Member) { return Member->IsPlayerControlled(); });
    const ASandboxDummy* Last = Led ? *Led : Members[0];
    int32 Left = Members.Num();
    for (int32 i = Members.Num() - 1; i >= 0 && Left > Standing; --i)
    {
        if (Standing > 0 && Members[i] == Last) { continue; }
        Members[i]->Fall();
        --Left;
    }
}

int32 UGroupCommandComponent::GroupIndexOf(const ASandboxDummy* Dummy) const
{
    return IsValid(Dummy) ? Groups.IndexOfByPredicate([Dummy](const FGroupState& State) { return State.Id == Dummy->GetGroupId(); }) : INDEX_NONE;
}

TArray<ASandboxDummy*> UGroupCommandComponent::GetMembers(int32 Group) const
{
    TArray<ASandboxDummy*> Members;
    if (!Groups.IsValidIndex(Group)) { return Members; }
    for (ASandboxDummy* Dummy : Characters)
    {
        if (IsValid(Dummy) && Dummy->GetGroupId() == Groups[Group].Id) { Members.Add(Dummy); }
    }
    return Members;
}

ASandboxDummy* UGroupCommandComponent::GetAnchor(int32 Group) const
{
    const TArray<ASandboxDummy*> Members = GetMembers(Group);
    return Members.Num() > 0 ? Members[0] : nullptr;
}

const FGroupOrder& UGroupCommandComponent::GetOrder(int32 Group) const
{
    static const FGroupOrder None;
    return Groups.IsValidIndex(Group) ? Groups[Group].Order : None;
}

bool UGroupCommandComponent::IsHoldingFire(int32 Group) const { return Groups.IsValidIndex(Group) && Groups[Group].bHoldFire; }

double UGroupCommandComponent::GetSecondsSinceHurt(int32 Group) const
{
    return Groups.IsValidIndex(Group) && Groups[Group].HurtAt.IsSet() ? GetWorld()->GetTimeSeconds() - Groups[Group].HurtAt.GetValue() : TNumericLimits<double>::Max();
}

void UGroupCommandComponent::SetReached(int32 Group, bool bReached)
{
    if (!Groups.IsValidIndex(Group) || Groups[Group].bReached == bReached) { return; }
    Groups[Group].bReached = bReached;
    if (Group == Controlled) { return; }
    ASandboxDummy* Anchor = GetAnchor(Group);
    if (!Anchor) { return; }
    const FGroupOrder& Order = Groups[Group].Order;
    if (Order.Kind == EGroupOrder::AttackMove)
    {
        // It stops where it was caught, and marches on once rid of the enemy.
        if (bReached) { Anchor->ClearMoveOrder(); }
        else if (!Groups[Group].bEngaged) { Anchor->SetMoveOrder(Order.Goal, Order.Yaw); }
    }
    UpdateFormations();
}

const ASandboxDummy* UGroupCommandComponent::GetSoughtTarget(int32 Group) const
{
    if (!Groups.IsValidIndex(Group)) { return nullptr; }
    const FGroupState& State = Groups[Group];
    const ASandboxDummy* Target = State.Order.Kind == EGroupOrder::AttackTarget ? State.Order.Target.Get()
        : State.Order.Kind == EGroupOrder::Follow ? State.Joined.Get() : nullptr;
    return Target && !Target->IsDead() ? Target : nullptr;
}

bool UGroupCommandComponent::CanFollow(int32 Group, int32 Leader) const
{
    if (!GetAnchor(Leader)) { return false; }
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
    const ASandboxDummy* Anchor = GetAnchor(Group);
    if (!Anchor || Group == Controlled) { return false; }
    switch (Order.Kind)
    {
    case EGroupOrder::AttackTarget:
        if (!Order.Target.IsValid() || Order.Target->IsDead() || !Anchor->CanAttack()) { return false; }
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
        Groups[Group].ScoutHealth = Groups[Group].Health;
        Groups[Group].Spotted.Reset();
    }
    // Told to attack, it attacks.
    if (Order.Kind == EGroupOrder::AttackMove || Order.Kind == EGroupOrder::AttackTarget) { Groups[Group].bHoldFire = false; }
    Groups[Group].Order = Order;
    Groups[Group].bDefault = false;
    Apply(Group);
    UpdateFormations();
    return true;
}

void UGroupCommandComponent::Apply(int32 Group)
{
    FGroupState& State = Groups[Group];
    const TArray<ASandboxDummy*> Members = GetMembers(Group);
    if (Members.Num() == 0) { return; }
    State.Anchor = Members[0];
    State.bEngaged = false;
    State.Joined = nullptr;
    State.FightWithinCm = TNumericLimits<double>::Max();
    if (bHeld)
    {
        for (ASandboxDummy* Member : Members)
        {
            Member->ClearMoveOrder();
            Member->SetPriorityTarget(nullptr);
            Member->SetOrderPosture(State.Order.Kind);
        }
        ApplyFire(Group);
        return;
    }
    for (ASandboxDummy* Member : Members)
    {
        Member->ClearMoveOrder();
        Member->SetPriorityTarget(nullptr);
        Member->ClearFacing();
        Member->SetOrderPosture(State.Order.Kind);
    }
    ApplyFire(Group);
    if (State.Order.Kind == EGroupOrder::Defend) { TakePost(Group); }
    // Caught by an enemy, an attack-move waits until it is rid of it (SetReached sends it on).
    else if (State.Order.Kind == EGroupOrder::Move || State.Order.Kind == EGroupOrder::Scout
        || (State.Order.Kind == EGroupOrder::AttackMove && !State.bReached))
    {
        Members[0]->SetMoveOrder(State.Order.Goal, State.Order.Yaw);
    }
}

void UGroupCommandComponent::ApplyFire(int32 Group)
{
    const FGroupState& State = Groups[Group];
    const EGroupOrder Kind = State.Order.Kind;
    const EFireRule Rule = State.bHoldFire || bHeld ? EFireRule::None
        : Kind == EGroupOrder::Defend || Kind == EGroupOrder::Follow ? EFireRule::FromSpot
        : Kind == EGroupOrder::AttackMove || Kind == EGroupOrder::AttackTarget ? EFireRule::Seek : EFireRule::None;
    const ASandboxDummy* ByHand = Group == Controlled ? GetAnchor(Group) : nullptr;
    for (ASandboxDummy* Member : GetMembers(Group))
    {
        Member->SetFireRule(Member == ByHand || State.bPassive ? EFireRule::None : Rule, Kind == EGroupOrder::AttackMove ? EngageCm(*Member) : 0.f);
        const bool bRooted = State.Move == ESandboxMove::No;
        Member->SetLeash(bRooted || State.Move == ESandboxMove::Patrol ? TOptional<FVector>(State.Spot) : TOptional<FVector>(), bRooted ? 0.f : StepOutCm);
        if (Kind == EGroupOrder::AttackTarget) { Member->SetPriorityTarget(State.bHoldFire ? nullptr : State.Order.Target.Get()); }
    }
}

void UGroupCommandComponent::TakePost(int32 Group)
{
    const FGroupOrder& Order = Groups[Group].Order;
    ASandboxDummy* Anchor = GetAnchor(Group);
    if (!Anchor) { return; }
    // The player places and turns their own figure; a post would turn it back each time they stopped.
    if (Group == Controlled)
    {
        Anchor->ClearFacing();
        return;
    }
    if (FVector::Dist2D(Anchor->GetActorLocation(), Order.Goal) > AtGoalCm) { Anchor->SetMoveOrder(Order.Goal, Order.Yaw); }
    else { Anchor->HoldFacing(Order.Yaw); }
}

void UGroupCommandComponent::DefendHere(int32 Group)
{
    if (!Groups.IsValidIndex(Group)) { return; }
    FGroupOrder Order;
    if (const ASandboxDummy* Anchor = GetAnchor(Group))
    {
        Order.Goal = Anchor->GetActorLocation();
        Order.Yaw = Anchor->GetFacingYaw();
    }
    Groups[Group].Order = Order;
    Apply(Group);
}

void UGroupCommandComponent::SetControlled(int32 Group)
{
    const int32 Left = Controlled;
    Controlled = Groups.IsValidIndex(Group) ? Group : INDEX_NONE;
    if (Left != Controlled) { DefendHere(Left); }
    // Whatever the group was doing is over: it moves with whoever controls it.
    for (ASandboxDummy* Member : GetMembers(Controlled)) { Member->ClearFacing(); }
    DefendHere(Controlled);
    UpdateFormations();
}

void UGroupCommandComponent::SetHoldFire(int32 Group, bool bHold)
{
    if (!Groups.IsValidIndex(Group) || Groups[Group].bHoldFire == bHold) { return; }
    Groups[Group].bHoldFire = bHold;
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
    const ASandboxDummy* Commander = GetAnchor(GetCommanderGroup());
    bAwaiting = Commander != nullptr;
    AwaitedFrom = Commander ? Commander->GetActorLocation() : FVector::ZeroVector;
    ReleasedAt = GetWorld()->GetTimeSeconds();
    for (int32 Group = 0; Group < Groups.Num(); ++Group) { Apply(Group); }
    UpdateFormations();
}

void UGroupCommandComponent::Relocated(int32 Group, const FVector& From)
{
    const ASandboxDummy* Anchor = GetAnchor(Group);
    if (!Anchor || Groups[Group].Order.Kind != EGroupOrder::Defend) { return; }
    FGroupOrder& Order = Groups[Group].Order;
    if (FVector::Dist2D(Order.Goal, From) > AtGoalCm) { return; }
    Order.Goal = Anchor->GetActorLocation();
    Order.Yaw = static_cast<float>(Anchor->GetActorRotation().Yaw);
}

void UGroupCommandComponent::EndWait()
{
    if (!bAwaiting) { return; }
    const int32 Lead = GetCommanderGroup();
    const ASandboxDummy* Commander = GetAnchor(Lead);
    const bool bStruck = Commander && Groups[Lead].HurtAt.IsSet() && Groups[Lead].HurtAt.GetValue() >= ReleasedAt;
    const bool bStrikes = Commander && Commander->GetAttackedEnemy() && Commander->GetAttackedAt() >= ReleasedAt;
    if (!Commander || bStruck || bStrikes || FVector::Dist2D(Commander->GetActorLocation(), AwaitedFrom) >= WaitEndsCm) { bAwaiting = false; }
}

void UGroupCommandComponent::TickOrders(float DeltaSeconds)
{
    EndWait();
    ASandboxDummy* CommandersEnemy = FindBodyguardTarget();
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        ASandboxDummy* Anchor = GetAnchor(Group);
        if (!Anchor || Group == Controlled) { continue; }
        const FGroupState& State = Groups[Group];
        // Whoever carried the order fell: the next in line takes it up.
        if (State.Anchor != Anchor) { Apply(Group); }
        if (State.Move == ESandboxMove::Patrol && !bHeld) { TickPatrol(Group, *Anchor); }
        else if (State.Move == ESandboxMove::Advance && !bHeld) { TickAdvance(Group, *Anchor); }
        // While held an order waits: nobody has set off, which is not the same as having arrived.
        if (bHeld) { continue; }
        switch (State.Order.Kind)
        {
        case EGroupOrder::Move:
            if (!Anchor->HasMoveOrder()) { DefendHere(Group); }
            break;
        case EGroupOrder::AttackMove:
            if (!State.bReached) { TickAttackMove(Group, *Anchor); }
            break;
        case EGroupOrder::AttackTarget:
        {
            ASandboxDummy* Target = State.Order.Target.Get(true);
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
            if (!Target || Target->IsDead() || (!State.bHoldFire && !Anchor->GetPriorityTarget())) { DefendHere(Group); }
            break;
        }
        case EGroupOrder::Follow:
            if (!GetAnchor(State.Order.Leader)) { DefendHere(Group); }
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

ASandboxDummy* UGroupCommandComponent::FindBodyguardTarget()
{
    const ASandboxDummy* Commander = GetAnchor(GetCommanderGroup());
    ASandboxDummy* Enemy = Commander ? Commander->GetAttackedEnemy() : nullptr;
    if (!Enemy) { return nullptr; }
    // Once they are too far apart it takes a new attack to join.
    if (Enemy->DistanceToSurface2D(Commander->GetActorLocation()) > BodyguardCm) { BrokenOffAt = Commander->GetAttackedAt(); }
    return Commander->GetAttackedAt() > BrokenOffAt ? Enemy : nullptr;
}

void UGroupCommandComponent::TickBodyguard(int32 Group, const ASandboxDummy& Anchor, ASandboxDummy* Target)
{
    FGroupState& State = Groups[Group];
    const double Now = GetWorld()->GetTimeSeconds();
    if (State.bHoldFire || State.Order.Leader != GetCommanderGroup() || !Anchor.CanAttack() || (Target && !Target->IsSeen())) { Target = nullptr; }
    // The anchor drops a target it finds no way to attack.
    if (Target && Target == State.Joined && Anchor.GetPriorityTarget() != Target)
    {
        State.Unreachable = Target;
        State.UnreachableUntil = Now + UnreachableSeconds;
    }
    if (Target && Target == State.Unreachable && Now < State.UnreachableUntil) { Target = nullptr; }
    if (Target == State.Joined.Get()) { return; }
    State.Joined = Target;
    // Without one, each goes back to its formation spot.
    for (ASandboxDummy* Member : GetMembers(Group)) { Member->SetPriorityTarget(Target); }
}

void UGroupCommandComponent::NoteSpotted(int32 Group, const FVector& At)
{
    if (!Groups.IsValidIndex(Group) || Groups[Group].Order.Kind != EGroupOrder::Scout) { return; }
    if (!Groups[Group].Spotted) { Groups[Group].Spotted = At; }
}

void UGroupCommandComponent::TickScout(int32 Group, const ASandboxDummy& Anchor)
{
    TOptional<FVector> Place = Groups[Group].Spotted;
    if (!Place && Groups[Group].Health >= Groups[Group].ScoutHealth)
    {
        if (!Anchor.HasMoveOrder()) { DefendHere(Group); }
        return;
    }
    // Hit: whoever did it has given itself away, so the nearest enemy in view is the one to mark.
    if (!Place)
    {
        double Nearest = TNumericLimits<double>::Max();
        for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
        {
            if (!IsValid(*It) || It->IsDead() || !Anchor.IsHostileTo(**It) || !It->IsSeen()) { continue; }
            const double Distance = FVector::DistSquared2D(Anchor.GetActorLocation(), It->GetActorLocation());
            if (Distance < Nearest) { Nearest = Distance; Place = It->GetActorLocation(); }
        }
    }
    if (Place)
    {
        Sightings.Add({ *Place, GetWorld()->GetTimeSeconds(), Group, true });
        OnSighting.Broadcast(Group);
    }
    const FGroupOrder Before = Groups[Group].Before;
    const bool bHeldFire = Groups[Group].bHoldFire;
    if (!Issue(Group, Before)) { DefendHere(Group); }
    // Going back to an attack is not being told to attack.
    SetHoldFire(Group, bHeldFire);
}

void UGroupCommandComponent::TickAttackMove(int32 Group, ASandboxDummy& Anchor)
{
    FGroupState& State = Groups[Group];
    if (!State.bEngaged)
    {
        if (!Anchor.HasMoveOrder())
        {
            DefendHere(Group);
            return;
        }
        const double Left = FVector::Dist2D(Anchor.GetActorLocation(), State.Order.Goal);
        if (Left <= State.FightWithinCm && HasFight(Group, Anchor))
        {
            State.bEngaged = true;
            State.TurnedAsideCm = Left;
            Anchor.ClearMoveOrder();
        }
        return;
    }
    if (Anchor.HasGivenUp()) { State.FightWithinCm = State.TurnedAsideCm - PassCm; }
    else if (HasFight(Group, Anchor)) { return; }
    State.bEngaged = false;
    Anchor.SetMoveOrder(State.Order.Goal, State.Order.Yaw);
}

bool UGroupCommandComponent::HasFight(int32 Group, const ASandboxDummy& Anchor) const
{
    if (Groups[Group].bHoldFire || !Anchor.CanAttack()) { return false; }
    // Walking up to an enemy may take it out of sight for a while.
    const ASandboxDummy* Target = Anchor.GetAttackTarget();
    if (Groups[Group].bEngaged && Target && !Target->IsDead() && Target->IsSeen() && Target->DistanceToSurface2D(Anchor.GetActorLocation()) <= EngageCm(Anchor)) { return true; }
    for (const ASandboxDummy* Member : GetMembers(Group))
    {
        // Only the anchor walks up to an enemy, so a melee member's sighting is no use to the group.
        if ((Member == &Anchor || Member->GetReach().bShoots) && Member->FindSeenEnemy(EngageCm(*Member))) { return true; }
    }
    return false;
}

void UGroupCommandComponent::UpdateFormations()
{
    // How far back the groups placed so far reach, left and right of each leader.
    TMap<int32, TStaticArray<double, 2>> Rears;
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = GetMembers(Group);
        if (Members.Num() == 0) { continue; }
        ASandboxDummy* Anchor = Members[0];
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Anchor->GetBodyScale());
        // One pace for the whole group: whoever is slowest right now, ground included, sets it.
        float Slowest = TNumericLimits<float>::Max();
        for (const ASandboxDummy* Member : Members) { Slowest = FMath::Min(Slowest, Member->GetReach().SpeedCmPerSecond * Member->GetTerrainFactor()); }
        for (ASandboxDummy* Member : Members) { Member->SetGroupSpeedCap(Slowest); }
        for (int32 i = 1; i < Members.Num(); ++i) { Members[i]->SetFollowTarget(Anchor, Offsets[i]); }

        const FGroupOrder& Order = Groups[Group].Order;
        // A reached follower stands and fights before it goes on after its leader.
        // Nor does one still waiting for the Commander leave where it was put.
        const bool bWaits = bHeld || (bAwaiting && Groups[Group].bDefault && Order.Leader == GetCommanderGroup());
        ASandboxDummy* Ahead = Order.Kind == EGroupOrder::Follow && !Groups[Group].bReached && !bWaits ? GetAnchor(Order.Leader) : nullptr;
        if (!Ahead)
        {
            Anchor->SetFollowTarget(nullptr);
            continue;
        }
        // Following groups line up behind the leader in two columns. A group's place among all the others picks its
        // column, so it stays on its side whoever joins or leaves; in the column each keeps clear of those before it.
        const int32 Leader = Order.Leader;
        const int32 Side = (Group < Leader ? Group : Group - 1) % 2;
        TStaticArray<double, 2>* Rear = Rears.Find(Leader);
        if (!Rear)
        {
            const double Behind = Footprint(GetMembers(Leader)).Min.X - LeaderRoomCm;
            Rear = &Rears.Add(Leader);
            (*Rear)[0] = (*Rear)[1] = Behind;
        }
        const FBox2D Ground = Footprint(Members);
        Anchor->SetFollowTarget(Ahead, FVector2D((*Rear)[Side] - Ground.Max.X, Side == 0 ? -ColumnRoomCm - Ground.Max.Y : ColumnRoomCm - Ground.Min.Y));
        (*Rear)[Side] -= Ground.GetSize().X + FollowGapCm;
    }
}

void UGroupCommandComponent::SetPassive(int32 Group, bool bPassive)
{
    if (!Groups.IsValidIndex(Group)) { return; }
    Groups[Group].bPassive = bPassive;
    ApplyFire(Group);
}

void UGroupCommandComponent::SetPost(int32 Group, const FVector& Spot, ESandboxMove Move, const FVector& Goal)
{
    const ASandboxDummy* Anchor = GetAnchor(Group);
    if (!Anchor) { return; }
    FGroupState& State = Groups[Group];
    State.Move = Move;
    State.Spot = Spot;
    State.Goal = Goal;
    State.PatrolSide = 1.0;
    State.Order = FGroupOrder();
    State.Order.Goal = Spot;
    State.Order.Yaw = static_cast<float>(Anchor->GetActorRotation().Yaw);
    Apply(Group);
}

void UGroupCommandComponent::TickPatrol(int32 Group, ASandboxDummy& Anchor)
{
    FGroupState& State = Groups[Group];
    // It stops to fight what it can shoot from where it is, or what has come near its spot.
    bool bFight = false;
    if (!State.bPassive)
    {
        for (const ASandboxDummy* Member : GetMembers(Group))
        {
            const FSandboxReach& Reach = Member->GetReach();
            bFight |= Member->FindSeenEnemy(Reach.bShoots ? Reach.RangeCm : Reach.MeleeCm) != nullptr;
        }
        const ASandboxDummy* Near = FindSeenFoe(Anchor, State.Spot);
        bFight |= !Anchor.GetReach().bShoots && Near && Near->DistanceToSurface2D(State.Spot) <= StepOutCm;
    }
    if (bFight)
    {
        if (Anchor.HasMoveOrder()) { Anchor.ClearMoveOrder(); }
        return;
    }
    FVector End = State.Spot + FVector(0.0, PatrolCm * State.PatrolSide, 0.0);
    if (FVector::Dist2D(Anchor.GetActorLocation(), End) < PatrolTurnCm)
    {
        State.PatrolSide = -State.PatrolSide;
        End = State.Spot + FVector(0.0, PatrolCm * State.PatrolSide, 0.0);
    }
    if (!Anchor.HasMoveOrder() || FVector::Dist2D(Anchor.GetMoveGoal(), End) > 1.0) { Anchor.SetMoveOrder(End); }
}

void UGroupCommandComponent::TickAdvance(int32 Group, ASandboxDummy& Anchor)
{
    FGroupState& State = Groups[Group];
    // What it sees replaces where it was going; losing sight leaves it bound for the last place seen.
    if (const ASandboxDummy* Foe = FindSeenFoe(Anchor, Anchor.GetActorLocation())) { State.Goal = Foe->GetLastSeen(); }
    const EGroupOrder Wanted = State.bPassive ? EGroupOrder::Move : EGroupOrder::AttackMove;
    if (State.Order.Kind != Wanted)
    {
        // Arrived, or not yet set off.
        if (FVector::Dist2D(Anchor.GetActorLocation(), State.Goal) > AdvanceSlackCm)
        {
            FGroupOrder Go;
            Go.Kind = Wanted;
            Go.Goal = State.Goal;
            Issue(Group, Go);
        }
        return;
    }
    State.Order.Goal = State.Goal;
    if (!State.bEngaged && !State.bReached && Anchor.HasMoveOrder() && FVector::Dist2D(Anchor.GetMoveGoal(), State.Goal) > 100.0)
    {
        Anchor.SetMoveOrder(State.Goal);
    }
}

const ASandboxDummy* UGroupCommandComponent::FindSeenFoe(const ASandboxDummy& Anchor, const FVector& From) const
{
    const ASandboxDummy* Best = nullptr;
    double Nearest = TNumericLimits<double>::Max();
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead() || !Anchor.IsHostileTo(**It) || !It->IsSeen()) { continue; }
        const double Distance = FVector::DistSquared2D(From, It->GetActorLocation());
        if (Distance < Nearest) { Nearest = Distance; Best = *It; }
    }
    return Best;
}
