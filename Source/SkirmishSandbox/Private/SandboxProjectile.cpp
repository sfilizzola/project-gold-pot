#include "SandboxProjectile.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "SandboxDummy.h"
#include "SandboxEnemy.h"
#include "UObject/ConstructorHelpers.h"

ASandboxProjectile::ASandboxProjectile()
{
    PrimaryActorTick.bCanEverTick = false;
    InitialLifeSpan = 4.f;

    Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    Collision->InitSphereRadius(RadiusCm);
    Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    // A type of its own, so that shots from the two sides do not stop each other.
    Collision->SetCollisionObjectType(ECC_PhysicsBody);
    Collision->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
    // Units are pawns; a bullet flies past its own side.
    Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    // A shot in the air hides nothing.
    Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);   // fire behind the group must not pull the view in
    Collision->SetNotifyRigidBodyCollision(true);
    Collision->OnComponentHit.AddDynamic(this, &ASandboxProjectile::OnProjectileHit);
    SetRootComponent(Collision);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UStaticMeshComponent* Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    Visual->SetupAttachment(Collision);
    if (Sphere.Succeeded()) { Visual->SetStaticMesh(Sphere.Object); }
    Visual->SetRelativeScale3D(FVector(0.16f));
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
    Movement->ProjectileGravityScale = 0.f;
    Movement->bRotationFollowsVelocity = false;
    Movement->InitialSpeed = 0.f;
    Movement->MaxSpeed = 0.f;
}

void ASandboxProjectile::Launch(const FVector& Direction, float Speed, int32 InDamage, AActor* Shooter)
{
    Damage = InDamage;
    if (Shooter) { Collision->IgnoreActorWhenMoving(Shooter, true); }
    bFromEnemy = Cast<ASandboxEnemy>(Shooter) != nullptr;
    if (bFromEnemy)
    {
        // An enemy's shot reaches units, without pushing them.
        Collision->OnComponentBeginOverlap.AddUniqueDynamic(this, &ASandboxProjectile::OnProjectileOverlap);
        Collision->SetGenerateOverlapEvents(true);
        Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    }
    Movement->MaxSpeed = Speed;
    Movement->Velocity = Direction.GetSafeNormal() * Speed;
    Movement->UpdateComponentVelocity();
}

void ASandboxProjectile::OnProjectileHit(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult&)
{
    if (!bFromEnemy)
    {
        if (ASandboxEnemy* Enemy = Cast<ASandboxEnemy>(Other))
        {
            // A shot led by hand names its enemy only when it lands.
            if (ASandboxDummy* Shooter = Cast<ASandboxDummy>(GetOwner())) { Shooter->NoteAttack(Enemy, bByHand); }
            Enemy->ApplyHit(Damage);
        }
    }
    Destroy();
}

void ASandboxProjectile::OnProjectileOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    ASandboxDummy* Unit = Cast<ASandboxDummy>(Other);
    if (!Unit || IsActorBeingDestroyed()) { return; }
    Unit->ApplyHit(Damage);
    Destroy();
}
