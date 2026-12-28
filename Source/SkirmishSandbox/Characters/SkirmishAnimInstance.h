#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "SkirmishAnimInstance.generated.h"

// What a figure's legs are doing. The values are the pose indices in the ABP_<Model> blend node.
UENUM()
enum class ESkirmishGait : uint8 { Idle, Walk, Jog, Guard };

// Feeds the ABP_<Model> blueprints from the owning ASkirmishCharacter.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(BlueprintReadOnly, Category = "Gait")
    int32 GaitIndex = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Gait")
    float PlayRate = 1.f;
};
