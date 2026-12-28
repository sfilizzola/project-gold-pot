#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "Components/ActorComponent.h"
#include "SkirmishTeamBuilderComponent.generated.h"

class USkirmishFlowComponent;

// Before a match the player picks a Team within the points budget. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishTeamBuilderComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The squad is empty and nobody is possessed while the builder is open.
    void EnterTeamBuilder();
    // Back from a match to the builder (keeps the team so it can be edited). Does nothing in the builder.
    void ReturnToTeamBuilder();
    bool BuilderAdd(FName Unit);
    bool BuilderRemove(FName Unit);
    void BuilderRemoveLast();   // undo
    // Keys 1-9 buy from the Army's list, or with bRemove give one back.
    void BuyByNumber(int32 Number, bool bRemove);
    // Starts the match with the current team. False if the builder is closed or the team is invalid or has no Commander.
    bool BuilderStart();
    const FArmyTeam& GetTeam() const { return Team; }
    void SetTeam(const FArmyTeam& InTeam);
    // Builder and match spawning must expand a selection into the same number of characters.
    ESkirmishArmy GetArmy() const { return CurrentArmy; }
    // A Team belongs to one Army, so choosing another empties it.
    void SetArmy(ESkirmishArmy InArmy)
    {
        CurrentArmy = InArmy;
        if (Team.Army != InArmy) { Team.SetArmy(InArmy); }
    }

private:
    USkirmishFlowComponent& Flow() const;

    FArmyTeam Team;
    ESkirmishArmy CurrentArmy = ESkirmishArmy::Dwarves;
};
