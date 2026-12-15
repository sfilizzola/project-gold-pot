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
    void SetSlot(int32 InSlot);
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
};
