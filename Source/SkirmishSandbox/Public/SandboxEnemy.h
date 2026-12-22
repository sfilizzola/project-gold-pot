#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandboxEnemy.generated.h"

class UStaticMeshComponent;

// A stationary enemy block. It has hit points (default from the team rules) and is destroyed when they reach 0.
UCLASS()
class SKIRMISHSANDBOX_API ASandboxEnemy : public AActor
{
    GENERATED_BODY()

public:
    ASandboxEnemy();

    // Edge length of the block in cm (it is a cube on the floor).
    static constexpr float BlockSizeCm = 120.f;

    void SetHitPoints(int32 InHitPoints) { MaxHitPoints = HitPoints = InHitPoints; }
    int32 GetHitPoints() const { return HitPoints; }
    int32 GetMaxHitPoints() const { return MaxHitPoints; }
    bool IsDead() const { return HitPoints <= 0; }

    // Removes Damage hit points; the block disappears at 0. Returns the damage actually dealt.
    int32 ApplyHit(int32 Damage);

    // Horizontal distance (cm) from a point to the block's surface (0 when inside it).
    float DistanceToSurface2D(const FVector& From) const;

    virtual void BeginPlay() override;
    virtual void Destroyed() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Body;

    UPROPERTY()
    TObjectPtr<class UMaterialInstanceDynamic> Tint;
    FTimerHandle FlashTimer;
    void SetTint(const FLinearColor& Color);

    int32 MaxHitPoints = 100;
    int32 HitPoints = 100;
};
