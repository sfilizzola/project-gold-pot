#include "Characters/AnimNotify_SandboxStrike.h"
#include "Characters/SandboxDummy.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotify_SandboxStrike::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);
    if (ASandboxDummy* Dummy = MeshComp ? Cast<ASandboxDummy>(MeshComp->GetOwner()) : nullptr) { Dummy->Strike(); }
}
