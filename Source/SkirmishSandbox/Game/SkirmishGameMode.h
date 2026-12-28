#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SkirmishGameMode.generated.h"

class USkirmishFieldComponent;

// Which controller and HUD the game uses, and what a joining player gets.
UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASkirmishGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    // When true (the default) a joining player first sees the team builder. Tests and `-SandboxTeam=` skip it.
    void SetTeamBuilderEnabled(bool bEnabled) { bTeamBuilderEnabled = bEnabled; }

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishFieldComponent> Field;
    bool bTeamBuilderEnabled = true;
};
