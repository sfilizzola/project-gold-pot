#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "Components/ActorComponent.h"
#include "SkirmishFieldComponent.generated.h"

class AGeneratedMap;
class ASkirmishCharacter;
class USkirmishMatchComponent;
struct FArmyUnitType;

// The ground a match is played on and who is put on it: the map and its seeds, spawning, and the camera that looks at
// them before a match. It sits on the game mode.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishFieldComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The one on the world's game mode, or nullptr.
    static USkirmishFieldComponent* Find(const UWorld* World);

    // When true (the default) matches are played on a generated map; `-SandboxFlatArena` and most tests use the flat arena.
    void SetGeneratedMapEnabled(bool bEnabled) { bGeneratedMapEnabled = bEnabled; }
    bool IsGeneratedMapEnabled() const { return bGeneratedMapEnabled; }
    // When true (the default) the computer plays the other side of a match; tests and some launch flags turn it off.
    void SetOpponentEnabled(bool bEnabled) { bOpponentEnabled = bEnabled; }
    bool IsOpponentEnabled() const { return bOpponentEnabled; }
    // The seed of the next match's map; without it (and without `-SandboxSeed=`) the seed is random.
    void SetNextSeed(int32 Seed) { NextSeed = Seed; }
    // Reads -SandboxSeed=<integer>. False if it is absent or not a 32-bit integer.
    static bool ParseSeed(const TCHAR* CommandLine, int32& Out);
    // True when -SandboxSeed= fixes every match's map (never in shipping builds).
    bool HasFixedSeed() const;
    // A new map to look at before a match, without enemies or shots: the fixed seed if there is one, else random.
    // Leaves the next match's seed alone. Returns the map's seed, or 0 when matches use the flat arena.
    int32 NewPreviewMap();
    // Gives the first team builder of a launch a map to look at. Its seed is always random: SetNextSeed and
    // -SandboxSeed= are for the match, which replaces this map. Does nothing if a map was generated already.
    void EnsureBackdrop();
    // Removes any placed flat arena and returns the generated map, spawning it on first use. The player can join before
    // BeginPlay, so everything that needs the map asks here.
    AGeneratedMap* EnsureMap();
    // The same without a game mode: a guest builds its own map.
    static AGeneratedMap* EnsureMapIn(UWorld* World);
    // The models lined up in the level are for looking at in the editor (scripts/create_skirmish_map.py).
    static void RemoveEditorLineup(UWorld* World);
    // The seed of a map no player chose: the fixed one if there is one, else random. Drops one set by SetNextSeed.
    int32 PickSeed();
    void CreateArena();

    // Spawns the team in formations at the -X end (on a generated map: a new map's first start zone), each character sized and
    // statted by its size, and puts them on the match's sides.
    void SpawnTeams(USkirmishMatchComponent& Match, const FArmyTeam& Mine, const FArmyTeam& Theirs);
    // The original sandbox squad, four independent Medium characters (each its own group of one), and no enemy.
    void SpawnBasicSquad(USkirmishMatchComponent& Match);
    // One Group's figures, each where Place puts its formation offset.
    TArray<ASkirmishCharacter*> SpawnGroup(const FArmyUnitType& Unit, ESkirmishArmy Army, int32 Side, int32 Group,
        TFunctionRef<FTransform(const FVector2D& Offset, const ASkirmishCharacter* Body)> Place);
    // Standing on the map at P, a little above the ground so it settles instead of starting inside it. The scale is part of
    // the spawn: a full-size capsule spawned at a Small character's height would be pushed up out of the ground.
    static FTransform StandingSpawn(const AGeneratedMap& Map, const FVector2D& P, EArmyRole Role, const ASkirmishCharacter* Body);
    // Removes every character (placed in the level or spawned), the enemy's included.
    void ClearCharacters();
    // Removes the other side's figures and every shot.
    void ClearMatchActors();

    // The Team named by -SandboxEnemyTeam=, else a random one.
    FArmyTeam MakeEnemyTeam() const;
    // Team from a launch flag such as -SandboxTeam=S4,M4,L3, if given and valid.
    static bool ReadCommandLineTeam(const TCHAR* Switch, FArmyTeam& OutTeam);
    // Where the Index-th of Count characters stands: rows of up to eight, facing +X.
    static FVector FormationSpot(int32 Index, int32 Count);
    // Where the enemy Team's anchors stand along X, on the map in play or the flat arena.
    float EnemyLineX() const;
    // Points the player's view at a fixed camera above the team's end.
    void FocusBuilderCamera(APlayerController* Player);

private:
    // Generates the next match's map and clears the shots of the last one.
    AGeneratedMap* StartGeneratedMatch();
    int32 TakeSeed();
    static int32 RandomSeed();

    bool bGeneratedMapEnabled = true;
    bool bOpponentEnabled = true;
    TOptional<int32> NextSeed;
    UPROPERTY()
    TObjectPtr<AActor> BuilderCamera;
};
