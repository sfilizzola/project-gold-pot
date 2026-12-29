#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "SkirmishGameState.generated.h"

class UGroupCommandComponent;
class USkirmishBattleComponent;
class USkirmishMatchComponent;
class USkirmishNearbyRulesComponent;
class USkirmishOpponentComponent;
class USkirmishRosterComponent;
class USkirmishSightComponent;
class USkirmishVersusComponent;

// The match itself: both sides' figures and orders, their sight and fighting. It belongs to no player.
UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    ASkirmishGameState();
    USkirmishMatchComponent* GetMatch() const { return Match; }
    USkirmishVersusComponent* GetVersus() const { return Versus; }

protected:
    virtual void PostInitializeComponents() override;

private:
    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> Roster;
    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> EnemyRoster;
    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> Commands;
    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> EnemyCommands;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishBattleComponent> Battle;
    UPROPERTY()
    TObjectPtr<USkirmishNearbyRulesComponent> Nearby;
    UPROPERTY()
    TObjectPtr<USkirmishSightComponent> Sight;
    UPROPERTY()
    TObjectPtr<USkirmishOpponentComponent> Opponent;
    UPROPERTY()
    TObjectPtr<USkirmishMatchComponent> Match;
    UPROPERTY()
    TObjectPtr<USkirmishVersusComponent> Versus;
};
