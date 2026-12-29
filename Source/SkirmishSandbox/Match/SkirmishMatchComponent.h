#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Match/SkirmishMatch.h"
#include "SkirmishMatchComponent.generated.h"

class ASkirmishCharacter;
class UGroupCommandComponent;
class USkirmishBattleComponent;
class USkirmishNearbyRulesComponent;
class USkirmishOpponentComponent;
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
    void Setup(UGroupCommandComponent* First, UGroupCommandComponent* Second, USkirmishBattleComponent* InBattle, USkirmishSightComponent* InSight, USkirmishOpponentComponent* InBrain,
        USkirmishNearbyRulesComponent* InNearby);
    // Which side this machine plays. Set before Teams are spawned.
    void SetLocalSide(int32 Side) { LocalSide = Side; }
    int32 GetLocalSide() const { return LocalSide; }
    // The side the computer plays, unset for none. Set before Teams are spawned.
    void SetOpponent(TOptional<int32> Side);
    TOptional<int32> GetOpponentSide() const { return Opponent; }
    UGroupCommandComponent* GetSideCommands(int32 Side) const { return SideCommands[Side]; }
    // Mine and theirs, for reading. Anything that changes the match names the side.
    UGroupCommandComponent* GetCommands() const { return SideCommands[LocalSide]; }
    UGroupCommandComponent* GetEnemyCommands() const { return SideCommands[1 - LocalSide]; }
    USkirmishBattleComponent* GetBattle() const { return Battle; }
    USkirmishSightComponent* GetSight() const { return Sight; }
    // Battle, nearby rules and sight take both sides afresh.
    void SetSides();
    // Sight forgets everything and starts over, from who is near whom now.
    void ResetSight();
    // New sides have taken the field, however they got there.
    FSimpleMulticastDelegate OnSidesSet;
    void SetEnemySquad(const TArray<ASkirmishCharacter*>& InSquad);
    // New figures are on the ground, side 0's first: the other side's join here, and whoever leads the local side's
    // takes its own from OnSidesChanged, with its Team (null when the figures are not one that was picked).
    void Field(const TArray<ASkirmishCharacter*>& First, const TArray<ASkirmishCharacter*>& Second,
        const struct FArmyTeam* FirstTeam, const struct FArmyTeam* SecondTeam);
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSidesChanged, const TArray<ASkirmishCharacter*>&, const struct FArmyTeam*);
    FOnSidesChanged OnSidesChanged;
    // Broadcast before new Teams take the field, so that whatever was running ends.
    FSimpleMulticastDelegate OnTeamsSpawning;
    // Without authority: both sides' rosters from the figures this machine has.
    void MirrorFigures();
    // One frame: orders, then with bFight sight, blows unless held, and the outcome. Without authority only
    // MirrorFigures and the scouting: the host decides the rest.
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
    TObjectPtr<UGroupCommandComponent> SideCommands[2];
    int32 LocalSide = 0;
    TOptional<int32> Opponent;
    UPROPERTY()
    TObjectPtr<USkirmishOpponentComponent> Brain;
    UPROPERTY()
    TObjectPtr<USkirmishBattleComponent> Battle;
    UPROPERTY()
    TObjectPtr<USkirmishNearbyRulesComponent> Nearby;
    UPROPERTY()
    TObjectPtr<USkirmishSightComponent> Sight;
    ESkirmishOutcome Outcome = ESkirmishOutcome::Ongoing;
};
