#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// Time since any blow landed, on either side. While revealing, the caller treats every enemy as spotted.
struct SKIRMISHSANDBOX_API FSkirmishQuietClock
{
    float QuietSeconds = 0.f;
    // Nothing is counted before the first blow of the match.
    bool bStruck = false;

    bool IsRevealing(const FArmyMatchRules& Rules) const { return bStruck && QuietSeconds >= Rules.QuietRevealSeconds; }
    void Update(float DeltaSeconds, bool bAnyBlowLanded);
};
