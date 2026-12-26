#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandboxProjectile.generated.h"

class UProjectileMovementComponent;
class USphereComponent;

// A small bullet. It flies straight and vanishes on any hit or after a few seconds. A unit's shot flies past units and
// damages the first enemy block it hits; an enemy's shot damages the first unit it reaches and no block. Shots pass
// through each other.
UCLASS()
class SKIRMISHSANDBOX_API ASandboxProjectile : public AActor
{
    GENERATED_BODY()

public:
    ASandboxProjectile();
    static constexpr float RadiusCm = 8.f;

    // Aims the projectile along Direction at Speed (cm/s). Who it can damage follows from the Shooter.
    void Launch(const FVector& Direction, float Speed, int32 InDamage, AActor* Shooter);
    // The player fired it, not the unit on its own.
    void SetFiredByHand() { bByHand = true; }
    int32 GetDamage() const { return Damage; }

private:
    UFUNCTION()
    void OnProjectileHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

    UFUNCTION()
    void OnProjectileOverlap(UPrimitiveComponent* OverlappedComp, AActor* Other, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& Sweep);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USphereComponent> Collision;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProjectileMovementComponent> Movement;

    int32 Damage = 0;
    bool bFromEnemy = false;
    bool bByHand = false;
};
