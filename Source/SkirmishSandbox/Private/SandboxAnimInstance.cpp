#include "SandboxAnimInstance.h"
#include "SandboxDummy.h"

void USandboxAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    const ASandboxDummy* Dummy = Cast<ASandboxDummy>(TryGetPawnOwner());
    if (!Dummy) { return; }
    const ESandboxGait Gait = Dummy->GetGait();
    GaitIndex = static_cast<int32>(Gait);
    const bool bMoving = Gait == ESandboxGait::Walk || Gait == ESandboxGait::Jog;
    PlayRate = bMoving ? Dummy->GaitRate(Dummy->GetVelocity().Size2D(), Gait == ESandboxGait::Jog) : 1.f;
}
