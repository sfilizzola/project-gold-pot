#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandboxProjectile.generated.h"

class UProjectileMovementComponent;
class USphereComponent;

// A small bullet fired by a ranged unit. It flies straight, damages the first enemy block it hits and vanishes
// on any hit or after a few seconds.
UCLASS()
class SKIRMISHSANDBOX_API ASandboxProjectile : public AActor
{
    GENERATED_BODY()

public:
    ASandboxProjectile();
    static constexpr float RadiusCm = 8.f;

    // Aims the projectile along Direction at Speed (cm/s). Damage is dealt to the enemy it hits.
    void Launch(const FVector& Direction, float Speed, int32 InDamage, AActor* Shooter);
    int32 GetDamage() const { return Damage; }

private:
    UFUNCTION()
    void OnProjectileHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USphereComponent> Collision;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProjectileMovementComponent> Movement;

    int32 Damage = 0;
};
