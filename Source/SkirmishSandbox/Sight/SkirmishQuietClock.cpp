#include "Sight/SkirmishQuietClock.h"

void FSkirmishQuietClock::Update(float DeltaSeconds, bool bAnyBlowLanded)
{
    bStruck |= bAnyBlowLanded;
    QuietSeconds = bAnyBlowLanded || !bStruck ? 0.f : QuietSeconds + FMath::Max(0.f, DeltaSeconds);
}
