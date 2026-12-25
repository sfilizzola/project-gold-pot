#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_SandboxStrike.generated.h"

// The frame of a melee swing where the blow lands.
UCLASS()
class SKIRMISHSANDBOX_API UAnimNotify_SandboxStrike : public UAnimNotify
{
    GENERATED_BODY()

public:
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
