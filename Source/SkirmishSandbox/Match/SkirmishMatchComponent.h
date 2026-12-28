#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Match/SkirmishMatch.h"
#include "SkirmishMatchComponent.generated.h"

class ASkirmishCharacter;
class UGroupCommandComponent;
class USkirmishBattleComponent;
class USkirmishSightComponent;
struct FSkirmishStrike;

// The match loop over two sides: their orders, what they see, their fighting and how it ends. The game and the
// test world both run it through Advance.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishMatchComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The match of the world's game state, or nullptr.
    static USkirmishMatchComponent* Find(const UWorld* World);
    void Setup(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy, USkirmishBattleComponent* InBattle, USkirmishSightComponent* InSight);
    UGroupCommandComponent* GetCommands() const { return Commands; }
    // The enemy Team's orders, and its figures on the field.
    UGroupCommandComponent* GetEnemyCommands() const { return EnemyCommands; }
    USkirmishBattleComponent* GetBattle() const { return Battle; }
    USkirmishSightComponent* GetSight() const { return Sight; }
    // Battle and sight take both sides afresh.
    void SetSides();
    // New sides have taken the field, however they got there.
    FSimpleMulticastDelegate OnSidesSet;
    void SetEnemySquad(const TArray<ASkirmishCharacter*>& InSquad);
    // New figures are on the ground: the enemy's join here, and whoever leads the player's takes its own from
    // OnSidesChanged. Team is the player's, null when the figures are not one that was picked.
    void Field(const TArray<ASkirmishCharacter*>& Squad, const TArray<ASkirmishCharacter*>& Enemy, const struct FArmyTeam* Team);
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSidesChanged, const TArray<ASkirmishCharacter*>&, const struct FArmyTeam*);
    FOnSidesChanged OnSidesChanged;
    // Broadcast before new Teams take the field, so that whatever was running ends.
    FSimpleMulticastDelegate OnTeamsSpawning;
    // One frame: orders, then with bFight sight, blows unless held, and the outcome.
    void Advance(float DeltaSeconds, bool bFight = true);
    // Nobody strikes and no ground is scouted: the unit sandbox while the unit is being placed.
    bool bHeld = false;
    // Broadcasts OnOver if a side is gone.
    void UpdateOutcome();
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchOver, ESkirmishOutcome);
    FOnMatchOver OnOver;
    // Ongoing until a side has no Group left, or the player gives up.
    ESkirmishOutcome GetOutcome() const { return Outcome; }
    void SetOutcome(ESkirmishOutcome InOutcome) { Outcome = InOutcome; }

private:
    // Who struck gives itself away, and a scout that is hit reports who did it.
    void OnStruck(TConstArrayView<FSkirmishStrike> Strikes);

    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> Commands;
    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> EnemyCommands;
    UPROPERTY()
    TObjectPtr<USkirmishBattleComponent> Battle;
    UPROPERTY()
    TObjectPtr<USkirmishSightComponent> Sight;
    ESkirmishOutcome Outcome = ESkirmishOutcome::Ongoing;
};
