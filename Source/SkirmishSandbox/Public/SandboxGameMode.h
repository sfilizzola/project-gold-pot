#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SandboxGameMode.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASandboxGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASandboxGameMode();
    virtual void RestartPlayer(AController* NewPlayer) override;

protected:
    virtual void BeginPlay() override;

private:
    void CreateArena();
};
