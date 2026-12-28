#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkirmishProjectile.generated.h"

class UProjectileMovementComponent;

// An arrow or thrown axe in the air. A picture only: it touches nothing, and damage is dealt by the battle.
UCLASS()
class SKIRMISHSANDBOX_API ASkirmishProjectile : public AActor
{
    GENERATED_BODY()

public:
    ASkirmishProjectile();
    // How thick a shot is, for the sweeps that ask whether one would get through.
    static constexpr float RadiusCm = 8.f;
    void Launch(const FVector& Flight, float Speed, UStaticMesh* Weapon, bool bSpin);
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProjectileMovementComponent> Movement;
};
