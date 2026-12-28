#include "Sandbox/SandboxPostsComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Orders/GroupCommandComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    // How near the end of its beat a patrol turns back, and how near its goal an advance counts as there.
    constexpr double PatrolTurnCm = 60.0;
    constexpr double AdvanceSlackCm = 200.0;
}

void USandboxPostsComponent::Setup(UGroupCommandComponent* InOrders)
{
    Orders = InOrders;
    Orders->OnTickGroup.AddUObject(this, &USandboxPostsComponent::TickPost);
    Orders->OnReset.AddWeakLambda(this, [this]() { Posts.Reset(); });
}

void USandboxPostsComponent::SetPost(int32 Group, const FVector& Spot, ESandboxMove Move, const FVector& Goal)
{
    const ASkirmishCharacter* Anchor = Orders->GetRoster()->GetAnchor(Group);
    if (!Anchor) { return; }
    if (Posts.Num() <= Group) { Posts.SetNum(Group + 1); }
    Posts[Group] = { Move, Spot, Goal, 1.0 };
    const bool bRooted = Move == ESandboxMove::No;
    Orders->Stand(Group, Spot, static_cast<float>(Anchor->GetActorRotation().Yaw),
        bRooted || Move == ESandboxMove::Patrol ? TOptional<FVector>(Spot) : TOptional<FVector>(), bRooted ? 0.f : StepOutCm);
}

void USandboxPostsComponent::TickPost(int32 Group)
{
    ASkirmishCharacter* Anchor = Orders->GetRoster()->GetAnchor(Group);
    if (!Anchor || !Posts.IsValidIndex(Group)) { return; }
    if (Posts[Group].Move == ESandboxMove::Patrol) { TickPatrol(Group, *Anchor); }
    else if (Posts[Group].Move == ESandboxMove::Advance) { TickAdvance(Group, *Anchor); }
}

void USandboxPostsComponent::TickPatrol(int32 Group, ASkirmishCharacter& Anchor)
{
    FPost& State = Posts[Group];
    // It stops to fight what it can shoot from where it is, or what has come near its spot.
    bool bFight = false;
    if (!Orders->IsPassive(Group))
    {
        for (const ASkirmishCharacter* Member : Orders->GetRoster()->GetMembers(Group))
        {
            const FSkirmishReach& Reach = Member->GetReach();
            bFight |= Member->GetAttack()->FindSeenEnemy(Reach.bShoots ? Reach.RangeCm : Reach.MeleeCm) != nullptr;
        }
        const ASkirmishCharacter* Near = FindSeenFoe(Anchor, State.Spot);
        bFight |= !Anchor.GetReach().bShoots && Near && Near->DistanceToSurface2D(State.Spot) <= StepOutCm;
    }
    if (bFight)
    {
        if (Anchor.GetMover()->HasMoveOrder()) { Anchor.GetMover()->ClearMoveOrder(); }
        return;
    }
    FVector End = State.Spot + FVector(0.0, PatrolCm * State.PatrolSide, 0.0);
    if (FVector::Dist2D(Anchor.GetActorLocation(), End) < PatrolTurnCm)
    {
        State.PatrolSide = -State.PatrolSide;
        End = State.Spot + FVector(0.0, PatrolCm * State.PatrolSide, 0.0);
    }
    if (!Anchor.GetMover()->HasMoveOrder() || FVector::Dist2D(Anchor.GetMover()->GetMoveGoal(), End) > 1.0) { Anchor.GetMover()->SetMoveOrder(End); }
}

void USandboxPostsComponent::TickAdvance(int32 Group, ASkirmishCharacter& Anchor)
{
    FPost& State = Posts[Group];
    // What it sees replaces where it was going; losing sight leaves it bound for the last place seen.
    if (const ASkirmishCharacter* Foe = FindSeenFoe(Anchor, Anchor.GetActorLocation())) { State.Goal = Foe->GetLastSeen(); }
    const EGroupOrder Wanted = Orders->IsPassive(Group) ? EGroupOrder::Move : EGroupOrder::AttackMove;
    if (Orders->GetOrder(Group).Kind != Wanted)
    {
        // Arrived, or not yet set off.
        if (FVector::Dist2D(Anchor.GetActorLocation(), State.Goal) > AdvanceSlackCm)
        {
            FGroupOrder Go;
            Go.Kind = Wanted;
            Go.Goal = State.Goal;
            Orders->Issue(Group, Go);
        }
        return;
    }
    if (Orders->Redirect(Group, State.Goal) && Anchor.GetMover()->HasMoveOrder() && FVector::Dist2D(Anchor.GetMover()->GetMoveGoal(), State.Goal) > 100.0)
    {
        Anchor.GetMover()->SetMoveOrder(State.Goal);
    }
}

const ASkirmishCharacter* USandboxPostsComponent::FindSeenFoe(const ASkirmishCharacter& Anchor, const FVector& From) const
{
    const ASkirmishCharacter* Best = nullptr;
    double Nearest = TNumericLimits<double>::Max();
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead() || !Anchor.IsHostileTo(**It) || !It->IsSeen()) { continue; }
        const double Distance = FVector::DistSquared2D(From, It->GetActorLocation());
        if (Distance < Nearest) { Nearest = Distance; Best = *It; }
    }
    return Best;
}
