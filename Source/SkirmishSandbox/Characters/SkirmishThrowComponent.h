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
    void Equip(const TCHAR* MeshPath, FName Bone, int32 ReleaseFrame, int32 RearmFrame, bool bSpin, FName LaunchBone = TEXT("hand_r"));
    virtual void BeginPlay() override;
    // bShotClip: Montage plays the shooting clip, so the held weapon hides from release to rearm even when nothing is sent.
    void Begin(const FVector& At, UAnimMontage* Montage, bool bShotClip, float ShotCmPerSecond, const FVector& Eye);
    // Called after the montage advances, before the new pose is evaluated.
    void UpdateThrow(UAnimInstance& Instance);

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> ThrownMesh;
    FName WeaponBone;
    FName ReleaseBone = TEXT("hand_r");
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
