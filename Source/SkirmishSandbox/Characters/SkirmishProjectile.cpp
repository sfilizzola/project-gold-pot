#include "Characters/SkirmishProjectile.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ASkirmishProjectile::ASkirmishProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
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

void ASkirmishProjectile::Launch(const FVector& Flight, float Speed, UStaticMesh* Weapon, bool bSpin)
{
    if (Weapon)
    {
        UStaticMeshComponent* Visual = CastChecked<UStaticMeshComponent>(GetRootComponent());
        Visual->SetStaticMesh(Weapon);
        Visual->SetRelativeScale3D(FVector::OneVector);
        SetActorTickEnabled(bSpin);
    }
    Movement->MaxSpeed = Speed;
    Movement->Velocity = Flight.GetSafeNormal() * Speed;
    Movement->UpdateComponentVelocity();
    SetLifeSpan(Flight.Size() / Speed);
}

void ASkirmishProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AddActorLocalRotation(FRotator(-1080.f * DeltaSeconds, 0.f, 0.f));
}
