#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SkirmishRules.h"
#include "SkirmishTeam.h"
#include "SandboxGameMode.generated.h"

class AGeneratedMap;

UCLASS()
class SKIRMISHSANDBOX_API ASandboxGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    // Side length of the square arena floor, in meters.
    static constexpr float ArenaSizeMeters = 40.f;

    ASandboxGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;

    // When true (the default) matches are played on a generated map; `-SandboxFlatArena` and most tests use the flat arena.
    void SetGeneratedMapEnabled(bool bEnabled) { bGeneratedMapEnabled = bEnabled; }
    // The seed of the next match's map; without it (and without `-SandboxSeed=`) the seed is random.
    void SetNextSeed(int32 Seed) { NextSeed = Seed; }
    // Reads -SandboxSeed=<integer>. False if it is absent or not a 32-bit integer.
    static bool ParseSeed(const TCHAR* CommandLine, int32& Out);
    // Reads -SandboxEnemies=<EEnemyMix name>. False if it is absent or names no mix.
    static bool ParseEnemyMix(const TCHAR* CommandLine, EEnemyMix& Out);

    // When true (the default) a joining player first sees the team builder. Tests and `-SandboxTeam=` skip it.
    void SetTeamBuilderEnabled(bool bEnabled) { bTeamBuilderEnabled = bEnabled; }
    // Spawns the team in formations at the -X end (on a generated map: a new map's first start zone), each dummy sized and
    // statted by its size, and hands them to the controller.
    void SpawnTeam(class ASandboxController* Controller, const FSkirmishTeam& Team);
    // Removes every dummy (placed in the level or spawned).
    void ClearDummies();
    // Points the controller's view at a fixed camera above the team's end.
    void FocusBuilderCamera(class ASandboxController* Controller);
    // Gives the first team builder of a launch a map to look at. Its seed is always random: SetNextSeed and
    // -SandboxSeed= are for the match, which replaces this map. Does nothing if a map was generated already.
    void EnsureBackdrop();
    // True when -SandboxSeed= fixes every match's map (never in shipping builds).
    bool HasFixedSeed() const;
    // A new map to look at before a match, without enemies or shots: the fixed seed if there is one, else random.
    // Leaves the next match's seed alone. Returns the map's seed, or 0 when matches use the flat arena.
    int32 NewPreviewMap();
    // Where the Index-th of Count characters stands: rows of up to eight, facing +X.
    static FVector FormationSpot(int32 Index, int32 Count);

protected:
    virtual void BeginPlay() override;

private:
    void CreateArena();
    // Removes any placed flat arena and returns the generated map, spawning it on first use. The player can join before
    // BeginPlay, so everything that needs the map asks here.
    AGeneratedMap* EnsureMap();
    // Generates the next match's map and replaces the enemies and projectiles of the last one.
    AGeneratedMap* StartGeneratedMatch();
    int32 TakeSeed();
    void ClearMatchActors();
    static int32 RandomSeed();
public:
    // Places the enemy blocks in a line, along the +X wall of the flat arena or in the far start zone of a generated map.
    // Does nothing if the level already holds enemies.
    void SpawnEnemies();
    // Where the line of enemies stands along X, on the map in play or the flat arena.
    float EnemyLineX() const;
    // The states of the enemies spawned from now on; call before spawning. Without it: the project setting.
    void SetEnemyMix(EEnemyMix Mix) { EnemyMix = Mix; }
    // The states the next spawn gives: what was set last, else the project setting.
    EEnemyMix GetEnemyMix() const;
    // Puts fresh enemies on the flat arena, which outlives a match. A generated map replaces them with each match.
    void ResetFlatArenaEnemies();
private:
    // Team from the -SandboxTeam=S4,M4,L3 launch flag, if given and valid.
    bool ReadCommandLineTeam(FSkirmishTeam& OutTeam) const;
    bool bTeamBuilderEnabled = true;
    bool bGeneratedMapEnabled = true;
    TOptional<int32> NextSeed;
    TOptional<EEnemyMix> EnemyMix;

    UPROPERTY()
    TObjectPtr<AActor> BuilderCamera;
    FTimerHandle DebugDumpTimer;
    FTimerHandle DebugShotTimer;
    bool bFollowRequested = false;
};
