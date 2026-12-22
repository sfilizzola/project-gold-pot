#include "SandboxEnemy.h"
#include "GeneratedMap.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SkirmishTeamSettings.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ASandboxEnemy::ASandboxEnemy()
{
    PrimaryActorTick.bCanEverTick = false;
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
