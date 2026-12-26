#include "SandboxProjectile.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ASandboxProjectile::ASandboxProjectile()
{
    PrimaryActorTick.bCanEverTick = false;
    InitialLifeSpan = 4.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UStaticMeshComponent* Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    SetRootComponent(Visual);
    if (Sphere.Succeeded()) { Visual->SetStaticMesh(Sphere.Object); }
    Visual->SetRelativeScale3D(FVector(0.16f));
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
    Movement->ProjectileGravityScale = 0.f;
    Movement->bRotationFollowsVelocity = false;
    Movement->InitialSpeed = 0.f;
    Movement->MaxSpeed = 0.f;
}

void ASandboxProjectile::Launch(const FVector& Direction, float Speed, float Seconds)
{
    Movement->MaxSpeed = Speed;
    Movement->Velocity = Direction.GetSafeNormal() * Speed;
    Movement->UpdateComponentVelocity();
    SetLifeSpan(Seconds);
}
