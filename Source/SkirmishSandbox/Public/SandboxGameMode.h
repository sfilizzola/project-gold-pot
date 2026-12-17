#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SkirmishTeam.h"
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

    // When true (the default) a joining player first sees the team builder. Tests and `-SandboxTeam=` skip it.
    void SetTeamBuilderEnabled(bool bEnabled) { bTeamBuilderEnabled = bEnabled; }
    // Spawns the team in a formation at the -X end of the arena, each dummy sized and statted by its size, and hands them to the controller.
    void SpawnTeam(class ASandboxController* Controller, const FSkirmishTeam& Team);
    // Removes every dummy (placed in the level or spawned).
    void ClearDummies();
    // Points the controller's view at a fixed camera above the arena.
    void FocusBuilderCamera(class ASandboxController* Controller);
    // Where the Index-th of Count characters stands: rows of up to eight, facing +X.
    static FVector FormationSpot(int32 Index, int32 Count);

protected:
    virtual void BeginPlay() override;

private:
    void CreateArena();
public:
    // Places the enemy blocks along the +X wall, stopped and facing the team. Levels that already hold enemies keep them.
    void SpawnEnemies();
private:
    // Team from the -SandboxTeam=S4,M4,L3 launch flag, if given and valid.
    bool ReadCommandLineTeam(FSkirmishTeam& OutTeam) const;
    bool bTeamBuilderEnabled = true;

    UPROPERTY()
    TObjectPtr<AActor> BuilderCamera;
    FTimerHandle DebugDumpTimer;
    FTimerHandle DebugShotTimer;
    bool bFollowRequested = false;
};
