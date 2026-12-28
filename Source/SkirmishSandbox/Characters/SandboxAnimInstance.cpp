#include "Characters/SandboxAnimInstance.h"
#include "Characters/SandboxDummy.h"

void USandboxAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    ASandboxDummy* Dummy = Cast<ASandboxDummy>(TryGetPawnOwner());
    if (!Dummy) { return; }
    Dummy->UpdateThrow(*this);
    const ESandboxGait Gait = Dummy->GetGait();
    GaitIndex = static_cast<int32>(Gait);
    const bool bMoving = Gait == ESandboxGait::Walk || Gait == ESandboxGait::Jog;
    PlayRate = bMoving ? Dummy->GaitRate(Dummy->GetVelocity().Size2D()) : 1.f;
}
