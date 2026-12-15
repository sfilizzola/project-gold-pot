#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SandboxDummy.generated.h"

class UCameraComponent;
class USpringArmComponent;

UCLASS()
class SKIRMISHSANDBOX_API ASandboxDummy : public ACharacter
{
    GENERATED_BODY()

public:
    ASandboxDummy();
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

    // The Stickman pack ships no animations, so walking is a procedural bob and lean of the whole mesh.
    float WalkPhase = 0.f;
    float WalkBlend = 0.f;
};
