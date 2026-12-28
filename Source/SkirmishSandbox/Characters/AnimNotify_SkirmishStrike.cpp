#include "Characters/AnimNotify_SkirmishStrike.h"
#include "Characters/SkirmishCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotify_SkirmishStrike::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);
    if (ASkirmishCharacter* Character = MeshComp ? Cast<ASkirmishCharacter>(MeshComp->GetOwner()) : nullptr) { Character->Strike(); }
}
