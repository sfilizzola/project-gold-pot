#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "SandboxAnimInstance.generated.h"

// What a figure's legs are doing. The values are the pose indices in the ABP_<Model> blend node.
UENUM()
enum class ESandboxGait : uint8 { Idle, Walk, Jog, Guard };

// Feeds the ABP_<Model> blueprints from the owning ASandboxDummy.
UCLASS()
class SKIRMISHSANDBOX_API USandboxAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(BlueprintReadOnly, Category = "Gait")
    int32 GaitIndex = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Gait")
    float PlayRate = 1.f;
};
