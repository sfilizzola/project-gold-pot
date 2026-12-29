#include "Characters/SkirmishAttackComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"

namespace
{
    // An approach that gets less far than this in this long looks for another way to see.
    constexpr float StuckCheckSeconds = 0.5f;
    constexpr double StuckCm = 30.0;
    constexpr double VantageReachedCm = 5.0;
    constexpr double PostReachedCm = 20.0;
    constexpr float VantageMarginCm = 30.f;
    constexpr float GaveUpRetrySeconds = 10.f;
    constexpr double GaveUpMovedCm = 50.0;
    // A blind target is kept unless another is this much closer.
    constexpr float SwitchTargetCm = 200.f;
    // A spot this near one that did not work out is not tried again.
    constexpr double FailedVantageCm = 100.0;
}

ASkirmishCharacter& USkirmishAttackComponent::Self() const { return *CastChecked<ASkirmishCharacter>(GetOwner()); }

bool USkirmishAttackComponent::CanAttack() const { return Self().GetReach().MeleeCm > 0.f || Self().GetReach().bShoots; }

ASkirmishCharacter* USkirmishAttackComponent::FindClosestEnemy() const
{
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    ASkirmishCharacter* Best = nullptr;
    float BestDistance = TNumericLimits<float>::Max();
    for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead() || !Self().IsHostileTo(**It)) { continue; }
        const float Distance = It->DistanceToSurface2D(Self().GetActorLocation());
        if (Distance < BestDistance) { BestDistance = Distance; Best = *It; }
    }
    return Best;
}

bool USkirmishAttackComponent::IsSightClear(const FVector& Eye, const FVector& Spot, const FCollisionQueryParams& Params, float MarginCm) const
{
    // The same segment a shot flies along, as thick as the shot, so it does not clip an edge the trace slipped past.
    FHitResult Hit;
    return !GetWorld()->SweepSingleByChannel(Hit, Eye, Spot, FQuat::Identity, ECC_Visibility,
        FCollisionShape::MakeSphere(ASkirmishProjectile::RadiusCm + MarginCm), Params);
}

ASkirmishCharacter* USkirmishAttackComponent::FindSeenEnemy(float WithinCm) const
{
    ASkirmishCharacter* Best = nullptr;
    float BestDistance = WithinCm;
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead() || !Self().IsHostileTo(**It) || !It->IsSeen()) { continue; }
        const float Distance = It->DistanceToSurface2D(Self().GetActorLocation());
        if (Distance <= BestDistance && CanSee(*It)) { BestDistance = Distance; Best = *It; }
    }
    return Best;
}

ASkirmishCharacter* USkirmishAttackComponent::NearestFoeInView(const FVector& From) const
{
    ASkirmishCharacter* Best = nullptr;
    double Nearest = TNumericLimits<double>::Max();
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead() || !Self().IsHostileTo(**It) || !It->IsSeen()) { continue; }
        const double Distance = FVector::DistSquared2D(From, It->GetActorLocation());
        if (Distance < Nearest) { Nearest = Distance; Best = *It; }
    }
    return Best;
}

bool USkirmishAttackComponent::CanSee(const ASkirmishCharacter* Enemy) const
{
    return GetWorld() && Enemy && IsSightClear(Self().GetEyeLocation(), Enemy->GetActorLocation(), Self().GetSightParams());
}

float USkirmishAttackComponent::AttackReachCm() const
{
    return FMath::Max(Self().GetReach().bShoots ? Self().GetReach().RangeCm : 0.f, Self().GetReach().MeleeCm);
}

ASkirmishCharacter* USkirmishAttackComponent::FindTarget(bool& bOutSeen, const FVector& From, float WithinCm) const
{
    bOutSeen = false;
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    TArray<TPair<float, ASkirmishCharacter*>, TInlineAllocator<16>> Enemies;
    for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
    {
        if (IsValid(*It) && !It->IsDead() && Self().IsHostileTo(**It) && It->IsSeen() && (WithinCm <= 0.f || It->DistanceToSurface2D(From) <= WithinCm))
        {
            Enemies.Emplace(It->DistanceToSurface2D(Self().GetActorLocation()), *It);
        }
    }
    if (Enemies.Num() == 0) { return nullptr; }
    Enemies.StableSort([](const TPair<float, ASkirmishCharacter*>& A, const TPair<float, ASkirmishCharacter*>& B) { return A.Key < B.Key; });
    const float ReachableCm = AttackReachCm() + Self().GetCapsuleComponent()->GetScaledCapsuleRadius();
    if (Enemies[0].Key <= ReachableCm)
    {
        const FVector Eye = Self().GetEyeLocation();
        const FCollisionQueryParams Params = Self().GetSightParams();
        for (const TPair<float, ASkirmishCharacter*>& Enemy : Enemies)
        {
            if (Enemy.Key > ReachableCm) { break; }
            if (IsSightClear(Eye, Enemy.Value->GetActorLocation(), Params))
            {
                bOutSeen = true;
                return Enemy.Value;
            }
        }
    }
    return Enemies[0].Value;
}

bool USkirmishAttackComponent::FindVantage(const ASkirmishCharacter& Target, FVector& OutSpot) const
{
    const UWorld* World = GetWorld();
    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    const FVector At = Self().GetActorLocation();
    const FVector Centre = Target.GetActorLocation();
    const double Radius = Self().GetCapsuleComponent()->GetScaledCapsuleRadius();
    const double HalfHeight = Self().GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // Spots on rings round the target, from touching it out to where it is now or the edge of reach, and round this
    // unit, for a step aside from whatever it is up against.
    const double TheirRadius = Target.GetCapsuleComponent()->GetScaledCapsuleRadius();
    const double Touching = TheirRadius + Radius + 10.0;
    const double InReach = FMath::Max(Touching, TheirRadius + Radius + 0.95 * AttackReachCm());
    const double Farthest = FMath::Clamp(FVector::Dist2D(At, Centre), Touching, InReach);

    TArray<FVector, TInlineAllocator<192>> Spots;
    for (const double Ring : { 1.0, 0.75, 0.5, 0.25 })
    {
        for (int32 i = 0; i < 16; ++i)
        {
            const FVector Out = FRotator(0.f, 22.5f * i, 0.f).Vector();
            Spots.Emplace(Centre.X + Out.X * FMath::Lerp(Touching, Farthest, Ring), Centre.Y + Out.Y * FMath::Lerp(Touching, Farthest, Ring), At.Z);
        }
    }
    for (int32 Ring = 1; Ring <= 8; ++Ring)
    {
        for (int32 i = 0; i < 16; ++i)
        {
            const FVector Spot = At + FRotator(0.f, 22.5f * i, 0.f).Vector() * (100.0 * Ring);
            if (FVector::Dist2D(Spot, Centre) <= InReach) { Spots.Add(Spot); }
        }
    }
    Spots.StableSort([At](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, At) < FVector::DistSquared2D(B, At); });

    const FCollisionQueryParams Sight = Self().GetSightParams();
    // Bodies move, so they do not stop the walk.
    FCollisionQueryParams Walk(SCENE_QUERY_STAT(SkirmishVantageWalk), false, &Self());
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It) { Walk.AddIgnoredActor(*It); }
    const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius - 2.0, HalfHeight - 5.0);
    // The nearest spot that sees with room to spare, else the nearest that sees at all.
    bool bNarrow = false;
    for (FVector Spot : Spots)
    {
        if (FailedVantages.ContainsByPredicate([&Spot](const FVector& Failed) { return FVector::Dist2D(Spot, Failed) < FailedVantageCm; })) { continue; }
        if (Map)
        {
            const FMapPathfinder& Paths = Map->GetPathfinder(Self().GetSide());
            const FVector2D P(Spot.X, Spot.Y);
            const FVector2D Beside(Centre.X, Centre.Y);
            if (!Paths.IsOpen(P, Self().GetMover()->PathClearance(), &Beside, 0.1)) { continue; }
            Spot.Z = Map->GroundPoint(P).Z + HalfHeight;
        }
        const FVector Eye = Spot + FVector(0.0, 0.0, 0.5 * HalfHeight);
        if (!IsSightClear(Eye, Centre, Sight)) { continue; }
        // Without a map there is no path finding, so the way there must be straight.
        FHitResult Hit;
        if (!Map && World->SweepSingleByChannel(Hit, At, Spot, FQuat::Identity, ECC_Pawn, Body, Walk)) { continue; }
        const bool bRoom = IsSightClear(Eye, Centre, Sight, VantageMarginCm);
        if (bRoom || !bNarrow) { OutSpot = Spot; }
        if (bRoom) { return true; }
        bNarrow = true;
    }
    return bNarrow;
}

FVector USkirmishAttackComponent::ApproachPoint(const ASkirmishCharacter& Target) const
{
    const FVector Centre = Target.GetActorLocation();
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return Centre; }
    const FMapPathfinder& Paths = Map->GetPathfinder(Self().GetSide());
    const FVector2D Middle(Centre.X, Centre.Y);
    const double Half = Target.GetCapsuleComponent()->GetScaledCapsuleRadius();
    // A little off the surface, and well within a melee unit's reach.
    const double Off = Self().GetCapsuleComponent()->GetScaledCapsuleRadius() + FMath::Clamp(0.5 * Self().GetReach().MeleeCm, 1.0, 15.0);
    const auto SpotToward = [Middle, Off, Half](const FVector2D& Local)
    {
        return Middle + Local.GetSafeNormal() * (Half + Off);
    };
    const auto IsOpen = [this, &Paths, &Middle](const FVector2D& Spot) { return Paths.IsOpen(Spot, Self().GetMover()->PathClearance(), &Middle, 0.1); };

    const FVector2D At(Self().GetActorLocation().X, Self().GetActorLocation().Y);
    FVector2D Best = SpotToward(At - Middle);
    if (!IsOpen(Best))
    {
        // Something else stands there: the nearest side that is free, if any.
        Best = Middle;
        double BestDistance = TNumericLimits<double>::Max();
        for (int32 i = 0; i < 16; ++i)
        {
            const FVector2D Spot = SpotToward(FVector2D(10.0 * Half, 0).GetRotated(22.5 * i));
            const double Distance = FVector2D::Distance(At, Spot);
            if (Distance < BestDistance && IsOpen(Spot))
            {
                Best = Spot;
                BestDistance = Distance;
            }
        }
    }
    return FVector(Best.X, Best.Y, Centre.Z);
}

void USkirmishAttackComponent::ResetApproach()
{
    bApproaching = false;
    bHasVantage = false;
    bGaveUp = false;
    FailedVantages.Reset();
}

bool USkirmishAttackComponent::TickAttack(float DeltaSeconds, bool bMayMove)
{
    if (!CanAttack()) { return false; }
    ASkirmishCharacter* Priority = GetPriorityTarget();
    const bool bFromSpot = !Priority && FireRule == EFireRule::FromSpot;
    // Its Group picks for it; an order to attack one figure still beats that.
    const bool bGroup = bUseGroupTarget && !Priority;
    ASkirmishCharacter* Picked = GroupTarget.Get();
    if (Picked && Picked->IsDead()) { Picked = nullptr; }
    // Which enemies the rule takes on, and from where that is measured.
    // A leash says how far from its own spot a melee figure may go; at none it does not move at all.
    const bool bLeashed = bFromSpot && LeashCentre.IsSet();
    const float StepOut = bLeashed ? LeashCm : Self().GetReach().SightCm;
    bMayMove &= !bLeashed || LeashCm > 0.f;
    const FVector From = bLeashed ? LeashCentre.GetValue() : Self().GetMover()->Post.Get(Self().GetActorLocation());
    const float Within = bFromSpot ? (Self().GetReach().bShoots ? 0.f : StepOut) : FireRule == EFireRule::Seek ? EngageCm : 0.f;
    bool bSeen = false;
    ASkirmishCharacter* Target = Priority ? Priority : bGroup ? Picked : FindTarget(bSeen, From, Within);
    if (!Target)
    {
        if (bGroup)
        {
            AttackTarget = nullptr;
            ResetApproach();
        }
        return bFromSpot && bMayMove && ReturnToPost(DeltaSeconds);
    }
    if (Priority || bGroup) { bSeen = CanSee(Target); }
    // Blind, stay with the target picked before: which one is closest changes as the unit moves.
    ASkirmishCharacter* Kept = AttackTarget.Get();
    if (!Priority && !bSeen && Kept && !Kept->IsDead() && Kept->IsSeen()
        && (bGroup ? Kept->GetGroupId() == Target->GetGroupId() : Within <= 0.f || Kept->DistanceToSurface2D(From) <= Within)
        && Kept->DistanceToSurface2D(Self().GetActorLocation()) < Target->DistanceToSurface2D(Self().GetActorLocation()) + SwitchTargetCm)
    {
        Target = Kept;
        if (bGroup) { bSeen = CanSee(Target); }
    }
    if (Kept != Target)
    {
        AttackTarget = Target;
        bHasVantage = false;
        bGaveUp = false;
        FailedVantages.Reset();
    }

    // Gap between the edge of this body and the edge of the block.
    const float Gap = FMath::Max(0.f, Target->DistanceToSurface2D(Self().GetActorLocation()) - Self().GetCapsuleComponent()->GetScaledCapsuleRadius());
    const FVector ToTarget = Target->GetActorLocation() - Self().GetActorLocation();
    // Ordered to attack, a figure that hits harder by hand does not stop to shoot.
    const bool bWalkIn = bMayMove && !Self().GetReach().bPrefersShooting
        && (bFromSpot ? bGroup && bMayLeavePost : Priority || FireRule == EFireRule::Seek);
    const bool bCanShoot = bSeen && Self().GetReach().bShoots && !bWalkIn && Gap <= Self().GetReach().RangeCm && Gap > Self().GetReach().MeleeCm;
    const bool bCanHit = bSeen && Gap <= Self().GetReach().MeleeCm;

    if (bCanShoot || bCanHit || (bGroup && bGroupCanStrike))
    {
        // The blow lands a while after the swing starts, so a melee unit keeps beside a target that walks, a defender
        // only as far as it goes from its spot.
        const FVector TargetVelocity(Target->GetVelocity().X, Target->GetVelocity().Y, 0.f);
        const bool bKeepUp = bMayMove && bCanHit && !bCanShoot && TargetVelocity.SizeSquared() > 100.f
            && (!bFromSpot || FVector::Dist2D(Self().GetActorLocation(), From) < StepOut);
        // Stop where it saw the target: sliding on could put a corner in the way again.
        if (bApproaching && !bKeepUp) { Self().GetCharacterMovement()->StopMovementImmediately(); }
        ResetApproach();
        bAiming = true;
        if (bFromSpot && bMayMove) { TakePost(); }
        if (bKeepUp)
        {
            bLeftPost |= bFromSpot;
            Self().AddMovementInput(TargetVelocity.GetSafeNormal(), FMath::Min(1.f, TargetVelocity.Size() / FMath::Max(Self().GetCharacterMovement()->MaxWalkSpeed, 1.f)));
        }
        Self().GetMover()->ClearFacing();
        // Just stopped, it has no velocity to read a heading from: the formation would swing round to yaw 0.
        if (Self().IsWalking() && !Self().GetVelocity().IsNearlyZero()) { Self().GetMover()->AimedYaw = Self().GetVelocity().Rotation().Yaw; }
        else if (!Self().GetMover()->AimedYaw.IsSet()) { Self().GetMover()->AimedYaw = Self().GetActorRotation().Yaw; }
        // In reach: stop, face the block and attack on the timer.
        FRotator Facing = Self().GetActorRotation();
        Facing.Yaw = FMath::RInterpConstantTo(Facing, FRotator(0.f, ToTarget.Rotation().Yaw, 0.f), DeltaSeconds, 540.f).Yaw;
        Self().SetActorRotation(Facing);
        return bMayMove;
    }
    // Under FromSpot the Group says who leaves their spot; on its own a ranged unit never does.
    if (!bMayMove || (bFromSpot && (bGroup ? !bMayLeavePost : Self().GetReach().bShoots)))
    {
        ResetApproach();
        return bFromSpot && bMayMove && ReturnToPost(DeltaSeconds);
    }

    // Out of reach or out of sight: walk toward the block.
    if (bFromSpot)
    {
        TakePost();
        bLeftPost = true;
    }
    Self().GetMover()->ClearFacing();
    const FVector At = Self().GetActorLocation();
    if (bGaveUp)
    {
        GaveUpSeconds += DeltaSeconds;
        if (GaveUpSeconds < GaveUpRetrySeconds && FVector::Dist2D(At, GaveUpAt) < GaveUpMovedCm
            && FVector::Dist2D(Target->GetActorLocation(), GaveUpTargetAt) < GaveUpMovedCm)
        {
            return true;
        }
        ResetApproach();
    }
    bool bSearch = bHasVantage && FVector::Dist2D(At, Vantage) < VantageReachedCm;
    StuckSeconds += DeltaSeconds;
    if (!bApproaching || StuckSeconds >= StuckCheckSeconds)
    {
        bSearch |= bApproaching && FVector::Dist2D(At, StuckFrom) < StuckCm;
        bApproaching = true;
        StuckFrom = At;
        StuckSeconds = 0.f;
    }
    if (bSearch)
    {
        if (bHasVantage) { FailedVantages.Add(Vantage); }
        bHasVantage = FindVantage(*Target, Vantage);
        ++VantageSearches;
        Self().GetMover()->Repath();
        if (!bHasVantage)
        {
            bGaveUp = true;
            GaveUpSeconds = 0.f;
            GaveUpAt = At;
            GaveUpTargetAt = Target->GetActorLocation();
            Self().GetCharacterMovement()->StopMovementImmediately();
            // Nowhere to attack it from: the order is over and the fire rule takes over.
            if (Priority) { SetPriorityTarget(nullptr); }
            return true;
        }
    }
    const FVector Steer = Self().GetMover()->SteerPoint(bHasVantage ? Vantage : ApproachPoint(*Target), DeltaSeconds, Target);
    // Ease in to a vantage spot, so as to stop on it.
    const float Pace = bHasVantage ? FMath::Clamp(static_cast<float>(FVector::Dist2D(At, Vantage)) / 100.f, 0.5f, 1.f) : 1.f;
    Self().AddMovementInput(FVector(Steer.X - At.X, Steer.Y - At.Y, 0.f).GetSafeNormal(), Pace);
    return true;
}

void USkirmishAttackComponent::DropPost()
{
    Self().GetMover()->Post.Reset();
    bLeftPost = false;
}

void USkirmishAttackComponent::TakePost()
{
    if (Self().GetMover()->Post.IsSet()) { return; }
    Self().GetMover()->Post = Self().GetActorLocation();
    Self().GetMover()->PostYaw = Self().GetMover()->GetFacingYaw().Get(Self().GetActorRotation().Yaw);
}

bool USkirmishAttackComponent::ReturnToPost(float DeltaSeconds)
{
    if (!Self().GetMover()->Post.IsSet()) { return false; }
    const FVector At = Self().GetActorLocation();
    FVector Goal = Self().GetMover()->Post.GetValue();
    if (const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld()))
    {
        const FVector2D Open = Map->GetPathfinder(Self().GetSide()).NearestOpen(FVector2D(Goal.X, Goal.Y), Self().GetMover()->PathClearance());
        Goal.X = Open.X;
        Goal.Y = Open.Y;
    }
    const float Distance = FVector::Dist2D(At, Goal);
    if (Distance > PostReachedCm)
    {
        Self().GetMover()->ClearFacing();
        const FVector Steer = Self().GetMover()->SteerPoint(Goal, DeltaSeconds);
        Self().AddMovementInput(FVector(Steer.X - At.X, Steer.Y - At.Y, 0.f).GetSafeNormal(), FMath::Clamp(Distance / 150.f, 0.25f, 1.f));
        return true;
    }
    Self().GetMover()->HoldFacing(Self().GetMover()->PostYaw);
    DropPost();
    return false;
}

void USkirmishAttackComponent::NoteAttack(ASkirmishCharacter* Enemy)
{
    AttackedEnemy = Enemy;
    AttackedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

ASkirmishCharacter* USkirmishAttackComponent::GetAttackedEnemy() const
{
    ASkirmishCharacter* Enemy = AttackedEnemy.Get();
    return Enemy && !Enemy->IsDead() ? Enemy : nullptr;
}

void USkirmishAttackComponent::SetFireRule(EFireRule Rule, float InEngageCm)
{
    FireRule = Rule;
    EngageCm = InEngageCm;
    bUseGroupTarget = false;
    GroupTarget = nullptr;
    AttackTarget = nullptr;
    ResetApproach();
    DropPost();
}

void USkirmishAttackComponent::SetGroupTarget(ASkirmishCharacter* Target, bool bInGroupCanStrike, bool bInMayLeavePost)
{
    bUseGroupTarget = true;
    GroupTarget = Target;
    bGroupCanStrike = bInGroupCanStrike;
    bMayLeavePost = bInMayLeavePost;
}

void USkirmishAttackComponent::SetPriorityTarget(ASkirmishCharacter* Target)
{
    if (!Target && !bHasPriority) { return; }
    if (Target) { Self().GetMover()->ClearMoveOrder(); }
    PriorityTarget = Target;
    if (Target) { Self().GetMover()->ClearFacing(); DropPost(); }
    bHasPriority = Target != nullptr;
    AttackTarget = nullptr;
    ResetApproach();
}

ASkirmishCharacter* USkirmishAttackComponent::GetPriorityTarget() const
{
    ASkirmishCharacter* Target = PriorityTarget.Get();
    return Target && !Target->IsDead() ? Target : nullptr;
}

// A new move order beats whatever else had the body.
void USkirmishAttackComponent::LetGo()
{
    bHasPriority = false;
    PriorityTarget = nullptr;
    AttackTarget = nullptr;
    ResetApproach();
    DropPost();
}
