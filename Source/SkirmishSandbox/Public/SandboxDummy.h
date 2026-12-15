#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SandboxDummy.generated.h"

class UAnimSequence;
class UCameraComponent;
class USpringArmComponent;

UCLASS()
class SKIRMISHSANDBOX_API ASandboxDummy : public ACharacter
{
    GENERATED_BODY()

public:
    ASandboxDummy();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    void SetSlot(int32 InSlot);
    // Makes this dummy walk after Target, holding Offset (cm, in Target's facing frame). Pass nullptr to stop.
    void SetFollowTarget(ASandboxDummy* Target, const FVector2D& Offset = FVector2D::ZeroVector);
    bool IsFollowing() const { return FollowTarget != nullptr; }
    int32 GetSlot() const { return Slot; }

protected:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpringArmComponent> CameraArm;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> FollowCamera;

private:
    // Which squad slot (0-3) this character fills. Set it on dummies placed in a level; it also picks the color.
    UPROPERTY(EditAnywhere, meta = (ClampMin = 0, ClampMax = 3))
    int32 Slot = 0;

    void ApplySlotColor();

    UPROPERTY()
    TObjectPtr<UAnimSequence> WalkAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> IdleAnim;

    bool bWalking = false;

    UPROPERTY()
    TObjectPtr<ASandboxDummy> FollowTarget;
    FVector2D FollowOffset = FVector2D::ZeroVector;
};
