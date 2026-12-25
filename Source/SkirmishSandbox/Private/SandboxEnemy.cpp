#include "SandboxEnemy.h"
#include "EngineUtils.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "SandboxDummy.h"
#include "SandboxGameMode.h"
#include "SandboxProjectile.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SkirmishTeamSettings.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float EnemyRepathSeconds = 0.5f;
    constexpr double EnemyArrivedCm = 20.0;
}

ASandboxEnemy::ASandboxEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) { Body->SetStaticMesh(Cube.Object); }
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetWorldScale3D(FVector(BlockSizeCm / 100.f));
    Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    HitPoints = MaxHitPoints = FSkirmishRules().EnemyHitPoints;
}

void ASandboxEnemy::BeginPlay()
{
    Super::BeginPlay();
    // Red, so the blocks read as enemies against the checkered floor.
    Tint = Body->CreateAndSetMaterialInstanceDynamic(0);
    SetTint(FLinearColor(.9f, .1f, .1f));
    AGeneratedMap::UpdateBlocks(GetWorld());
}

void ASandboxEnemy::Destroyed()
{
    AGeneratedMap::UpdateBlocks(GetWorld());
    Super::Destroyed();
}

void ASandboxEnemy::SetState(EEnemyState NewState)
{
    State = NewState;
    Home = FVector2D(GetActorLocation());
    Path.Reset();
    RepathIn = 0.f;
    // A block on the move is no obstacle to paths.
    AGeneratedMap::UpdateBlocks(GetWorld());
}

void ASandboxEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // SetActorLocation leaves no velocity; whoever aims at the block reads it. Walk sets it for the step it takes.
    Body->ComponentVelocity = FVector::ZeroVector;
    if (IsDead()) { return; }
    AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaSeconds);
    if (State == EEnemyState::Moving) { Patrol(DeltaSeconds); }
    else if (State == EEnemyState::StoppedFighting || State == EEnemyState::MovingFighting)
    {
        if (const ASandboxDummy* Target = FindShot())
        {
            Path.Reset();
            RepathIn = 0.f;
            if (AttackCooldown <= 0.f) { FireAt(*Target); }
        }
        else if (State == EEnemyState::MovingFighting) { Hunt(DeltaSeconds); }
    }
}

ASandboxDummy* ASandboxEnemy::FindShot() const
{
    const float Range = USkirmishTeamSettings::GetRules().EnemyRangeCm;
    const FVector From = GetActorLocation();
    TArray<TPair<double, ASandboxDummy*>> InRange;
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
    {
        const double Distance = FVector::Dist2D(It->GetActorLocation(), From);
        if (It->GetHitPoints() > 0 && Distance <= Range) { InRange.Emplace(Distance, *It); }
    }
    InRange.Sort([](const TPair<double, ASandboxDummy*>& A, const TPair<double, ASandboxDummy*>& B) { return A.Key < B.Key; });
    // Units do not stop this trace; walls and other blocks do, as they stop the shot.
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(SandboxEnemySight), false, this);
    for (const TPair<double, ASandboxDummy*>& Unit : InRange)
    {
        FHitResult Hit;
        if (!GetWorld()->SweepSingleByChannel(Hit, From, Unit.Value->GetActorLocation(), FQuat::Identity, ECC_Visibility,
            FCollisionShape::MakeSphere(ASandboxProjectile::RadiusCm), Params))
        {
            return Unit.Value;
        }
    }
    return nullptr;
}

void ASandboxEnemy::FireAt(const ASandboxDummy& Target)
{
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    const FVector From = GetActorLocation();
    const FVector Direction = (Target.GetActorLocation() - From).GetSafeNormal();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.Owner = this;
    // From the middle of the block, along the segment just swept: the shot ignores its shooter.
    if (ASandboxProjectile* Bullet = GetWorld()->SpawnActor<ASandboxProjectile>(From, Direction.Rotation(), Params))
    {
        Bullet->Launch(Direction, Rules.ProjectileSpeedCmPerSecond, Rules.EnemyDamage, this);
    }
    AttackCooldown = Rules.EnemyAttackIntervalSeconds;
}

void ASandboxEnemy::Patrol(float DeltaSeconds)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const double Reach = 0.5 * USkirmishTeamSettings::GetRules().EnemyPatrolCm;
    FVector2D Goal = Home + FVector2D(0.0, PatrolSide * Reach);
    if (Map) { Goal = Map->GetPathfinder().NearestOpen(Goal, 0.5f * BlockSizeCm + FMapPathfinder::MarginCm); }
    else
    {
        // Short of the arena's walls.
        constexpr double Limit = ASandboxGameMode::ArenaSizeMeters * 50.0 - 25.0 - 0.5 * BlockSizeCm;
        Goal.Y = FMath::Clamp(Goal.Y, -Limit, Limit);
    }
    if (FVector2D::Distance(FVector2D(GetActorLocation()), Goal) <= EnemyArrivedCm)
    {
        PatrolSide = -PatrolSide;
        Path.Reset();
        RepathIn = 0.f;
        return;
    }
    Walk(Goal, DeltaSeconds);
}

void ASandboxEnemy::Hunt(float DeltaSeconds)
{
    const ASandboxDummy* Nearest = nullptr;
    double Best = TNumericLimits<double>::Max();
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
    {
        const double Distance = FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation());
        if (It->GetHitPoints() > 0 && Distance < Best)
        {
            Best = Distance;
            Nearest = *It;
        }
    }
    if (Nearest) { Walk(FVector2D(Nearest->GetActorLocation()), DeltaSeconds); }
}

void ASandboxEnemy::Walk(const FVector2D& Goal, float DeltaSeconds)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const FVector2D At(GetActorLocation());
    FVector2D Next = Goal;
    if (Map)
    {
        RepathIn -= DeltaSeconds;
        if (RepathIn <= 0.f)
        {
            Map->GetPathfinder().Find(At, Goal, 0.5f * BlockSizeCm + FMapPathfinder::MarginCm, Path);
            RepathIn = EnemyRepathSeconds;
        }
        while (Path.Num() > 0 && FVector2D::Distance(At, Path[0]) <= EnemyArrivedCm) { Path.RemoveAt(0); }
        // Nothing left of the path (or none to be had): wait for the next search.
        if (Path.Num() == 0) { return; }
        Next = Path[0];
    }
    const double Step = USkirmishTeamSettings::GetRules().EnemySpeedCmPerSecond * DeltaSeconds;
    const FVector2D To = At + (Next - At).GetSafeNormal() * FMath::Min(Step, FVector2D::Distance(At, Next));
    const double Z = Map ? Map->GetPlan().HeightAt(To) + 0.5f * BlockSizeCm : GetActorLocation().Z;
    const FVector Moved = FVector(To.X, To.Y, Z) - GetActorLocation();
    SetActorLocation(FVector(To.X, To.Y, Z));
    if (DeltaSeconds > 0.f) { Body->ComponentVelocity = Moved / DeltaSeconds; }
}


void ASandboxEnemy::SetTint(const FLinearColor& Color)
{
    if (Tint) { Tint->SetVectorParameterValue(TEXT("Color"), Color); }
}

int32 ASandboxEnemy::ApplyHit(int32 Damage)
{
    if (IsDead() || Damage <= 0) { return 0; }
    const int32 Dealt = FMath::Min(Damage, HitPoints);
    HitPoints -= Dealt;
    if (HitPoints <= 0) { Destroy(); return Dealt; }
    // Flash white so every hit, melee included, is visible.
    SetTint(FLinearColor::White);
    GetWorldTimerManager().SetTimer(FlashTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { SetTint(FLinearColor(.9f, .1f, .1f)); }), 0.15f, false);
    return Dealt;
}

float ASandboxEnemy::DistanceToSurface2D(const FVector& From) const
{
    const FVector Local = From - GetActorLocation();
    const float Half = BlockSizeCm * 0.5f;
    const float Dx = FMath::Max(FMath::Abs(Local.X) - Half, 0.f);
    const float Dy = FMath::Max(FMath::Abs(Local.Y) - Half, 0.f);
    return FMath::Sqrt(Dx * Dx + Dy * Dy);
}
