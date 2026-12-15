#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SandboxDummy.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class USceneComponent;

UCLASS()
class SKIRMISHSANDBOX_API ASandboxDummy : public ACharacter
{
    GENERATED_BODY()

public:
    ASandboxDummy();
    virtual void Tick(float DeltaSeconds) override;
    void SetSlot(int32 InSlot);
    int32 GetSlot() const { return Slot; }

protected:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpringArmComponent> CameraArm;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> FollowCamera;

private:
    // The visual joints have no collision. The character capsule handles movement.
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> ShellParts;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> JointParts;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> HipPivots;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> KneePivots;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> AnklePivots;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> ShoulderPivots;

    UPROPERTY()
    TArray<TObjectPtr<USceneComponent>> ElbowPivots;

    UPROPERTY()
    int32 Slot = 0;

    float WalkPhase = 0.f;
    float WalkBlend = 0.f;
};
