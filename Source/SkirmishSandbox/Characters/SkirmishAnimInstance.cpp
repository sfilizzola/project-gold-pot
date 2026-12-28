#include "Characters/SkirmishAnimInstance.h"
#include "Characters/SkirmishCharacter.h"

void USkirmishAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    ASkirmishCharacter* Character = Cast<ASkirmishCharacter>(TryGetPawnOwner());
    if (!Character) { return; }
    Character->GetThrow()->UpdateThrow(*this);
    const ESkirmishGait Gait = Character->GetGait();
    GaitIndex = static_cast<int32>(Gait);
    const bool bMoving = Gait == ESkirmishGait::Walk || Gait == ESkirmishGait::Jog;
    PlayRate = bMoving ? Character->GaitRate(Character->GetVelocity().Size2D()) : 1.f;
}
