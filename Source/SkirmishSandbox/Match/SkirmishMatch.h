#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// How a match starts and ends under the new army rules, with no world or actors.

enum class ESkirmishOutcome : uint8 { Ongoing, FirstWins, SecondWins, Draw };

SKIRMISHSANDBOX_API ESkirmishOutcome SkirmishOutcomeOf(int32 FirstGroupsLeft, int32 SecondGroupsLeft);
// The outcome as that side reads it: FirstWins is then its own victory.
SKIRMISHSANDBOX_API ESkirmishOutcome SkirmishOutcomeFor(ESkirmishOutcome Outcome, int32 Side);
