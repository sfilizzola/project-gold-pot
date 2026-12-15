#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SandboxGameMode.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASandboxGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    // Side length of the square arena floor, in meters.
    static constexpr float ArenaSizeMeters = 40.f;

    ASandboxGameMode();
    virtual void RestartPlayer(AController* NewPlayer) override;

protected:
    virtual void BeginPlay() override;

private:
    void CreateArena();
    FTimerHandle DebugDumpTimer;
    FTimerHandle DebugShotTimer;
    bool bFollowRequested = false;
};
