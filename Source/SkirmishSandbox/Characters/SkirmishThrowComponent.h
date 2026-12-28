#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishThrowComponent.generated.h"

class UAnimInstance;
class UAnimMontage;

// The shot that leaves a character when it shoots: at once, or from the hand part way through a throw.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishThrowComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Gives the body a weapon to throw. Call from a constructor.
    void Equip(const TCHAR* MeshPath, FName Bone, int32 ReleaseFrame, int32 RearmFrame, bool bSpin);
    virtual void BeginPlay() override;
    // A blow begins. ShotCmPerSecond 0 is one that sends nothing, which also drops a shot still waiting.
    void Begin(const FVector& At, UAnimMontage* Montage, float ShotCmPerSecond, const FVector& Eye);
    // Called after the montage advances, before the new pose is evaluated.
    void UpdateThrow(UAnimInstance& Instance);

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> ThrownMesh;
    FName WeaponBone;
    float ReleaseTime = 0.f;
    float RearmTime = 0.f;
    bool bSpinWeapon = false;
    bool bWeaponHidden = false;
    TWeakObjectPtr<UAnimMontage> ThrowMontage;
    FVector ShotTarget = FVector::ZeroVector;
    float PendingSpeed = 0.f;
    void ReleaseThrow();
    void SpawnShot(const FVector& From, float Speed);
};
