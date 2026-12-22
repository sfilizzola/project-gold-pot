# Random Map Generator Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The game builds a new, playable 200 x 200 m map with hills, water, obstacles, slow ground and decoration each time a match starts.

**Architecture:** A pure C++ planner turns a seed and rules into an `FMapPlan` (height grid, cell flags, object list). `AGeneratedMap` builds meshes and collision from that plan. Units path with A* over the plan's cell grid (no Unreal navmesh, no new level assets), so planning and pathing are testable without a running game.

**Tech Stack:** Unreal Engine 5.9, C++, `ProceduralMeshComponent`, automation tests, `scripts/ue`.

**Spec:** `docs/superpowers/specs/2026-12-22-map-generator-design.md` (read it with this plan)

## Global Constraints

- Read `AGENTS.md`. No worktrees. Work and commit on `dev`. Never push to or merge into `main`.
- Map 200 x 200 m, centred on the origin, cm units. Start zones 40 m wide (Y) x 20 m deep (X), flat at Z = 0, at the -X and +X ends.
- Base ground 0. Hills at most 8 m. No slope over 30 degrees. Water bed -50 cm, surface -15 cm.
- Difficult terrain, water included: 0.5 speed. Big-object gaps: at least 400 cm or touching. Route between start zones at least 800 cm wide.
- Same seed + rules + build = same plan. All randomness comes from one `FRandomStream`; never `FMath::Rand`.
- All numbers above live in Project Settings (`UMapGenSettings`).
- Target: map ready within 5 s of Start and 60 fps on the development Mac, both measured.
- Verify with `scripts/ue build` and `scripts/ue test <filter>` (editor closed). Never report a check you did not observe.
- Commit messages end with `Co-Authored-By:` naming the model that did the work.

## Review Focus

1. Move order onto a boulder, into a wall or past the map edge: the units go to the nearest open spot, never stall or walk forever (Task 5).
2. A unit standing right against an obstacle (inside its clearance margin) asks for a path: it gets out (Task 5).
3. Start, B, Start repeatedly: exactly one map, no leftover objects, enemies or projectiles (Task 4).
4. Bad Project Settings values (zero cell size, negative counts, route wider than the map): defaults are used and a warning logged, no hang or crash (Task 1).
5. `-SandboxSeed=` with 0, a negative number or junk: numbers are used as given, junk means a random seed (Task 4).

---

## File Structure

All under `Source/SkirmishSandbox/`.

| File | Responsibility |
| --- | --- |
| `Public/MapGenSettings.h`, `Private/MapGenSettings.cpp` | `FMapRules` and the settings page |
| `Public/MapPlan.h`, `Private/MapPlan.cpp` | Plan data, queries, footprints, `PlanMap` retry loop |
| `Private/MapLayers.h` | Internal declarations of the layer functions |
| `Private/MapTerrain.cpp` | Layers 0-2: start zones, route, hills, road, water |
| `Private/MapScatter.cpp` | Layers 3-5: big, difficult, small objects |
| `Public/MapPath.h`, `Private/MapPath.cpp` | A* over the cell grid |
| `Public/GeneratedMap.h`, `Private/GeneratedMap.cpp` | Actor: meshes, collision, lights, edge walls |
| `Private/MapShapes.h`, `Private/MapShapes.cpp` | Flat-shaded geometry per object kind |
| `Private/Tests/MapPlanTests.cpp`, `Private/Tests/MapPlayTests.cpp`, `Private/Tests/SandboxTestWorld.h` | Tests |

---

### Task 1: Rules, plan data and terrain (layers 0-2)

**Files:** Create `MapGenSettings.h/.cpp`, `MapPlan.h/.cpp`, `MapLayers.h`, `MapTerrain.cpp`, `Tests/MapPlanTests.cpp`.

**Produces:**

```cpp
USTRUCT() struct FMapRules   // every member UPROPERTY(EditAnywhere)
{
    float SizeCm = 20000, HeightCellCm = 200, FlagCellCm = 100, MaxHillCm = 800, MaxSlopeDegrees = 30,
          WaterBedCm = -50, WaterSurfaceCm = -15, SlowSpeedFactor = .5f, MinGapCm = 400, RouteWidthCm = 800,
          StartDepthCm = 2000, StartWidthCm = 4000, EdgeMarginCm = 500, RiverChance = .5f, RoadChance = .5f;
    int32 MaxPonds = 4, MaxBigObjects = 220, MaxRuinClusters = 3, MaxSlowPatches = 40, MaxSmallObjects = 1500;
    bool Validate(FString* OutError = nullptr) const;
};
class UMapGenSettings : public UDeveloperSettings   // Config = Game; static const FMapRules& GetRules();  (defaults + warning if invalid)

enum EMapCell : uint8 { Cell_Start = 1, Cell_Route = 2, Cell_Road = 4, Cell_Water = 8, Cell_Slow = 16, Cell_Blocked = 32 };
UENUM() enum class EMapObjectKind : uint8 { Boulder, Pine, RuinWall, RuinArch, Fence, Brush, Rubble, GrassTuft, Pebble, Torch };
struct FMapObject { EMapObjectKind Kind; FVector2D Position; float YawDegrees; FVector Size; };
struct FMapPlan
{
    int32 Seed = 0, Attempt = 0;
    float SizeCm = 0, HeightCellCm = 0, FlagCellCm = 0;
    TArray<float> Heights;   // (HeightSide())^2 vertices, row = X
    TArray<uint8> Flags;     // (FlagSide())^2 cells, EMapCell bits
    TArray<FMapObject> Objects;
    TArray<FVector2D> Route;
    FBox2D StartZones[2];    // [0] = -X end (player), [1] = +X end (enemy)
    int32 HeightSide() const; int32 FlagSide() const;
    bool IsInside(FVector2D P) const;
    float HeightAt(FVector2D P) const;        // interpolated with the same triangle split the mesh uses; clamped inside
    uint8 FlagsAt(FVector2D P) const;         // Cell_Blocked outside the map
    FVector2D CellCentre(int32 X, int32 Y) const;
};
FMapPlan PlanMap(int32 Seed, const FMapRules& Rules);
```

- [ ] **Step 1: Failing tests** in `MapPlanTests.cpp` (names `SkirmishSandbox.Map.*`, flags as the existing tests), looping seeds 0..49:
  - `SameSeedSamePlan`: two `PlanMap(7)` have equal `Heights`, `Flags`; `PlanMap(8).Heights` differs.
  - `StartZonesFlatAndDry`: every height vertex in both zones is 0; every cell has `Cell_Start`, never `Cell_Water`.
  - `HeightsInLimits`: all heights in [-50, 800]; no triangle's normal is more than 30.01 degrees from vertical; water vertices are -50, all others >= 0.
  - `RouteLinksZones`: `Route` starts in zone 0, ends in zone 1; every cell within 400 cm of it has `Cell_Route`.
  - `SeedsVary`: across the 50 seeds some have water and some none; some have road and some none.
  - `BadRulesRejected`: `FlagCellCm = 0`, `MaxBigObjects = -1`, `RouteWidthCm = 30000` each fail `Validate`; `PlanMap` with such rules returns the same plan as with defaults.
- [ ] **Step 2:** Run `scripts/ue build`. Expected: BUILD FAIL, `MapPlan.h` not found.
- [ ] **Step 3: Implement.** Order: zones, then route (3-5 random lateral waypoints, smoothed), then heights (Perlin noise with a stream-chosen offset, clamped to >= 0), road, water (0..MaxPonds ellipses; a meandering river with probability `RiverChance`). Water and road never touch zones; water may cross the route. Slope limit: pin zone vertices at 0 and water vertices at -50, then repeatedly lower any vertex above `neighbour + tan(30) * step / sqrt(2)` (8 neighbours) until nothing changes. This only lowers, so it terminates, and it bounds triangle slope on both axes.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Map`. Expected: BUILD PASS, TESTS PASS 6.
- [ ] **Step 5:** Commit `Add map plan terrain layers`.

### Task 2: Objects and playability (layers 3-5)

**Files:** Create `MapScatter.cpp`; modify `MapPlan.h/.cpp`, `MapLayers.h`, `Tests/MapPlanTests.cpp`.

**Produces:**

```cpp
struct FMapFootprint { FVector2D Centre; FVector2D HalfExtent; float YawDegrees; };
TArray<FMapFootprint> MapFootprints(const FMapObject& Object);   // RuinArch: two pillars with a >= 400 cm opening; others: one
bool IsBlockingKind(EMapObjectKind Kind);   // Boulder, Pine, RuinWall, RuinArch, Fence
bool IsSlowingKind(EMapObjectKind Kind);    // Brush, Rubble
float FootprintGapCm(const FMapFootprint& A, const FMapFootprint& B);   // <= 0 when touching or overlapping
bool IsFullyConnected(const FMapPlan& Plan);   // every non-blocked cell is reachable (4-neighbour) from zone 0
```

- [ ] **Step 1: Failing tests:**
  - `FiveHundredSeedsPlayable`: for seeds 0..499, `IsFullyConnected`; both zone centres unblocked.
  - `BlockersRespectReservations` (seeds 0..49): no blocking or slowing footprint covers a `Cell_Start` or `Cell_Route` cell; no blocker or slow patch stands in water.
  - `GapsHeld` (seeds 0..49): for footprints of two different blockers, gap <= 0 or >= 400.
  - `FlagsMatchObjects`: every cell centre inside a blocking footprint has `Cell_Blocked`; inside a slowing one, `Cell_Slow`.
  - `EverySeedHasCover`: at least 40 blockers per seed; no two of seeds 0..9 have equal `Objects`.
  - `RepairKeepsDeterminism`: with `MinGapCm = 0, MaxBigObjects = 3000`, `PlanMap(3)` is connected and equal on two calls.
- [ ] **Step 2:** `scripts/ue build` fails on the missing functions.
- [ ] **Step 3: Implement.** Big objects first (ruin clusters, then pines in groves, boulders, fences) by rejection sampling with a fixed number of tries; then slow patches; then small objects (never on blocked cells). `PlanMap` retries with `HashCombine(Seed, Attempt)` when not connected, at most 20 times, then removes blockers from sealed neighbourhoods until connected. A ring of rocks and pines inside `EdgeMarginCm` dresses the edge and obeys the same rules.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Map`. Expected: TESTS PASS 12. Note the 500-seed test duration in the commit message.
- [ ] **Step 5:** Commit `Add map object layers and playability checks`.

### Task 3: Build the map in the world

**Files:** Create `GeneratedMap.h/.cpp`, `MapShapes.h/.cpp`, `Tests/SandboxTestWorld.h` (move `FSandboxTestWorld` there from `SandboxPlayTests.cpp`), `Tests/MapPlayTests.cpp`. Modify `SkirmishSandbox.Build.cs` and `SkirmishSandbox.uproject` (add `ProceduralMeshComponent`), `MapGenSettings.h`.

**Consumes:** `FMapPlan`, `PlanMap`, `MapFootprints`.

**Produces:**

```cpp
class AGeneratedMap : public AActor
{
    void Generate(int32 Seed);                 // plans and builds; calling again replaces everything
    const FMapPlan& GetPlan() const;
    FVector GroundPoint(FVector2D P) const;    // Z = plan height
    float GetPlanMs() const; float GetBuildMs() const;
    static AGeneratedMap* Find(const UWorld* World);   // nullptr on the flat arena
};
// MapGenSettings: UPROPERTY TMap<EMapObjectKind, TSoftObjectPtr<UStaticMesh>> MeshOverrides;
```

- [ ] **Step 1: Failing tests:** `Map.GroundMatchesPlan` (after `Generate(5)`, downward `ECC_Visibility` traces at 50 points away from objects hit within 5 cm of `HeightAt`); `Map.BlockersCollide` (a horizontal pawn-capsule sweep through a boulder hits it; through a brush patch and a grass tuft hits nothing); `Map.RegenerateReplaces` (generate twice: component count equals that of a single generate with the second seed).
- [ ] **Step 2:** `scripts/ue build` fails.
- [ ] **Step 3: Implement.** Ground: one flat-shaded procedural mesh (unshared vertices), sections by colour, synchronous collision. Water: flat quads over water cells at -15, no collision. Objects: faceted shapes merged per colour into one collidable and one non-collidable component; a mesh override for a kind replaces its shape with instances. Colour sections use dynamic instances of `/Engine/BasicShapes/BasicShapeMaterial` (`Color`), with the hex values from `docs/maps/gate/kit.md`. Four invisible edge walls block pawns and ignore visibility. Sun, sky atmosphere and sky light copied from `SandboxArena.cpp`.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Map`. Expected: TESTS PASS 15.
- [ ] **Step 5:** Commit `Build the planned map in the world`.

### Task 4: Play on the generated map

**Files:** Modify `SandboxGameMode.h/.cpp`, `SandboxHUD.cpp`, `SandboxDebug.cpp`, `scripts/lib/cmd_run.sh`, `scripts/lib/cmd_shot.sh`, `Tests/SandboxPlayTests.cpp`, `Tests/MapPlayTests.cpp`, `Tests/SandboxTestWorld.h`.

**Produces:** `ASandboxGameMode::SetGeneratedMapEnabled(bool)` (default true; `-SandboxFlatArena` sets false), `SetNextSeed(int32)`, `static bool ParseSeed(const TCHAR* CommandLine, int32& Out)`.

Behaviour: in generated mode, `BeginPlay` destroys any placed `ASandboxArena` and spawns `AGeneratedMap`. `SpawnTeam` calls `Generate` (seed: `-SandboxSeed=`, else `SetNextSeed`, else random), destroys old enemies and projectiles, then places the team in zone 0 facing +X and the enemy blocks in a line in zone 1. Flat mode behaves exactly as today. `FSandboxTestWorld` takes `bool bGenerated = false`, so existing tests stay on the flat arena.

- [ ] **Step 1: Failing tests:** `Map.LargestTeamsSpawnInZone` (teams `C1,S7` and `C1,L7`: every dummy inside zone 0, no capsules overlapping, resting on ground after 60 ticks); `Map.EnemiesInFarZone`; `Map.RestartLeavesOneMap` (spawn, builder, spawn three times: one `AGeneratedMap`, `EnemyCount` enemies, no projectiles); `Map.ParseSeed` (`-SandboxSeed=0` gives 0, `=-4` gives -4, `=abc` and absent return false).
- [ ] **Step 2:** `scripts/ue build` fails.
- [ ] **Step 3: Implement.** The builder camera sits above zone 0. HUD draws `Map seed N` top right. The state dump gains `"map": {seed, attempt, planMs, buildMs, objects}` and each generation logs `SANDBOX_MAP seed=… planMs=… buildMs=…`. Add `-SandboxMapShot`: camera at (0, 0, 19000), pitch -90. Make `cmd_shot.sh` and `cmd_run.sh` pass extra arguments after their positional one to the game.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test && scripts/ue run`. Expected: all pass. Then `scripts/ue shot Saved/map-seed1.png -SandboxSeed=1 -SandboxMapShot`, and the same for seeds 2 and 3, plus one ground-level shot, and look at them. Record `planMs + buildMs` (target under 5000).
- [ ] **Step 5:** Commit `Play matches on generated maps`.

### Task 5: Pathfinding

**Files:** Create `MapPath.h/.cpp`; modify `GeneratedMap.h/.cpp`, `SandboxDummy.h/.cpp`, `SandboxController.cpp`, both map test files.

**Produces:**

```cpp
class FMapPathfinder
{
public:
    FMapPathfinder(const FMapPlan& Plan, float SlowSpeedFactor);
    bool IsLineClear(FVector2D From, FVector2D To, float ClearanceCm) const;   // no blocked and no slow cell
    FVector2D NearestOpen(FVector2D P, float ClearanceCm) const;                // clamped into the map
    bool Find(FVector2D From, FVector2D To, float ClearanceCm, TArray<FVector2D>& OutPoints) const;
};
// AGeneratedMap: const FMapPathfinder& GetPathfinder() const;
// ASandboxDummy: FVector SteerPoint(const FVector& Goal, float DeltaSeconds);  // next waypoint; Goal itself with no map or a clear line
```

- [ ] **Step 1: Failing tests** on a hand-built flat `FMapPlan` with one wall: path goes round and every segment is clear; a slow band with a short detour is skirted, with a long detour is crossed (cost = 1 / factor); goal inside the wall ends at `NearestOpen`; goal outside the map ends inside it; start inside the clearance margin still finds a path. World test `Map.OrderCrossesMap`: seed 5, a group ordered from zone 0 to zone 1 has its anchor within 300 cm of the goal within 90 simulated seconds.
- [ ] **Step 2:** `scripts/ue build` fails.
- [ ] **Step 3: Implement.** 8-neighbour A* without corner cutting, blocked cells dilated by the clearance (cache one dilated grid per radius), then string-pull. `SteerPoint` re-paths at most every 0.5 s or when the goal moves over 200 cm. Use it for move orders, follow spots (keep today's formation maths when the line is clear) and attack approach. `OrderMoveTo` passes each goal through `NearestOpen`.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test`. Expected: all pass.
- [ ] **Step 5:** Commit `Path units around map obstacles`.

### Task 6: Slow terrain

**Files:** Modify `SandboxDummy.h/.cpp`, `SandboxController.cpp`, `GeneratedMap.h/.cpp`, `Tests/MapPlayTests.cpp`.

**Produces:** `float AGeneratedMap::SpeedFactorAt(const FVector&) const` (0.5 on `Cell_Water | Cell_Slow`, else 1); `void ASandboxDummy::SetTerrainFactor(float)`; `float ASandboxDummy::GetTerrainFactor() const`.

- [ ] **Step 1: Failing test** `Map.SlowGroundHalvesSpeed`: a Medium in water has `MaxWalkSpeed` 225 and 450 on leaving, possessed or not; with one member of a group in brush, the whole group is capped at 225.
- [ ] **Step 2:** run it, expect FAIL (450).
- [ ] **Step 3: Implement.** `Tick` reads the factor under its feet; `ApplyWalkSpeed` uses own stat x factor, then the group cap; `UpdateFollow` computes the cap from stat x factor.
- [ ] **Step 4:** `scripts/ue test`. Expected: all pass.
- [ ] **Step 5:** Commit `Slow units in difficult terrain`.

### Task 7: Line of sight

**Files:** Modify `SandboxDummy.h/.cpp`, `Tests/MapPlayTests.cpp`.

**Produces:** `bool ASandboxDummy::CanSee(const ASandboxEnemy* Enemy) const` (visibility trace from upper body to the block, ignoring dummies and other enemies).

- [ ] **Step 1: Failing tests** on the flat arena with a spawned blocking cube: `Combat.NoShotThroughCover` (in range, hidden: no projectile); `Combat.LeaderMovesToSee` (the anchor moves until `CanSee`, then fires); `Combat.BlockedMemberHoldsFire` (member stays on its formation spot, no projectile); `Combat.PrefersVisibleEnemy` (nearer hidden, farther visible and in range: shoots the visible one).
- [ ] **Step 2:** run, expect FAIL.
- [ ] **Step 3: Implement.** `TickAttack` targets the closest visible enemy in range, else the closest; shooting and melee both require `CanSee`; an anchor without sight approaches via `SteerPoint`.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test`. Expected: all pass, including the existing combat test.
- [ ] **Step 5:** Commit `Require line of sight to attack`.

### Task 8: Measure and document

**Files:** Modify `docs/current-state.md`, `docs/architecture.md`, `docs/decisions.md`, `docs/game-design.md`, `docs/development-workflow.md`, spec status line.

- [ ] **Step 1:** Run `scripts/ue build`, `test`, `run`; record the actual output. Run the game with no flags, start a match, note `planMs`, `buildMs` and `stat fps`. If over 5 s or under 60 fps, report the figure; do not tune silently.
- [ ] **Step 2:** Document: new classes, the random map decision (including A* instead of a navmesh, and why), slow ground and line of sight rules, `-SandboxSeed`, `-SandboxFlatArena`, `-SandboxMapShot`. List what no person has judged (look, feel, fairness).
- [ ] **Step 3:** Commit `Document the random map generator`.
