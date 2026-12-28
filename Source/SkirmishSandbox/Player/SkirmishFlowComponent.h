#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Player/SkirmishMenu.h"
#include "SkirmishFlowComponent.generated.h"

// Where the player is: which screen, or the match, and whether the menu is over it.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishFlowComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    ESkirmishStep Step = ESkirmishStep::Match;
    bool bMatchMenu = false;

    ESkirmishStep GetStep() const { return Step; }
    bool IsMatchMenuOpen() const { return bMatchMenu; }
    bool IsInTeamBuilder() const { return Step == ESkirmishStep::Builder; }
    // Arranging: both Teams are on the field and nothing runs until the match begins.
    bool IsArranging() const { return Step == ESkirmishStep::Arrange; }
    // In a match with nothing over it: the player's keys act on the match.
    bool IsPlaying() const { return Step == ESkirmishStep::Match && !bMatchMenu; }
    // Orders are given while playing, and held while arranging.
    bool IsOrdering() const { return IsPlaying() || IsArranging(); }
};
