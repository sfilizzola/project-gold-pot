#include "Movement/SkirmishMoveComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Net/UnrealNetwork.h"

namespace
{
    constexpr float RepathSeconds = 0.5f;
    constexpr double RepathGoalMovedCm = 200.0;
    constexpr double WaypointReachedCm = 30.0;
    // A move order that gets less far than this in this long is hopeless.
    constexpr double ProgressCm = 60.0;
    constexpr float GiveUpSeconds = 3.f;
    constexpr double ArrivedCm = 50.0;
    // Unless a friend this near is what holds it up. It steps past the friend with this much room, for at most so long,
    // and so many times before it must have come this much nearer the goal.
    constexpr double FriendTouchCm = 25.0;
    constexpr double AsideRoomCm = 40.0;
    constexpr float AsideMaxSeconds = 2.5f;
    constexpr int32 MaxStepsAside = 4;
    constexpr double AsideGainCm = 200.0;
    // Nearer than this there is nothing to gain by going round slow ground, and a path's first waypoint may lie behind.
    constexpr double ShortHopCm = 200.0;
    // A step aside is over this near its spot.
    constexpr double AsideReachedCm = 20.0;
}

USkirmishMoveComponent::USkirmishMoveComponent()
{
    SetIsReplicatedByDefault(true);
}

void USkirmishMoveComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(USkirmishMoveComponent, GroupSpeedCap);
}

ACharacter* USkirmishMoveComponent::Body() const { return CastChecked<ACharacter>(GetOwner()); }

FVector USkirmishMoveComponent::Location() const { return GetOwner()->GetActorLocation(); }

bool USkirmishMoveComponent::IsHandDriven() const { return Body()->IsPlayerControlled() && !bReleased; }

void USkirmishMoveComponent::SetSpeed(float CmPerSecond)
{
    Speed = CmPerSecond;
    ApplyWalkSpeed();
}

void USkirmishMoveComponent::EndCatchUp()
{
    if (SpeedBoost == 1.f) { return; }
    SpeedBoost = 1.f;
    ApplyWalkSpeed();
}

float USkirmishMoveComponent::PathClearance() const
{
    return Body()->GetCapsuleComponent()->GetScaledCapsuleRadius() + FMapPathfinder::MarginCm;
}

TArray<FVector2D> USkirmishMoveComponent::GetRouteCorners() const
{
    return bHasMoveOrder && bOnPath ? TArray<FVector2D>(Path.GetData(), Path.Num() - 1) : TArray<FVector2D>();
}

FVector USkirmishMoveComponent::SteerPoint(const FVector& Goal, float DeltaSeconds, const ACharacter* Beside)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return Goal; }
    const FMapPathfinder& Paths = Map->GetPathfinder(Side, bIgnoresSlow);
    const float Clearance = PathClearance();
    const FVector2D At(Location().X, Location().Y);
    const FVector2D Middle = Beside ? FVector2D(Beside->GetActorLocation().X, Beside->GetActorLocation().Y) : FVector2D::ZeroVector;
    const FVector2D* Near = Beside ? &Middle : nullptr;
    const FVector2D Open = Paths.NearestOpen(FVector2D(Goal.X, Goal.Y), Clearance, Near);
    RepathIn -= DeltaSeconds;
    // The cached path is kept: should the line close again before the next search, it is at most that old.
    const float Need = Paths.ClearanceFrom(At, Clearance, Near);
    bOnPath = false;
    if (Paths.IsLineClear(At, Open, Need, Near) || (FVector2D::Distance(At, Open) < ShortHopCm && Paths.IsWayOpen(At, Open, Need, Near)))
    {
        return FVector(Open.X, Open.Y, Goal.Z);
    }
    // A search that found nothing waits for the timer like any other.
    if (PathSerial != Paths.GetSerial() || RepathIn <= 0.f || FVector2D::Distance(Open, PathGoal) > RepathGoalMovedCm)
    {
        Paths.Find(At, Open, Clearance, Path, Near);
        ++PathSearches;
        PathSerial = Paths.GetSerial();
        PathGoal = Open;
        RepathIn = RepathSeconds;
    }
    while (Path.Num() > 1 && (FVector2D::Distance(At, Path[0]) < WaypointReachedCm
        || Paths.IsLineClear(At, Path[1], Need, Near)))
    {
        Path.RemoveAt(0);
    }
    // On the last leg head for the goal as it is now, not where it was at the last search. Slow ground is no reason
    // to hold back here: the search has already weighed it.
    if (Path.Num() <= 1 && Paths.IsWayOpen(At, Open, Need, Near)) { return FVector(Open.X, Open.Y, Goal.Z); }
    bOnPath = Path.Num() > 0;
    const FVector2D Next = bOnPath ? Path[0] : Open;
    return FVector(Next.X, Next.Y, Goal.Z);
}

FVector USkirmishMoveComponent::FormationSpot(bool bHeld)
{
    const USkirmishMoveComponent& Leader = *FollowTarget;
    const FVector Centre = bHeld ? Leader.Post.Get(Leader.Location()) : Leader.Location();
    const float Turned = Leader.AimedYaw.Get(Leader.GetOwner()->GetActorRotation().Yaw);
    const float Yaw = !bHeld ? Turned : Leader.Post.IsSet() ? Leader.PostYaw : Leader.FacingYaw.Get(Turned);
    FVector Spot = Centre + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(FollowOffset.X, FollowOffset.Y, 0.f));
    if (const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld()))
    {
        const FVector2D Open = ResolveFollowSpot(Map->GetPathfinder(Side), FVector2D(Spot.X, Spot.Y));
        Spot.X = Open.X;
        Spot.Y = Open.Y;
    }
    return Spot;
}

// A follower keeps its formation spot wherever a unit can stand on it. Spots inside a blocker's clearance or off the
// map move, and many would move to the same face, so a moved spot keeps off its leader, off units that are not
// following anyone, off the spots that stayed, and off moved spots ahead of it in one fixed order (which keeps two
// from dodging each other in turn).
FVector2D USkirmishMoveComponent::ResolveFollowSpot(const FMapPathfinder& Paths, const FVector2D& Wanted)
{
    bFollowSpotMoved = Paths.GapCm(Wanted) < PathClearance() - 0.5f;
    bHasFollowSpot = true;
    FollowSpot = Wanted;
    if (!bFollowSpotMoved) { return FollowSpot; }

    const double Radius = Body()->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const auto Apart = [Radius](const USkirmishMoveComponent* Other) { return Radius + Other->Body()->GetCapsuleComponent()->GetScaledCapsuleRadius() + 20.0; };
    const auto Comes = [](const USkirmishMoveComponent* A, const USkirmishMoveComponent* B)
    {
        if (A->GroupId != B->GroupId) { return A->GroupId < B->GroupId; }
        if (A->FollowOffset.X != B->FollowOffset.X) { return A->FollowOffset.X > B->FollowOffset.X; }
        if (A->FollowOffset.Y != B->FollowOffset.Y) { return A->FollowOffset.Y < B->FollowOffset.Y; }
        return A->GetOwner()->GetUniqueID() < B->GetOwner()->GetUniqueID();
    };
    TArray<FVector, TInlineAllocator<16>> Taken;
    const FVector Leader = FollowTarget->Location();
    Taken.Emplace(Leader.X, Leader.Y, Apart(FollowTarget));
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
    {
        const USkirmishMoveComponent* Other = It->FindComponentByClass<USkirmishMoveComponent>();
        if (!Other || Other == this || Other == FollowTarget || (Other->Side != Side && !Other->bSeen)) { continue; }
        if (!Other->FollowTarget)
        {
            const FVector Stands = Other->Location();
            Taken.Emplace(Stands.X, Stands.Y, Apart(Other));
        }
        else if (Other->bHasFollowSpot && (!Other->bFollowSpotMoved || Comes(Other, this)))
        {
            Taken.Emplace(Other->FollowSpot.X, Other->FollowSpot.Y, Apart(Other));
        }
    }
    FollowSpot = Paths.OpenSpot(Wanted, PathClearance(), Taken);
    return FollowSpot;
}

// Own speed on this ground, held to the group's cap, times the catch-up boost. Crouching keeps its old proportion (200 of 450).
void USkirmishMoveComponent::ApplyWalkSpeed()
{
    const float Own = Speed * TerrainFactor;
    const float Base = GroupSpeedCap > 0.f ? FMath::Min(Own, GroupSpeedCap) : Own;
    UCharacterMovementComponent* Movement = Body()->GetCharacterMovement();
    Movement->MaxWalkSpeed = Base * SpeedBoost;
    Movement->MaxWalkSpeedCrouched = Base * SpeedBoost * (200.f / 450.f);
}

void USkirmishMoveComponent::SetGroupSpeedCap(float CmPerSecond)
{
    if (FMath::IsNearlyEqual(GroupSpeedCap, CmPerSecond)) { return; }
    GroupSpeedCap = CmPerSecond;
    ApplyWalkSpeed();
}

void USkirmishMoveComponent::SetTerrainFactor(float Factor)
{
    if (TerrainFactor == Factor) { return; }
    TerrainFactor = Factor;
    ApplyWalkSpeed();
}

void USkirmishMoveComponent::SetFollowTarget(USkirmishMoveComponent* Target, const FVector2D& Offset)
{
    if (Target != FollowTarget) { bHasFollowSpot = false; }
    FollowTarget = Target == this ? nullptr : Target;
    FollowOffset = Offset;
    // Followers keep their own size's speed: a stat is the real speed, with no catch-up bonus.
}

void USkirmishMoveComponent::SetMoveOrder(const FVector& Goal, TOptional<float> ArrivalYaw)
{
    bHasMoveOrder = true;
    OrderYaw = ArrivalYaw;
    FacingYaw.Reset();
    OnOrdered.ExecuteIfBound();
    MoveGoal = Goal;
    ProgressFrom = FVector2D(Location().X, Location().Y);
    ProgressSeconds = 0.f;
    Aside.Reset();
    StepsAside = 0;
    AsideLeftCm = TNumericLimits<double>::Max();
}

bool USkirmishMoveComponent::StepAside(const FVector& Direction, double LeftCm)
{
    const FVector2D At(Location()), Ahead(Direction);
    const double Radius = Body()->GetCapsuleComponent()->GetScaledCapsuleRadius();
    // The one most squarely ahead.
    const USkirmishMoveComponent* Friend = nullptr;
    double Squarest = 0.3;
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
    {
        const USkirmishMoveComponent* Other = It->FindComponentByClass<USkirmishMoveComponent>();
        if (!Other || Other == this || (Other->Side != Side && !Other->bSeen)) { continue; }
        const FVector2D To = FVector2D(Other->Location()) - At;
        if (To.Size() - Radius - It->GetCapsuleComponent()->GetScaledCapsuleRadius() > FriendTouchCm) { continue; }
        const double Square = To.GetSafeNormal() | Ahead;
        if (Square > Squarest)
        {
            Squarest = Square;
            Friend = Other;
        }
    }
    if (!Friend) { return false; }
    const double Sum = Radius + Friend->Body()->GetCapsuleComponent()->GetScaledCapsuleRadius();
    // One that has settled on the goal itself: this is as near as it gets.
    if (!Friend->HasMoveOrder() && Friend->Body()->GetVelocity().Size2D() < 10.0 && FVector2D::Distance(FVector2D(Friend->Location()), FVector2D(MoveGoal)) + ArrivedCm < Sum) { return false; }
    if (LeftCm < AsideLeftCm - AsideGainCm)
    {
        StepsAside = 0;
        AsideLeftCm = LeftCm;
    }
    if (++StepsAside > MaxStepsAside) { return false; }

    const FVector2D Right(-Ahead.Y, Ahead.X);
    const double Near = ((At - FVector2D(Friend->Location())) | Right) >= 0.0 ? 1.0 : -1.0;
    const double Step = Sum + AsideRoomCm;
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    // The nearest spot beside it with a way past, trying the side it is already on first: friends stand in groups, and
    // the next one may close the way.
    for (const double Out : { Near, -Near, 2.0 * Near, -2.0 * Near, 3.0 * Near, -3.0 * Near })
    {
        const FVector2D Spot = At + Right * (Out * Step), Past = Spot + Ahead * FMath::Min(2.0 * Step, LeftCm);
        if (Map && !Map->GetPathfinder(Side).IsWayOpen(At, Spot, Map->GetPathfinder(Side).ClearanceFrom(At, PathClearance()))) { continue; }
        bool bTaken = false;
        for (TActorIterator<ACharacter> It(GetWorld()); It && !bTaken; ++It)
        {
            const USkirmishMoveComponent* Other = It->FindComponentByClass<USkirmishMoveComponent>();
            if (!Other || Other == this || (Other->Side != Side && !Other->bSeen)) { continue; }
            const FVector Stands(FVector2D(Other->Location()), 0.0);
            bTaken = FMath::PointDistToSegment(Stands, FVector(Spot, 0.0), FVector(Past, 0.0)) < Radius + It->GetCapsuleComponent()->GetScaledCapsuleRadius();
        }
        if (bTaken) { continue; }
        Aside = Spot;
        AsideSeconds = AsideMaxSeconds;
        break;
    }
    // With no room on either side it waits: friends move on.
    return true;
}

bool USkirmishMoveComponent::TickOrderedMove(float DeltaSeconds)
{
    if (!bHasMoveOrder) { return false; }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const FVector ToGoal = FVector(MoveGoal.X - Location().X, MoveGoal.Y - Location().Y, 0.f);
    const float Distance = ToGoal.Size();
    if (Distance > ArrivedCm)
    {
        AsideSeconds -= DeltaSeconds;
        if (Aside.IsSet() && (AsideSeconds <= 0.f || FVector2D::Distance(Aside.GetValue(), FVector2D(Location())) < AsideReachedCm)) { Aside.Reset(); }
        const FVector Steer = Aside.IsSet() ? FVector(Aside.GetValue(), MoveGoal.Z) : SteerPoint(MoveGoal, DeltaSeconds);
        const FVector Direction = FVector(Steer.X - Location().X, Steer.Y - Location().Y, 0.f).GetSafeNormal();
        Body()->AddMovementInput(Direction, FMath::Clamp(Distance / 150.f, 0.25f, 1.f));
        // Only a generated map has places a unit cannot get to.
        if (Map)
        {
            ProgressSeconds += DeltaSeconds;
            if (ProgressSeconds >= GiveUpSeconds)
            {
                const FVector2D At(Location().X, Location().Y);
                if (FVector2D::Distance(At, ProgressFrom) < ProgressCm && !StepAside(Direction, Distance)) { ClearMoveOrder(); }
                ProgressFrom = At;
                ProgressSeconds = 0.f;
            }
        }
    }
    else
    {
        FacingYaw = OrderYaw;
        ClearMoveOrder();
    }
    return true;
}

void USkirmishMoveComponent::TickFollow(float DeltaSeconds, TOptional<FVector> HeldSpot, bool bHeld)
{
    if (!FollowTarget) { return; }
    // Hold a spot beside and behind the leader. The desired velocity is the leader's own velocity (feed-forward, so
    // matching its pace takes no lag) plus a correction toward the spot; a catch-up boost covers a big gap.
    const FVector Spot = HeldSpot.IsSet() ? HeldSpot.GetValue() : FormationSpot(bHeld);
    const FVector Steer = SteerPoint(Spot, DeltaSeconds);
    const FVector ToSpot = FVector(Spot.X - Location().X, Spot.Y - Location().Y, 0.f);
    const float Distance = ToSpot.Size();
    // A defending anchor that steps out and back is not taking the group with it.
    const FVector LeaderVelocity = bHeld && FollowTarget->Post.IsSet() ? FVector::ZeroVector
        : FVector(FollowTarget->Body()->GetVelocity().X, FollowTarget->Body()->GetVelocity().Y, 0.f);
    const float Boost = Distance > 120.f ? 1.3f : 1.f;
    if (Boost != SpeedBoost) { SpeedBoost = Boost; ApplyWalkSpeed(); }
    const float MaxSpeed = FMath::Max(Body()->GetCharacterMovement()->MaxWalkSpeed, 1.f);
    FVector Desired = LeaderVelocity + (Distance > 20.f ? ToSpot * 3.f : FVector::ZeroVector);
    // Something is in the way: walk to the next waypoint instead.
    if (FVector::Dist2D(Steer, Spot) > 1.f) { Desired = FVector(Steer.X - Location().X, Steer.Y - Location().Y, 0.f).GetSafeNormal() * MaxSpeed; }
    if (Distance <= 20.f && LeaderVelocity.SizeSquared() < 25.f) { Desired = FVector::ZeroVector; }
    const float DesiredSpeed = Desired.Size();
    // A facing held from an order ends when a followed group moves off; a member takes its anchor's.
    if (DesiredSpeed > 5.f && !IsFormationMember()) { ClearFacing(); }
    if (DesiredSpeed > 5.f) { Body()->AddMovementInput(Desired / DesiredSpeed, FMath::Min(DesiredSpeed / MaxSpeed, 1.f)); }
}

void USkirmishMoveComponent::TurnToFacing(float DeltaSeconds)
{
    if (bHasMoveOrder || Body()->GetVelocity().Size2D() > 10.f) { return; }
    TOptional<float> Wanted = FacingYaw;
    if (IsFormationMember()) { Wanted = FollowTarget->GetFacingYaw(); }
    if (!Wanted.IsSet()) { return; }
    const FRotator Now = Body()->GetActorRotation();
    Body()->SetActorRotation(FRotator(Now.Pitch, FMath::FixedTurn(Now.Yaw, Wanted.GetValue(), 540.f * DeltaSeconds), Now.Roll));
}
