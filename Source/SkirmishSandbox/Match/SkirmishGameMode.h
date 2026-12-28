#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Army/ArmyTeam.h"
#include "SkirmishGameMode.generated.h"

class AGeneratedMap;

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    // Side length of the square arena floor, in meters.
    static constexpr float ArenaSizeMeters = 40.f;

    ASkirmishGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;

    // When true (the default) matches are played on a generated map; `-SkirmishFlatArena` and most tests use the flat arena.
    void SetGeneratedMapEnabled(bool bEnabled) { bGeneratedMapEnabled = bEnabled; }
    // The seed of the next match's map; without it (and without `-SkirmishSeed=`) the seed is random.
    void SetNextSeed(int32 Seed) { NextSeed = Seed; }
    // Reads -SkirmishSeed=<integer>. False if it is absent or not a 32-bit integer.
    static bool ParseSeed(const TCHAR* CommandLine, int32& Out);
    // When true (the default) a joining player first sees the team builder. Tests and `-SkirmishTeam=` skip it.
    void SetTeamBuilderEnabled(bool bEnabled) { bTeamBuilderEnabled = bEnabled; }
    // Spawns the team in formations at the -X end (on a generated map: a new map's first start zone), each character sized and
    // statted by its size, and hands them to the controller.
    void SpawnTeams(class ASkirmishController* Controller, const FArmyTeam& Player, const FArmyTeam& Enemy);
    // The unit sandbox: the test course, the player's one Group (at MySpot, else the course's start) and the foes.
    void SpawnSandboxTest(class ASkirmishController* Controller, const struct FSandboxTestFight& Fight, TOptional<FVector2D> MySpot = TOptional<FVector2D>());
    // The Team named by -SkirmishEnemyTeam=, else a random one.
    FArmyTeam MakeEnemyTeam() const;
    // Removes every character (placed in the level or spawned), the enemy's included.
    void ClearCharacters();
    // Points the controller's view at a fixed camera above the team's end.
    void FocusBuilderCamera(class ASkirmishController* Controller);
    // Gives the first team builder of a launch a map to look at. Its seed is always random: SetNextSeed and
    // -SkirmishSeed= are for the match, which replaces this map. Does nothing if a map was generated already.
    void EnsureBackdrop();
    // True when -SkirmishSeed= fixes every match's map (never in shipping builds).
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
    // Generates the next match's map and clears the shots of the last one.
    AGeneratedMap* StartGeneratedMatch();
    int32 TakeSeed();
    void ClearMatchActors();
    static int32 RandomSeed();
public:
    // Where the enemy Team's anchors stand along X, on the map in play or the flat arena.
    float EnemyLineX() const;
private:
    // One Group's figures, each where Place puts its formation offset.
    TArray<class ASkirmishCharacter*> SpawnGroup(const struct FArmyUnitType& Unit, ESkirmishArmy Army, int32 Side, int32 Group,
        TFunctionRef<FTransform(const FVector2D& Offset, const class ASkirmishCharacter* Body)> Place);
    // Team from the -SkirmishTeam=S4,M4,L3 launch flag, if given and valid.
    bool ReadCommandLineTeam(const TCHAR* Switch, FArmyTeam& OutTeam) const;
    bool bTeamBuilderEnabled = true;
    bool bGeneratedMapEnabled = true;
    TOptional<int32> NextSeed;

    UPROPERTY()
    TObjectPtr<AActor> BuilderCamera;
    FTimerHandle DebugDumpTimer;
    FTimerHandle DebugShotTimer;
    bool bFollowRequested = false;
};
