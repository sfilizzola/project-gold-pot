#include "SandboxDummy.h"
#include "EngineUtils.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "SandboxEnemy.h"
#include "SandboxProjectile.h"
#include "SkirmishTeamSettings.h"
#include "Engine/World.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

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
    // An approach that gets less far than this in this long looks for another way to see.
    constexpr float StuckCheckSeconds = 0.5f;
    constexpr double StuckCm = 30.0;
    constexpr double VantageReachedCm = 5.0;
    constexpr double PostReachedCm = 20.0;
    // A defending follower this near its formation spot has formed up.
    constexpr double SpotReachedCm = 30.0;
    constexpr float VantageMarginCm = 30.f;
    constexpr float GaveUpRetrySeconds = 10.f;
    constexpr double GaveUpMovedCm = 50.0;
    // A blind target is kept unless another is this much closer.
    constexpr float SwitchTargetCm = 200.f;
    // A spot this near one that did not work out is not tried again.
    constexpr double FailedVantageCm = 100.0;
}

ASandboxDummy::ASandboxDummy()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
    // Characters never push a camera in: a follower behind the controlled body would yank the view.
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
    // Medium baseline. ApplySize replaces these with the size's real stats.
    GetCharacterMovement()->MaxWalkSpeed = 450.f;
    Stats = FSkirmishRules().MediumGroup.Stats;
    HitPoints = Stats.HitPoints;
    // Dummies the player is not possessing still need to fall, settle and walk (follow mode).
    GetCharacterMovement()->bRunPhysicsWithNoController = true;
    // Jump peaks at about 1.3 m (v^2 / 2g with g = 980). Crouching shrinks the capsule from 96 to 60 cm half height.
    GetCharacterMovement()->JumpZVelocity = 500.f;
    GetCharacterMovement()->AirControl = 0.3f;
    GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(60.f);
    GetCharacterMovement()->MaxWalkSpeedCrouched = 200.f;

    // The Stickman is about 180 cm tall, stands on Z = 0 and faces +Y, so it is turned to face the actor's +X.
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Stickman(TEXT(
        "/Game/Fab/Free_Pack_-_Stickman__Rigged_/free_pack_stick_man_rigged/SkeletalMeshes/free_pack_stick_man_rigged.free_pack_stick_man_rigged"));
    USkeletalMeshComponent* Body = GetMesh();
    if (Stickman.Succeeded()) { Body->SetSkeletalMesh(Stickman.Object); }
    Body->SetRelativeLocation(FVector(0, 0, -96));
    Body->SetRelativeRotation(FRotator(0, -90, 0));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetGenerateOverlapEvents(false);
    // Clips come from scripts/create_stickman_anims.py, the blueprint that blends them from create_stickman_animbp.py.
    static ConstructorHelpers::FClassFinder<UAnimInstance> Blueprint(TEXT("/Game/Characters/Stickman/ABP_Stickman"));
    if (Blueprint.Succeeded()) { AnimClass = Blueprint.Class; }
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Stickman/A_Stickman_Idle.A_Stickman_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Melee(TEXT("/Game/Characters/Stickman/A_Stickman_Melee.A_Stickman_Melee"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Shoot(TEXT("/Game/Characters/Stickman/A_Stickman_Shoot.A_Stickman_Shoot"));
    if (Idle.Succeeded()) { IdleAnim = Idle.Object; }
    if (Melee.Succeeded()) { MeleeAnim = Melee.Object; }
    if (Shoot.Succeeded()) { ShootAnim = Shoot.Object; }

    CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    CameraArm->SetRelativeLocation(FVector(0, 0, 60));
    CameraArm->TargetArmLength = 400.f;
    CameraArm->bUsePawnControlRotation = true;
    // A little lag makes the camera trail the group, so it moves like a body rather than a rail.
    CameraArm->bEnableCameraLag = true;
    CameraArm->CameraLagSpeed = 7.f;
    CameraArm->CameraLagMaxDistance = 250.f;
    CameraArm->bDoCollisionTest = true;
    CameraArm->ProbeSize = 12.f;
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
}

ASandboxBerserker::ASandboxBerserker()
{
    bStickman = false;
    // The imported 149 cm body stands at Z=0 and faces +Y, like the Stickman.
    constexpr float HalfHeight = 75.f;
    GetCapsuleComponent()->InitCapsuleSize(42.f, HalfHeight);
    GetCharacterMovement()->SetCrouchedHalfHeight(66.f);
    CameraArm->SetRelativeLocation(FVector(0, 0, 45));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Characters/Dwarves/Berserker/SK_Berserker.SK_Berserker"));
    static ConstructorHelpers::FClassFinder<UAnimInstance> Blueprint(TEXT("/Game/Characters/Dwarves/Berserker/ABP_Berserker"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Axe(TEXT("/Game/Characters/Dwarves/Berserker/A_Berserker_Axe.A_Berserker_Axe"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Throw(TEXT("/Game/Characters/Dwarves/Berserker/A_Berserker_Throw.A_Berserker_Throw"));
    GetMesh()->SetSkeletalMesh(Body.Object);
    GetMesh()->SetRelativeLocation(FVector(0, 0, -HalfHeight));
    AnimClass = Blueprint.Class;
    IdleAnim = Axe.Object; // The first pose of the chop is the ready stance.
    MeleeAnim = Axe.Object;
    ShootAnim = Throw.Object;
}

void ASandboxDummy::BeginPlay()
{
    Super::BeginPlay();
    bWalking = false;
    if (AnimClass) { GetMesh()->SetAnimInstanceClass(AnimClass); }
}

ESandboxGait ASandboxDummy::GetGait() const
{
    if (bWalking) { return UsesJog() ? ESandboxGait::Jog : ESandboxGait::Walk; }
    return IsGuarding() && !IsPlayerControlled() ? ESandboxGait::Guard : ESandboxGait::Idle;
}

void ASandboxDummy::Strike()
{
    ASandboxEnemy* Target = PendingStrike.Get();
    PendingStrike.Reset();
    if (!Target || Target->IsDead() || HitPoints <= 0 || IsActorBeingDestroyed()) { return; }
    const float Gap = FMath::Max(0.f, Target->DistanceToSurface2D(GetActorLocation()) - GetCapsuleComponent()->GetScaledCapsuleRadius());
    if (Gap <= Stats.MeleeReachCm) { Target->ApplyHit(Stats.MeleeDamage); }
}

FString ASandboxDummy::GetAnimName() const
{
    if (AttackAnimRemaining > 0.f && CurrentAttack) { return CurrentAttack == MeleeAnim ? TEXT("Melee") : TEXT("Shoot"); }
    const ESandboxGait Gait = GetGait();
    return Gait == ESandboxGait::Guard ? TEXT("Defend") : Gait == ESandboxGait::Idle ? TEXT("Idle") : TEXT("Walk");
}

void ASandboxDummy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Speed = GetVelocity().Size2D();
    const bool bShouldWalk = Speed > 10.f;
    USkeletalMeshComponent* Body = GetMesh();
    bWalking = bShouldWalk;
    // Walking on without a target: the body points the way it goes again.
    if (bWalking && !bAiming) { AimedFromYaw.Reset(); }
    bAiming = false;
    if (AttackAnimRemaining > 0.f) { AttackAnimRemaining -= DeltaSeconds; }
    AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaSeconds);
    TickHandAim(DeltaSeconds);
    if (bHasPriority && !GetPriorityTarget()) { SetPriorityTarget(nullptr); }
    RefreshPosture();
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    SetTerrainFactor(Map ? Map->SpeedFactorAt(GetActorLocation()) : 1.f);
    if (!FollowTarget && SpeedBoost != 1.f) { SpeedBoost = 1.f; ApplyWalkSpeed(); }
    const bool bFromSpot = !bHasPriority && FireRule == EFireRule::FromSpot;
    // Walking with the player or under a move order, so it has no spot of its own.
    const bool bMarching = bHasMoveOrder || IsPlayerControlled()
        || (FollowTarget && (FollowTarget->IsPlayerControlled() || FollowTarget->HasMoveOrder()));
    if (bMarching) { DropPost(); }
    // A defending follower forms up before it holds: until then it fires on the way, like one that is marching.
    // A follower shoots from its formation spot: it keeps after its leader and never holds or leaves a spot to fight.
    const bool bTrailing = Posture == EGroupOrder::Follow;
    const bool bHeldMember = bFromSpot && !bTrailing && !bMarching && IsFormationMember();
    TOptional<FVector> HeldSpot;
    if (bHeldMember && !Post.IsSet()) { HeldSpot = FormationSpot(true); }
    const bool bFormingUp = HeldSpot.IsSet() && FVector::Dist2D(GetActorLocation(), HeldSpot.GetValue()) > SpotReachedCm;
    const bool bMayMove = bHasPriority ? !IsFormationMember() : bFromSpot ? !bTrailing && !bMarching && !bFormingUp : FollowTarget == nullptr;
    if (bHasMoveOrder)
    {
        const FVector ToGoal = FVector(MoveGoal.X - GetActorLocation().X, MoveGoal.Y - GetActorLocation().Y, 0.f);
        const float Distance = ToGoal.Size();
        if (Distance > ArrivedCm)
        {
            AsideSeconds -= DeltaSeconds;
            if (Aside.IsSet() && (AsideSeconds <= 0.f || FVector2D::Distance(Aside.GetValue(), FVector2D(GetActorLocation())) < PostReachedCm)) { Aside.Reset(); }
            const FVector Steer = Aside.IsSet() ? FVector(Aside.GetValue(), MoveGoal.Z) : SteerPoint(MoveGoal, DeltaSeconds);
            const FVector Direction = FVector(Steer.X - GetActorLocation().X, Steer.Y - GetActorLocation().Y, 0.f).GetSafeNormal();
            AddMovementInput(Direction, FMath::Clamp(Distance / 150.f, 0.25f, 1.f));
            // Only a generated map has places a unit cannot get to.
            if (Map)
            {
                ProgressSeconds += DeltaSeconds;
                if (ProgressSeconds >= GiveUpSeconds)
                {
                    const FVector2D At(GetActorLocation().X, GetActorLocation().Y);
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
    }
    // A priority attack also takes an anchor away from the group it follows; members keep their formation spot.
    else if ((bHasPriority || FireRule != EFireRule::None) && !IsPlayerControlled()
        && TickAttack(DeltaSeconds, bMayMove))
    {
        // An anchor pulled off a follow drops its catch-up pace.
        if ((bFromSpot || !IsFormationMember()) && SpeedBoost != 1.f) { SpeedBoost = 1.f; ApplyWalkSpeed(); }
        // Steering toward (or standing at) an enemy: the attack logic has the body.
    }
    else if (FollowTarget)
    {
        // Hold a spot beside and behind the leader. The desired velocity is the leader's own velocity (feed-forward, so
        // matching its pace takes no lag) plus a correction toward the spot; a catch-up boost covers a big gap.
        const FVector Spot = HeldSpot.IsSet() ? HeldSpot.GetValue() : FormationSpot(bHeldMember);
        const FVector Steer = SteerPoint(Spot, DeltaSeconds);
        const FVector ToSpot = FVector(Spot.X - GetActorLocation().X, Spot.Y - GetActorLocation().Y, 0.f);
        const float Distance = ToSpot.Size();
        // A defending anchor that steps out and back is not taking the group with it.
        const FVector LeaderVelocity = bHeldMember && FollowTarget->Post.IsSet() ? FVector::ZeroVector
            : FVector(FollowTarget->GetVelocity().X, FollowTarget->GetVelocity().Y, 0.f);
        const float Boost = Distance > 120.f ? 1.3f : 1.f;
        if (Boost != SpeedBoost) { SpeedBoost = Boost; ApplyWalkSpeed(); }
        const float MaxSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, 1.f);
        FVector Desired = LeaderVelocity + (Distance > 20.f ? ToSpot * 3.f : FVector::ZeroVector);
        // Something is in the way: walk to the next waypoint instead.
        if (FVector::Dist2D(Steer, Spot) > 1.f) { Desired = FVector(Steer.X - GetActorLocation().X, Steer.Y - GetActorLocation().Y, 0.f).GetSafeNormal() * MaxSpeed; }
        if (Distance <= 20.f && LeaderVelocity.SizeSquared() < 25.f) { Desired = FVector::ZeroVector; }
        const float DesiredSpeed = Desired.Size();
        // A facing held from an order ends when a followed group moves off; a member takes its anchor's.
        if (DesiredSpeed > 5.f && !IsFormationMember()) { ClearFacing(); }
        if (DesiredSpeed > 5.f) { AddMovementInput(Desired / DesiredSpeed, FMath::Min(DesiredSpeed / MaxSpeed, 1.f)); }
    }
    TurnToFacing(DeltaSeconds);
}

// A bigger body takes longer strides, so the same speed needs fewer of them.
float ASandboxDummy::GaitPlayRate(float SpeedCmPerSecond, float InBodyScale, bool bJog)
{
    return FMath::Clamp(SpeedCmPerSecond / ((bJog ? JogClipSpeed : WalkClipSpeed) * InBodyScale), 0.3f, 4.f);
}

ASandboxEnemy* ASandboxDummy::FindClosestEnemy() const
{
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    ASandboxEnemy* Best = nullptr;
    float BestDistance = TNumericLimits<float>::Max();
    for (TActorIterator<ASandboxEnemy> It(World); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead()) { continue; }
        const float Distance = It->DistanceToSurface2D(GetActorLocation());
        if (Distance < BestDistance) { BestDistance = Distance; Best = *It; }
    }
    return Best;
}

FVector ASandboxDummy::EyeLocation() const
{
    return GetActorLocation() + FVector(0.f, 0.f, 0.5f * GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FCollisionQueryParams ASandboxDummy::SightParams() const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SandboxSight), false, this);
    for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It) { Params.AddIgnoredActor(*It); }
    return Params;
}

bool ASandboxDummy::IsSightClear(const FVector& Eye, const FVector& Spot, const FCollisionQueryParams& Params, float MarginCm) const
{
    // The same segment a shot flies along, as thick as the shot, so it does not clip an edge the trace slipped past.
    FHitResult Hit;
    return !GetWorld()->SweepSingleByChannel(Hit, Eye, Spot, FQuat::Identity, ECC_Visibility,
        FCollisionShape::MakeSphere(ASandboxProjectile::RadiusCm + MarginCm), Params);
}

ASandboxEnemy* ASandboxDummy::FindSeenEnemy(float WithinCm) const
{
    ASandboxEnemy* Best = nullptr;
    float BestDistance = WithinCm;
    for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || It->IsDead()) { continue; }
        const float Distance = It->DistanceToSurface2D(GetActorLocation());
        if (Distance <= BestDistance && CanSee(*It)) { BestDistance = Distance; Best = *It; }
    }
    return Best;
}

bool ASandboxDummy::CanSee(const ASandboxEnemy* Enemy) const
{
    return GetWorld() && Enemy && IsSightClear(EyeLocation(), Enemy->GetActorLocation(), SightParams());
}

float ASandboxDummy::AttackReachCm() const
{
    return FMath::Max(Stats.bRangedEnabled ? Stats.RangedRangeCm : 0.f, Stats.bMeleeEnabled ? Stats.MeleeReachCm : 0.f);
}

ASandboxEnemy* ASandboxDummy::FindTarget(bool& bOutSeen, const FVector& From, float WithinCm) const
{
    bOutSeen = false;
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    TArray<TPair<float, ASandboxEnemy*>, TInlineAllocator<16>> Enemies;
    for (TActorIterator<ASandboxEnemy> It(World); It; ++It)
    {
        if (IsValid(*It) && !It->IsDead() && (WithinCm <= 0.f || It->DistanceToSurface2D(From) <= WithinCm))
        {
            Enemies.Emplace(It->DistanceToSurface2D(GetActorLocation()), *It);
        }
    }
    if (Enemies.Num() == 0) { return nullptr; }
    Enemies.StableSort([](const TPair<float, ASandboxEnemy*>& A, const TPair<float, ASandboxEnemy*>& B) { return A.Key < B.Key; });
    const float Reach = AttackReachCm() + GetCapsuleComponent()->GetScaledCapsuleRadius();
    if (Enemies[0].Key <= Reach)
    {
        const FVector Eye = EyeLocation();
        const FCollisionQueryParams Params = SightParams();
        for (const TPair<float, ASandboxEnemy*>& Enemy : Enemies)
        {
            if (Enemy.Key > Reach) { break; }
            if (IsSightClear(Eye, Enemy.Value->GetActorLocation(), Params))
            {
                bOutSeen = true;
                return Enemy.Value;
            }
        }
    }
    return Enemies[0].Value;
}

bool ASandboxDummy::FindVantage(const ASandboxEnemy& Target, FVector& OutSpot) const
{
    const UWorld* World = GetWorld();
    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    const FVector At = GetActorLocation();
    const FVector Centre = Target.GetActorLocation();
    const double Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
    const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // Spots on rings round the block, from touching it out to where it is now or the edge of reach, and round this
    // unit, for a step aside from whatever it is up against.
    const double Touching = ASandboxEnemy::BlockSizeCm * 0.5 + Radius + 10.0;
    const double InReach = FMath::Max(Touching, ASandboxEnemy::BlockSizeCm * 0.5 + Radius + 0.95 * AttackReachCm());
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

    const FCollisionQueryParams Sight = SightParams();
    // Enemy blocks stop the walk; teammates move, so they do not.
    FCollisionQueryParams Walk(SCENE_QUERY_STAT(SandboxVantageWalk), false, this);
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It) { Walk.AddIgnoredActor(*It); }
    const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius - 2.0, HalfHeight - 5.0);
    // The nearest spot that sees with room to spare, else the nearest that sees at all.
    bool bNarrow = false;
    for (FVector Spot : Spots)
    {
        if (FailedVantages.ContainsByPredicate([&Spot](const FVector& Failed) { return FVector::Dist2D(Spot, Failed) < FailedVantageCm; })) { continue; }
        if (Map)
        {
            const FMapPathfinder& Paths = Map->GetPathfinder();
            const FVector2D P(Spot.X, Spot.Y);
            const FVector2D Beside(Centre.X, Centre.Y);
            if (!Paths.NearestOpen(P, PathClearance(), &Beside).Equals(P, 0.1)) { continue; }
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

FVector ASandboxDummy::ApproachPoint(const ASandboxEnemy& Target) const
{
    const FVector Centre = Target.GetActorLocation();
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return Centre; }
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const FVector2D Middle(Centre.X, Centre.Y);
    constexpr double Half = 0.5 * ASandboxEnemy::BlockSizeCm;
    // A little off the surface, and well within a melee unit's reach.
    const double Off = GetCapsuleComponent()->GetScaledCapsuleRadius() + (Stats.bMeleeEnabled ? FMath::Clamp(0.5 * Stats.MeleeReachCm, 1.0, 15.0) : 15.0);
    const auto SpotToward = [Middle, Off](const FVector2D& Local)
    {
        const FVector2D Surface(FMath::Clamp(Local.X, -Half, Half), FMath::Clamp(Local.Y, -Half, Half));
        return Middle + Surface + (Local - Surface).GetSafeNormal() * Off;
    };
    const auto IsOpen = [this, &Paths, &Middle](const FVector2D& Spot) { return Paths.NearestOpen(Spot, PathClearance(), &Middle).Equals(Spot, 0.1); };

    const FVector2D At(GetActorLocation().X, GetActorLocation().Y);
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

void ASandboxDummy::ResetApproach()
{
    bApproaching = false;
    bHasVantage = false;
    bGaveUp = false;
    FailedVantages.Reset();
}

bool ASandboxDummy::TickAttack(float DeltaSeconds, bool bMayMove)
{
    if (!Stats.bRangedEnabled && !Stats.bMeleeEnabled) { return false; }
    ASandboxEnemy* Priority = GetPriorityTarget();
    const bool bFromSpot = !Priority && FireRule == EFireRule::FromSpot;
    // Which enemies the rule takes on, and from where that is measured.
    const FVector From = Post.Get(GetActorLocation());
    const float Within = bFromSpot ? (Stats.bRangedEnabled ? 0.f : DefendReachCm) : FireRule == EFireRule::Seek ? EngageCm : 0.f;
    bool bSeen = false;
    ASandboxEnemy* Target = Priority ? Priority : FindTarget(bSeen, From, Within);
    if (!Target) { return bFromSpot && bMayMove && ReturnToPost(DeltaSeconds); }
    if (Priority) { bSeen = CanSee(Priority); }
    // Blind, stay with the target picked before: which one is closest changes as the unit moves.
    ASandboxEnemy* Kept = AttackTarget.Get();
    if (!Priority && !bSeen && Kept && !Kept->IsDead() && (Within <= 0.f || Kept->DistanceToSurface2D(From) <= Within)
        && Kept->DistanceToSurface2D(GetActorLocation()) < Target->DistanceToSurface2D(GetActorLocation()) + SwitchTargetCm)
    {
        Target = Kept;
    }
    if (Kept != Target)
    {
        AttackTarget = Target;
        bHasVantage = false;
        bGaveUp = false;
        FailedVantages.Reset();
    }

    // Gap between the edge of this body and the edge of the block.
    const float Gap = FMath::Max(0.f, Target->DistanceToSurface2D(GetActorLocation()) - GetCapsuleComponent()->GetScaledCapsuleRadius());
    const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
    const bool bCanShoot = bSeen && Stats.bRangedEnabled && Gap <= Stats.RangedRangeCm;
    const bool bCanHit = bSeen && Stats.bMeleeEnabled && Gap <= Stats.MeleeReachCm;

    if (bCanShoot || bCanHit)
    {
        // The blow lands a while after the swing starts, so a melee unit keeps beside a target that walks, a defender
        // only as far as it goes from its spot.
        const FVector TargetVelocity(Target->GetVelocity().X, Target->GetVelocity().Y, 0.f);
        const bool bKeepUp = bMayMove && !bCanShoot && TargetVelocity.SizeSquared() > 100.f
            && (!bFromSpot || FVector::Dist2D(GetActorLocation(), From) < DefendReachCm);
        // Stop where it saw the target: sliding on could put a corner in the way again.
        if (bApproaching && !bKeepUp) { GetCharacterMovement()->StopMovementImmediately(); }
        ResetApproach();
        bAiming = true;
        if (bFromSpot && bMayMove) { TakePost(); }
        if (bKeepUp)
        {
            bLeftPost |= bFromSpot;
            AddMovementInput(TargetVelocity.GetSafeNormal(), FMath::Min(1.f, TargetVelocity.Size() / FMath::Max(GetCharacterMovement()->MaxWalkSpeed, 1.f)));
        }
        ClearFacing();
        if (bWalking) { AimedFromYaw = GetVelocity().Rotation().Yaw; }
        else if (!AimedFromYaw.IsSet()) { AimedFromYaw = GetActorRotation().Yaw; }
        // In reach: stop, face the block and attack on the timer.
        FRotator Facing = GetActorRotation();
        Facing.Yaw = FMath::RInterpConstantTo(Facing, FRotator(0.f, ToTarget.Rotation().Yaw, 0.f), DeltaSeconds, 540.f).Yaw;
        SetActorRotation(Facing);
        // A shot that would meet something on its way to where the target is going waits.
        if (AttackCooldown <= 0.f && (!bCanShoot || TargetVelocity.IsNearlyZero() || IsSightClear(EyeLocation(), LeadPoint(*Target), SightParams())))
        {
            if (bCanShoot) { FireAt(Target); }
            else { Swing(Target, false); }
            AttackCooldown = Stats.AttackIntervalSeconds;
        }
        return bMayMove;
    }
    // Ranged units do not leave their spot under FromSpot.
    if (!bMayMove || (bFromSpot && Stats.bRangedEnabled))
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
    ClearFacing();
    const FVector At = GetActorLocation();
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
        RepathIn = 0.f;
        if (!bHasVantage)
        {
            bGaveUp = true;
            GaveUpSeconds = 0.f;
            GaveUpAt = At;
            GaveUpTargetAt = Target->GetActorLocation();
            GetCharacterMovement()->StopMovementImmediately();
            // Nowhere to attack it from: the order is over and the fire rule takes over.
            if (Priority) { SetPriorityTarget(nullptr); }
            return true;
        }
    }
    const FVector Steer = SteerPoint(bHasVantage ? Vantage : ApproachPoint(*Target), DeltaSeconds, Target);
    // Ease in to a vantage spot, so as to stop on it.
    const float Pace = bHasVantage ? FMath::Clamp(static_cast<float>(FVector::Dist2D(At, Vantage)) / 100.f, 0.5f, 1.f) : 1.f;
    AddMovementInput(FVector(Steer.X - At.X, Steer.Y - At.Y, 0.f).GetSafeNormal(), Pace);
    return true;
}

void ASandboxDummy::TakePost()
{
    if (Post.IsSet()) { return; }
    Post = GetActorLocation();
    PostYaw = FacingYaw.Get(GetActorRotation().Yaw);
}

bool ASandboxDummy::ReturnToPost(float DeltaSeconds)
{
    if (!Post.IsSet()) { return false; }
    const FVector At = GetActorLocation();
    FVector Goal = Post.GetValue();
    if (const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld()))
    {
        const FVector2D Open = Map->GetPathfinder().NearestOpen(FVector2D(Goal.X, Goal.Y), PathClearance());
        Goal.X = Open.X;
        Goal.Y = Open.Y;
    }
    const float Distance = FVector::Dist2D(At, Goal);
    if (Distance > PostReachedCm)
    {
        ClearFacing();
        const FVector Steer = SteerPoint(Goal, DeltaSeconds);
        AddMovementInput(FVector(Steer.X - At.X, Steer.Y - At.Y, 0.f).GetSafeNormal(), FMath::Clamp(Distance / 150.f, 0.25f, 1.f));
        return true;
    }
    FacingYaw = PostYaw;
    DropPost();
    return false;
}

float ASandboxDummy::PathClearance() const
{
    return GetCapsuleComponent()->GetScaledCapsuleRadius() + FMapPathfinder::MarginCm;
}

TArray<FVector2D> ASandboxDummy::GetRouteCorners() const
{
    return bHasMoveOrder && bOnPath ? TArray<FVector2D>(Path.GetData(), Path.Num() - 1) : TArray<FVector2D>();
}

FVector ASandboxDummy::SteerPoint(const FVector& Goal, float DeltaSeconds, const ASandboxEnemy* Beside)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return Goal; }
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const float Clearance = PathClearance();
    const FVector2D At(GetActorLocation().X, GetActorLocation().Y);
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

FVector ASandboxDummy::FormationSpot(bool bHeld)
{
    const ASandboxDummy& Leader = *FollowTarget;
    const FVector Centre = bHeld ? Leader.Post.Get(Leader.GetActorLocation()) : Leader.GetActorLocation();
    const float Turned = Leader.GetFormationYaw().Get(Leader.GetActorRotation().Yaw);
    const float Yaw = !bHeld ? Turned : Leader.Post.IsSet() ? Leader.PostYaw : Leader.FacingYaw.Get(Turned);
    FVector Spot = Centre + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(FollowOffset.X, FollowOffset.Y, 0.f));
    if (const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld()))
    {
        const FVector2D Open = ResolveFollowSpot(Map->GetPathfinder(), FVector2D(Spot.X, Spot.Y));
        Spot.X = Open.X;
        Spot.Y = Open.Y;
    }
    return Spot;
}

// A follower keeps its formation spot wherever a unit can stand on it. Spots inside a blocker's clearance or off the
// map move, and many would move to the same face, so a moved spot keeps off its leader, off units that are not
// following anyone, off the spots that stayed, and off moved spots ahead of it in one fixed order (which keeps two
// from dodging each other in turn).
FVector2D ASandboxDummy::ResolveFollowSpot(const FMapPathfinder& Paths, const FVector2D& Wanted)
{
    bFollowSpotMoved = Paths.GapCm(Wanted) < PathClearance() - 0.5f;
    bHasFollowSpot = true;
    FollowSpot = Wanted;
    if (!bFollowSpotMoved) { return FollowSpot; }

    const double Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
    const auto Apart = [Radius](const ASandboxDummy* Other) { return Radius + Other->GetCapsuleComponent()->GetScaledCapsuleRadius() + 20.0; };
    const auto Comes = [](const ASandboxDummy* A, const ASandboxDummy* B)
    {
        if (A->GetGroupId() != B->GetGroupId()) { return A->GetGroupId() < B->GetGroupId(); }
        if (A->FollowOffset.X != B->FollowOffset.X) { return A->FollowOffset.X > B->FollowOffset.X; }
        if (A->FollowOffset.Y != B->FollowOffset.Y) { return A->FollowOffset.Y < B->FollowOffset.Y; }
        return A->GetUniqueID() < B->GetUniqueID();
    };
    TArray<FVector, TInlineAllocator<16>> Taken;
    const FVector Leader = FollowTarget->GetActorLocation();
    Taken.Emplace(Leader.X, Leader.Y, Apart(FollowTarget));
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
    {
        const ASandboxDummy* Other = *It;
        if (Other == this || Other == FollowTarget) { continue; }
        if (!Other->FollowTarget)
        {
            const FVector Stands = Other->GetActorLocation();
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

// Plays an attack once over the upper body; the blueprint blends back to the gait underneath when it ends.
void ASandboxDummy::PlayAttackAnim(UAnimSequence* Anim, float Rate)
{
    UAnimInstance* Instance = GetMesh()->GetAnimInstance();
    if (!Anim || !Instance) { return; }
    CurrentAttack = Anim;
    AttackAnimRemaining = Anim->GetPlayLength() / Rate;
    // Blends shrink with the swing, so a quick one still reaches its full pose.
    Instance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.1f / Rate, 0.15f / Rate, Rate);
}

float ASandboxDummy::MuzzleAheadCm(const ASandboxEnemy& Target) const
{
    return FMath::Min(GetCapsuleComponent()->GetScaledCapsuleRadius() + 20.f,
        FMath::Max(0.f, Target.DistanceToSurface2D(EyeLocation()) - ASandboxProjectile::RadiusCm));
}

FVector ASandboxDummy::LeadPoint(const ASandboxEnemy& Target) const
{
    const FVector Eye = EyeLocation(), Now = Target.GetActorLocation(), Velocity = Target.GetVelocity();
    const double Speed = FMath::Max(USkirmishTeamSettings::GetRules().ProjectileSpeedCmPerSecond, 1.f);
    const double Ahead = MuzzleAheadCm(Target);
    // Flight time and meeting point depend on each other. Blocks are far slower than shots, so a few rounds settle it.
    FVector Meet = Now;
    for (int32 i = 0; i < 4; ++i) { Meet = Now + Velocity * (FMath::Max(0.0, FVector::Dist(Eye, Meet) - Ahead) / Speed); }
    return Meet;
}

void ASandboxDummy::FireAt(ASandboxEnemy* Target)
{
    if (!Target) { return; }
    // Along the segment swept before firing, which for a block that stands is the one CanSee sweeps.
    const FVector Direction = (LeadPoint(*Target) - EyeLocation()).GetSafeNormal();
    Shoot(Direction, MuzzleAheadCm(*Target) / FMath::Max(Direction.Size2D(), 0.1));
    NoteAttack(Target, false);
}

ASandboxProjectile* ASandboxDummy::Shoot(const FVector& Direction, double AheadCm)
{
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    PlayAttackAnim(ShootAnim);
    const FVector Muzzle = EyeLocation() + Direction * AheadCm;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.Owner = this;
    ASandboxProjectile* Bullet = World->SpawnActor<ASandboxProjectile>(Muzzle, Direction.Rotation(), Params);
    if (Bullet)
    {
        Bullet->Launch(Direction, USkirmishTeamSettings::GetRules().ProjectileSpeedCmPerSecond, Stats.RangedDamage, this);
    }
    return Bullet;
}

void ASandboxDummy::Swing(ASandboxEnemy* Target, bool bByHand)
{
    // An interval shorter than the swing speeds it up, so the blow lands before the next one starts.
    const float Rate = MeleeAnim ? FMath::Max(1.f, MeleeAnim->GetPlayLength() / Stats.AttackIntervalSeconds) : 1.f;
    PendingStrike = Target;
    PlayAttackAnim(MeleeAnim, Rate);
    if (Target) { NoteAttack(Target, bByHand); }
}

bool ASandboxDummy::AttackToward(const FVector& Point)
{
    if (AttackCooldown > 0.f || !CanAttack() || HitPoints <= 0 || !GetWorld()) { return false; }
    const FVector Eye = EyeLocation();
    const FVector Way = (Point - Eye).GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
    const double Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
    if (Stats.bRangedEnabled)
    {
        const double Reach = Radius + Stats.RangedRangeCm;
        FVector Direction = Way;
        double Ahead = Radius + 20.0;
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit, Eye, Eye + Way * Reach, FQuat::Identity, ECC_Visibility,
            FCollisionShape::MakeSphere(ASandboxProjectile::RadiusCm), FCollisionQueryParams(SCENE_QUERY_STAT(SandboxHandShot), false, this)))
        {
            // Not from beyond what it is about to hit.
            Ahead = FMath::Clamp(Hit.Distance - 1.0, 0.0, Ahead);
            if (ASandboxEnemy* Enemy = Cast<ASandboxEnemy>(Hit.GetActor()))
            {
                Direction = (LeadPoint(*Enemy) - Eye).GetSafeNormal();
                NoteAttack(Enemy, true);
            }
        }
        if (ASandboxProjectile* Bullet = Shoot(Direction, Ahead))
        {
            Bullet->SetFiredByHand();
            Bullet->SetLifeSpan((Reach - Ahead) / FMath::Max(USkirmishTeamSettings::GetRules().ProjectileSpeedCmPerSecond, 1.f));
        }
    }
    else
    {
        ASandboxEnemy* Front = nullptr;
        double Nearest = Radius + Stats.MeleeReachCm;
        const FVector2D Ahead = FVector2D(Way).GetSafeNormal();
        for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It)
        {
            const double Distance = It->DistanceToSurface2D(GetActorLocation());
            // In front is within 60 degrees of the way it strikes.
            if (It->IsDead() || Distance > Nearest || (FVector2D(It->GetActorLocation() - GetActorLocation()).GetSafeNormal() | Ahead) < 0.5 || !CanSee(*It)) { continue; }
            Nearest = Distance;
            Front = *It;
        }
        Swing(Front, true);
    }
    AttackCooldown = Stats.AttackIntervalSeconds;
    HandAimYaw = Way.Rotation().Yaw;
    // To the next attack if the button is held, so that the body does not turn back in between.
    HandAimSeconds = Stats.AttackIntervalSeconds + 0.1f;
    return true;
}

void ASandboxDummy::TickHandAim(float DeltaSeconds)
{
    HandAimSeconds = IsPlayerControlled() ? FMath::Max(0.f, HandAimSeconds - DeltaSeconds) : 0.f;
    const bool bTurn = HandAimSeconds > 0.f;
    GetCharacterMovement()->bOrientRotationToMovement = !bTurn;
    if (!bTurn) { return; }
    bAiming = true;
    // The group keeps its formation while its lead unit turns.
    if (bWalking) { AimedFromYaw = GetVelocity().Rotation().Yaw; }
    else if (!AimedFromYaw.IsSet()) { AimedFromYaw = GetActorRotation().Yaw; }
    const FRotator Now = GetActorRotation();
    SetActorRotation(FRotator(Now.Pitch, FMath::FixedTurn(Now.Yaw, HandAimYaw, 540.f * DeltaSeconds), Now.Roll));
}

void ASandboxDummy::NoteAttack(ASandboxEnemy* Enemy, bool bByHand)
{
    AttackedEnemy = Enemy;
    AttackedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (!bByHand) { return; }
    HandAttackedEnemy = Enemy;
    HandAttackedAt = AttackedAt;
}

ASandboxEnemy* ASandboxDummy::GetHandAttackedEnemy() const
{
    ASandboxEnemy* Enemy = HandAttackedEnemy.Get();
    return Enemy && !Enemy->IsDead() ? Enemy : nullptr;
}

ASandboxEnemy* ASandboxDummy::GetAttackedEnemy() const
{
    ASandboxEnemy* Enemy = AttackedEnemy.Get();
    return Enemy && !Enemy->IsDead() ? Enemy : nullptr;
}

// The Stickman has no crouch animation, so a crouch squashes the mesh toward the feet.
void ASandboxDummy::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    if (bStickman) { GetMesh()->SetRelativeScale3D(FVector(1.f, 1.f, 0.65f)); }
}

void ASandboxDummy::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    GetMesh()->SetRelativeScale3D(FVector::OneVector);
}

// Own speed on this ground, held to the group's cap, times the catch-up boost. Crouching keeps its old proportion (200 of 450).
void ASandboxDummy::ApplyWalkSpeed()
{
    const float Own = Stats.SpeedCmPerSecond * TerrainFactor;
    const float Base = GroupSpeedCap > 0.f ? FMath::Min(Own, GroupSpeedCap) : Own;
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->MaxWalkSpeed = Base * SpeedBoost;
    Movement->MaxWalkSpeedCrouched = Base * SpeedBoost * (200.f / 450.f);
}

void ASandboxDummy::SetGroupSpeedCap(float CmPerSecond)
{
    if (FMath::IsNearlyEqual(GroupSpeedCap, CmPerSecond)) { return; }
    GroupSpeedCap = CmPerSecond;
    ApplyWalkSpeed();
}

void ASandboxDummy::SetTerrainFactor(float Factor)
{
    if (TerrainFactor == Factor) { return; }
    TerrainFactor = Factor;
    ApplyWalkSpeed();
}

void ASandboxDummy::SetFollowTarget(ASandboxDummy* Target, const FVector2D& Offset)
{
    if (Target != FollowTarget) { bHasFollowSpot = false; }
    FollowTarget = Target == this ? nullptr : Target;
    FollowOffset = Offset;
    // Followers keep their own size's speed: a stat is the real speed, with no catch-up bonus.
}

float ASandboxDummy::StandingScale(ESkirmishSize InSize) const
{
    const ASandboxDummy* Defaults = GetClass()->GetDefaultObject<ASandboxDummy>();
    return Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * ScaleForSize(InSize) / 96.f;
}

float ASandboxDummy::ScaleForSize(ESkirmishSize InSize) const
{
    if (!bStickman) { return 1.f; }
    switch (InSize)
    {
    case ESkirmishSize::Small: return 0.5f;
    case ESkirmishSize::Large: return 1.5f;
    default: return 1.f;
    }
}

const TCHAR* ASandboxDummy::SizeLetter(ESkirmishSize InSize)
{
    switch (InSize)
    {
    case ESkirmishSize::Small: return TEXT("S");
    case ESkirmishSize::Large: return TEXT("L");
    default: return TEXT("M");
    }
}

int32 ASandboxDummy::ApplyHit(int32 Damage)
{
    if (Damage <= 0 || HitPoints <= 0 || IsActorBeingDestroyed()) { return 0; }
    const int32 Dealt = FMath::Min(Damage, HitPoints);
    HitPoints -= Dealt;
    if (const UWorld* World = GetWorld()) { LastHitTime = World->GetTimeSeconds(); }
    if (HitPoints <= 0) { Destroy(); }
    return Dealt;
}

float ASandboxDummy::GetSecondsSinceHit() const
{
    const UWorld* World = GetWorld();
    return World && LastHitTime.IsSet() ? static_cast<float>(World->GetTimeSeconds() - LastHitTime.GetValue()) : TNumericLimits<float>::Max();
}

void ASandboxDummy::ApplySize(ESkirmishSize InSize, const FSkirmishCharacterStats& InStats)
{
    SizeClass = InSize;
    Stats = InStats;
    HitPoints = InStats.HitPoints;
    BodyScale = StandingScale(InSize);
    SetActorScale3D(FVector(ScaleForSize(InSize)));

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    // The stat is the real speed in the arena (cm/s). Crouching is slower, in the same proportion as before (200 of 450).
    ApplyWalkSpeed();
    // Jump height follows body size (a Medium peaks near 1.3 m): v^2 scales with the scale.
    Movement->JumpZVelocity = 500.f * FMath::Sqrt(BodyScale);
    // Keep the camera framing the same share of the body.
    if (CameraArm) { CameraArm->TargetArmLength = 400.f * BodyScale; }
}

void ASandboxDummy::SetCameraFraming(float ArmLength, const FVector& FocusOffset, const FVector& SocketOffset, bool bLag, float FieldOfView)
{
    if (!CameraArm) { return; }
    CameraArm->TargetArmLength = ArmLength;
    CameraArm->TargetOffset = FocusOffset;
    CameraArm->SocketOffset = SocketOffset;
    CameraArm->bEnableCameraLag = bLag;
    if (FollowCamera) { FollowCamera->SetFieldOfView(FieldOfView); }
}

FVector ASandboxDummy::GetCameraPivot() const { return CameraArm ? CameraArm->GetComponentLocation() : GetActorLocation(); }

float ASandboxDummy::GetCameraArmLength() const { return CameraArm ? CameraArm->TargetArmLength : 0.f; }

FVector ASandboxDummy::GetCameraFocusOffset() const { return CameraArm ? CameraArm->TargetOffset : FVector::ZeroVector; }

void ASandboxDummy::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    // Dummies placed in the editor show the idle pose instead of the raw T-pose.
    if (IdleAnim && GetMesh())
    {
        GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        GetMesh()->SetAnimation(IdleAnim);
        // Nothing ticks the pose outside play, so evaluate it once now.
        GetMesh()->TickAnimation(0.f, false);
        GetMesh()->RefreshBoneTransforms();
    }
    ApplySlotColor();
}

void ASandboxDummy::SetSlot(int32 InSlot)
{
    Slot = InSlot;
    ApplySlotColor();
#if WITH_EDITOR
    SetActorLabel(FString::Printf(TEXT("Dummy %d"), Slot + 1));
#endif
}

void ASandboxDummy::ApplySlotColor()
{
    USkeletalMeshComponent* Body = GetMesh();
    if (bStickman && Body && Body->GetSkeletalMeshAsset() && Slot >= 0)
    {
        // The pack material takes its tint from BaseColorFactor.
        UMaterialInstanceDynamic* Tint = Body->CreateAndSetMaterialInstanceDynamic(0);
        if (Tint) { Tint->SetVectorParameterValue(TEXT("BaseColorFactor"), SlotColor(Slot)); }
    }
}

FLinearColor ASandboxDummy::SlotColor(int32 InSlot)
{
    static const FLinearColor Colors[] = {
        FLinearColor(.8f, .52f, .12f), FLinearColor(.85f, .22f, .08f),
        FLinearColor(.12f, .55f, .35f), FLinearColor(.12f, .4f, .85f),
        FLinearColor(.6f, .2f, .75f), FLinearColor(.1f, .7f, .75f),
        FLinearColor(.85f, .8f, .15f), FLinearColor(.85f, .45f, .65f)
    };
    return Colors[FMath::Max(InSlot, 0) % UE_ARRAY_COUNT(Colors)];
}

void ASandboxDummy::SetFireRule(EFireRule Rule, float InEngageCm)
{
    FireRule = Rule;
    EngageCm = InEngageCm;
    AttackTarget = nullptr;
    ResetApproach();
    DropPost();
}

// Read afresh every tick, so that whatever changes the order, the rule or the post, the posture follows.
void ASandboxDummy::RefreshPosture()
{
    if (IsPlayerControlled()) { return; }
    // Members of a group on the move stay on their feet so the group keeps pace.
    const bool bLed = FollowTarget && (FollowTarget->IsPlayerControlled() || (IsFormationMember() && FollowTarget->HasMoveOrder()));
    if (IsGuarding() && !bLeftPost && !bHasMoveOrder && !bLed) { Crouch(); } else { UnCrouch(); }
}

void ASandboxDummy::SetMoveOrder(const FVector& Goal, TOptional<float> ArrivalYaw)
{
    bHasMoveOrder = true;
    OrderYaw = ArrivalYaw;
    FacingYaw.Reset();
    bHasPriority = false;
    PriorityTarget = nullptr;
    AttackTarget = nullptr;
    ResetApproach();
    DropPost();
    MoveGoal = Goal;
    ProgressFrom = FVector2D(GetActorLocation().X, GetActorLocation().Y);
    ProgressSeconds = 0.f;
    Aside.Reset();
    StepsAside = 0;
    AsideLeftCm = TNumericLimits<double>::Max();
}

bool ASandboxDummy::StepAside(const FVector& Direction, double LeftCm)
{
    const FVector2D At(GetActorLocation()), Ahead(Direction);
    const double Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
    // The one most squarely ahead.
    const ASandboxDummy* Friend = nullptr;
    double Squarest = 0.3;
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
    {
        const FVector2D To = FVector2D(It->GetActorLocation()) - At;
        if (*It == this || To.Size() - Radius - It->GetCapsuleComponent()->GetScaledCapsuleRadius() > FriendTouchCm) { continue; }
        const double Square = To.GetSafeNormal() | Ahead;
        if (Square > Squarest)
        {
            Squarest = Square;
            Friend = *It;
        }
    }
    if (!Friend) { return false; }
    const double Sum = Radius + Friend->GetCapsuleComponent()->GetScaledCapsuleRadius();
    // One that has settled on the goal itself: this is as near as it gets.
    if (!Friend->HasMoveOrder() && Friend->GetVelocity().Size2D() < 10.0 && FVector2D::Distance(FVector2D(Friend->GetActorLocation()), FVector2D(MoveGoal)) + ArrivedCm < Sum) { return false; }
    if (LeftCm < AsideLeftCm - AsideGainCm)
    {
        StepsAside = 0;
        AsideLeftCm = LeftCm;
    }
    if (++StepsAside > MaxStepsAside) { return false; }

    const FVector2D Right(-Ahead.Y, Ahead.X);
    const double Near = ((At - FVector2D(Friend->GetActorLocation())) | Right) >= 0.0 ? 1.0 : -1.0;
    const double Step = Sum + AsideRoomCm;
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    // The nearest spot beside it with a way past, trying the side it is already on first: friends stand in groups, and
    // the next one may close the way.
    for (const double Out : { Near, -Near, 2.0 * Near, -2.0 * Near, 3.0 * Near, -3.0 * Near })
    {
        const FVector2D Spot = At + Right * (Out * Step), Past = Spot + Ahead * FMath::Min(2.0 * Step, LeftCm);
        if (Map && !Map->GetPathfinder().IsWayOpen(At, Spot, Map->GetPathfinder().ClearanceFrom(At, PathClearance()))) { continue; }
        bool bTaken = false;
        for (TActorIterator<ASandboxDummy> It(GetWorld()); It && !bTaken; ++It)
        {
            const FVector Body(FVector2D(It->GetActorLocation()), 0.0);
            bTaken = *It != this && FMath::PointDistToSegment(Body, FVector(Spot, 0.0), FVector(Past, 0.0)) < Radius + It->GetCapsuleComponent()->GetScaledCapsuleRadius();
        }
        if (bTaken) { continue; }
        Aside = Spot;
        AsideSeconds = AsideMaxSeconds;
        break;
    }
    // With no room on either side it waits: friends move on.
    return true;
}

void ASandboxDummy::ClearMoveOrder()
{
    if (!bHasMoveOrder) { return; }
    bHasMoveOrder = false;
}

void ASandboxDummy::SetPriorityTarget(ASandboxEnemy* Target)
{
    if (!Target && !bHasPriority) { return; }
    if (Target) { ClearMoveOrder(); }
    PriorityTarget = Target;
    if (Target) { ClearFacing(); DropPost(); }
    bHasPriority = Target != nullptr;
    AttackTarget = nullptr;
    ResetApproach();
}

ASandboxEnemy* ASandboxDummy::GetPriorityTarget() const
{
    ASandboxEnemy* Target = PriorityTarget.Get();
    return Target && !Target->IsDead() ? Target : nullptr;
}

bool ASandboxDummy::IsFormationMember() const { return FollowTarget && FollowTarget->GetGroupId() == GetGroupId(); }

// Standing where an order put it: the anchor turns to the ordered way, and members settled beside it turn with it.
void ASandboxDummy::TurnToFacing(float DeltaSeconds)
{
    if (bAiming || bHasMoveOrder || GetVelocity().Size2D() > 10.f) { return; }
    TOptional<float> Wanted = FacingYaw;
    if (IsFormationMember()) { Wanted = FollowTarget->GetFacingYaw(); }
    if (!Wanted.IsSet()) { return; }
    const FRotator Now = GetActorRotation();
    SetActorRotation(FRotator(Now.Pitch, FMath::FixedTurn(Now.Yaw, Wanted.GetValue(), 540.f * DeltaSeconds), Now.Roll));
}
