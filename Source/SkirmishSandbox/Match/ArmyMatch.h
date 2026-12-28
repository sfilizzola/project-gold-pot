#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// How a match starts and ends under the new army rules, with no world or actors.

// A Group's footprint while arranging.
struct FArmySpot
{
    FVector2D Position = FVector2D::ZeroVector;
    double RadiusCm = 0.0;
};

enum class EArmySpotResult : uint8 { Ok, Outside, Overlaps };
enum class EArmyOutcome : uint8 { Ongoing, FirstWins, SecondWins, Draw };

// Whether the Group at Index fits the start area among the others. Outside is reported before Overlaps.
SKIRMISHSANDBOX_API EArmySpotResult ArmyCheckSpot(const FBox2D& Area, TConstArrayView<FArmySpot> Spots, int32 Index);

SKIRMISHSANDBOX_API EArmyOutcome ArmyOutcomeOf(int32 FirstGroupsLeft, int32 SecondGroupsLeft);

// Time since any blow landed, on either side. While revealing, the caller treats every enemy as spotted.
struct SKIRMISHSANDBOX_API FArmyQuietClock
{
    float QuietSeconds = 0.f;
    // Nothing is counted before the first blow of the match.
    bool bStruck = false;

    bool IsRevealing(const FArmyMatchRules& Rules) const { return bStruck && QuietSeconds >= Rules.QuietRevealSeconds; }
    void Update(float DeltaSeconds, bool bAnyBlowLanded);
};
