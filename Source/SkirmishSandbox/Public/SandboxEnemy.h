#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandboxEnemy.generated.h"

class UStaticMeshComponent;

// What a test enemy does. Fighting ones shoot the nearest unit they have in range and sight.
enum class EEnemyState : uint8
{
    Stopped,
    StoppedFighting,
    Moving,            // patrols side to side around where it started
    MovingFighting     // walks toward the nearest unit and stops where it can shoot
};

// An enemy block. It has hit points (default from the team rules) and is destroyed when they reach 0. It starts stopped;
// SetState gives it one of the four test behaviours.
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

    void SetState(EEnemyState NewState);
    EEnemyState GetState() const { return State; }
    bool Moves() const { return State == EEnemyState::Moving || State == EEnemyState::MovingFighting; }

    virtual void Tick(float DeltaSeconds) override;
    virtual void BeginPlay() override;
    virtual void Destroyed() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Body;

    UPROPERTY()
    TObjectPtr<class UMaterialInstanceDynamic> Tint;
    FTimerHandle FlashTimer;
    void SetTint(const FLinearColor& Color);

    // The nearest living unit within the enemy range that a shot would reach, or nullptr.
    class ASandboxDummy* FindShot() const;
    void FireAt(const class ASandboxDummy& Target);
    void Patrol(float DeltaSeconds);
    void Hunt(float DeltaSeconds);
    // One step toward Goal: round the blockers on a generated map, straight on the flat arena.
    void Walk(const FVector2D& Goal, float DeltaSeconds);

    EEnemyState State = EEnemyState::Stopped;
    float AttackCooldown = 0.f;
    FVector2D Home = FVector2D::ZeroVector;   // the middle of the patrol
    float PatrolSide = 1.f;
    TArray<FVector2D> Path;
    float RepathIn = 0.f;
    int32 MaxHitPoints = 100;
    int32 HitPoints = 100;
};
