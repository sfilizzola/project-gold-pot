# Ambient Fog and Minimap Scouting Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add light distance haze, thin mist over water, and a light gray on minimap ground the player's Team has not seen this match.

**Architecture:** Haze is a height fog component in the shared `CreateSandboxSky`. Mist is a second, lifted copy of the water mesh with its own translucent material. Scouting is plain data (`FScoutedGround`) filled by `UArmySightComponent` a limited number of traces a frame; the minimap widget blends gray over its picture from it.

**Tech Stack:** Unreal Engine 5.9 C++, ProceduralMeshComponent, UMG, editor Python (`MaterialEditingLibrary`), `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-27-ambient-fog-design.md](../specs/2026-12-27-ambient-fog-design.md)

## Global Constraints

- Haze: none within 40 m of the camera, never above 35% at any distance. No volumetric fog.
- Mist: about 40 cm above the water, at most 25% opaque, no collision, no shadow. If its material is missing there is no mist and the map still works.
- Scouting cells are 2 m. Once seen, a cell stays seen until the next match, rematch or sandbox restart.
- No rule changes: spotting, range, paths and damage stay as they are.
- New game preview and arranging show no gray. `-SandboxRevealAll` clears everything. The quiet-spell reveal does not clear ground. The flat arena has no gray.
- Frame time, full screen, in a fight, seed 16: average under 12 ms and 99th percentile no more than 2 ms above the Task 1 baseline. If it fails, mist goes first.
- Work on `dev`, no worktrees, commit after each task, never push to or merge into `main`.
- `scripts/ue build|run|test|shot|py` need the editor closed: ask the owner to close it, never kill it.
- Do not claim a build, test or look passed without observing it. The owner judges looks.
- Commit messages end with `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.

## Review Focus

- Restarting a sandbox fight on the same course: the map picture is unchanged, but the gray must come back. Task 4.
- A Group wiped out mid-match: no crash, what it saw stays clear, and it scouts nothing more. Task 3.
- A Group in the map's corner: cells and shading at the edge neither crash nor wrap to the far side. Task 3.
- `M_MapMist` missing (clone without LFS pull): the map builds with no mist and no default grey sheet on the water. Task 2.
- An enemy seen or last seen over gray ground: its dot and marker are still drawn at full strength. Task 4.

## Files

| File | Responsibility |
| --- | --- |
| `Source/SkirmishSandbox/Private/SandboxSky.cpp` | Haze |
| `Private/MapShapes.h/.cpp`, `Public/GeneratedMap.h`, `Private/GeneratedMap.cpp` | Mist mesh and component |
| `scripts/create_map_materials.py`, `Content/MapSurfaces/M_MapMist.uasset` | Mist material |
| `Public/ScoutedGround.h`, `Private/ScoutedGround.cpp` (new) | Which ground has been seen; no world, no actors |
| `Private/ArmyFieldQueries.h/.cpp`, `Public/ArmySightComponent.h`, `Private/ArmySightComponent.cpp` | Looking at the ground |
| `Public/UI/SandboxHudState.h`, `Private/UI/SandboxHudState.cpp`, `Public/UI/SandboxHudWidgets.h`, `Private/UI/SandboxHudWidgets.cpp` | Gray on the minimap |
| `Private/Tests/ScoutTests.cpp` (new), `Private/Tests/MapPlayTests.cpp`, `Private/Tests/HudTests.cpp` | Tests |

Short paths are under `Source/SkirmishSandbox/`.

---

### Task 1: Baseline and distance haze

**Files:**
- Modify: `Private/SandboxSky.cpp`
- Test: `Private/Tests/MapPlayTests.cpp`

**Interfaces:**
- Produces: a `UExponentialHeightFogComponent` named `Haze` on every actor that calls `CreateSandboxSky` (`AGeneratedMap`, `ASandboxArena`).

- [ ] **Step 1: Record the baseline before any change.** Run `scripts/ue build`; expected `BUILD PASS`. Save "before" screenshots outside the repo, all with `-SandboxSeed=1`: behind the Commander (`-SandboxTeam=Dwarves:Warriors,Berserkers`), the tactical view (the same with `-SandboxTactical`) and arranging (`-SandboxMenu=Arrange`). Then capture frame times three times as in `docs/development-workflow.md#measuring-frame-rate`, full screen, with `-SandboxSeed=16 -SandboxAttack`. Write down average and 99th percentile `FrameTime` (skip the first row) for each run, and the resolution.

- [ ] **Step 2: Write the failing test**

```cpp
MAP_PLAY_TEST(FMapHazeTest, "Haze")
bool FMapHazeTest::RunTest(const FString&)
{
    for (const UClass* Class : { AGeneratedMap::StaticClass(), ASandboxArena::StaticClass() })
    {
        const UExponentialHeightFogComponent* Haze = Class->GetDefaultObject<AActor>()->FindComponentByClass<UExponentialHeightFogComponent>();
        if (!TestNotNull(*Class->GetName(), Haze)) { return false; }
        TestTrue(TEXT("fighting range is clear"), Haze->StartDistance >= 4000.f);
        TestTrue(TEXT("never solid"), Haze->FogMaxOpacity <= 0.35f);
        TestTrue(TEXT("there is some"), Haze->FogDensity > 0.f);
        TestFalse(TEXT("not volumetric"), Haze->bEnableVolumetricFog);
    }
    return true;
}
```

- [ ] **Step 3:** Run `scripts/ue build`, then `scripts/ue test SkirmishSandbox.Map.Haze`. Expected: FAIL, no component.

- [ ] **Step 4: Add the component in `CreateSandboxSky`**, attached to `Root` at relative Z 0. Starting values: `FogDensity 0.03`, `FogHeightFalloff 0.2`, `StartDistance 4000`, `FogMaxOpacity 0.35`, inscattering colour `(0.45, 0.58, 0.75)`, `SkyAtmosphereAmbientContributionColorScale` black so that colour alone sets the tint. (Density 0.03 gives about 8% at 80 m and 28% at 200 m.)

- [ ] **Step 5:** Build and run the same test. Expected: PASS.

- [ ] **Step 6: Tune by eye.** Repeat the Step 1 screenshots and compare. Change only density, falloff and colour. Accept when the far end is visibly paler and bluer, figures near the camera look the same, and neither arranging nor the tactical view looks washed out. If one does, lower the haze there only: add `static void SetHaze(const UWorld* World, float MaxOpacity)` to `AGeneratedMap`, and call it with `0.1f` on entering that view and `0.35f` on leaving it (arranging: `ShowArrangeView`, then `BeginMatch` and `LeaveArranging`; tactical: where `bTactical` changes). Check that the scene is not brighter or darker overall, since the sky light captures the fog.

- [ ] **Step 7: Commit** `Add distance haze`.

---

### Task 2: Mist over the water

**Files:**
- Modify: `Private/MapShapes.h`, `Private/MapShapes.cpp`, `Public/GeneratedMap.h`, `Private/GeneratedMap.cpp`, `scripts/create_map_materials.py`
- Create: `Content/MapSurfaces/M_MapMist.uasset` (by the script)
- Test: `Private/Tests/MapPlayTests.cpp`

**Interfaces:**
- Produces: `void MapShapes::AddWater(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh, float LiftCm = 0.f)`. `LiftCm` raises the vertices only; the depth colours still come from `WaterSurfaceCm`.
- Produces: component `Mist` (`UMapMeshComponent`) on `AGeneratedMap`, and private `UPROPERTY() TObjectPtr<UMaterialInterface> MistMaterial`.

- [ ] **Step 1: Write the failing tests**

```cpp
MAP_PLAY_TEST(FMapMistMeshTest, "MistMesh")
bool FMapMistMeshTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    const FMapPlan Plan = PlanTestCourse(Rules);   // has a pond
    FMapMesh Water, Mist;
    MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, Water);
    MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, Mist, 40.f);
    const FMapMesh::FSection& Low = Water.Sections[static_cast<int32>(EMapColour::Pool)];
    const FMapMesh::FSection& High = Mist.Sections[static_cast<int32>(EMapColour::Pool)];
    if (!TestTrue(TEXT("same shape"), Low.Vertices.Num() > 0 && Low.Vertices.Num() == High.Vertices.Num())) { return false; }
    int32 Wrong = 0;
    for (int32 i = 0; i < Low.Vertices.Num(); ++i)
    {
        Wrong += !High.Vertices[i].Equals(Low.Vertices[i] + FVector(0, 0, 40), 0.01) || High.Colors[i] != Low.Colors[i];
    }
    TestEqual(TEXT("lifted, same depths"), Wrong, 0);
    return true;
}

MAP_PLAY_TEST(FMapMistTest, "Mist")
bool FMapMistTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    const FMapRules& Rules = UMapGenSettings::GetRules();
    Map->Build(PlanTestCourse(Rules), Rules);
    UProceduralMeshComponent* Mist = nullptr;
    for (UProceduralMeshComponent* Mesh : TInlineComponentArray<UProceduralMeshComponent*>(Map))
    {
        if (Mesh->GetFName() == TEXT("Mist")) { Mist = Mesh; }
    }
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_map_materials.py"), Mist)) { return false; }
    const int32 Pool = static_cast<int32>(EMapColour::Pool);
    TestTrue(TEXT("drawn over the pond"), Mist->GetProcMeshSection(Pool) && Mist->GetProcMeshSection(Pool)->ProcVertexBuffer.Num() > 0);
    TestTrue(TEXT("its own material"), Mist->GetMaterial(Pool) && Mist->GetMaterial(Pool)->GetName() == TEXT("M_MapMist"));
    TestTrue(TEXT("nothing touches it"), Mist->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestFalse(TEXT("no shadow"), Mist->CastShadow != 0);
    // A dry map keeps no mist from the last one.
    FMapPlan Dry = PlanTestCourse(Rules);
    for (uint8& Cell : Dry.Flags) { Cell &= ~Cell_Water; }
    Map->Build(MoveTemp(Dry), Rules);
    TestTrue(TEXT("none on a dry map"), !Mist->GetProcMeshSection(Pool) || Mist->GetProcMeshSection(Pool)->ProcVertexBuffer.Num() == 0);
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue build`. Expected: BUILD FAIL, `AddWater` takes three arguments. That is this test's failing state.

- [ ] **Step 3: Implement `LiftCm`** in `MapShapes::AddWater`.

- [ ] **Step 4: Add `mist_material()` to `scripts/create_map_materials.py`** and save the result as `M_MapMist` beside the water. Blend mode translucent, shading model unlit, two-sided. Inputs `P`, `Time`, `Weights` as in `water_material()`. The Custom node's return value goes to `MP_EMISSIVE_COLOR`; its extra output `OutOpacity` (float1) goes through a `MaterialExpressionDepthFade` (`InOpacity`, fade distance 30) to `MP_OPACITY`, which softens the mist where a figure stands in it. Do not call `finish()`: it wires opaque outputs. Code:

```hlsl
// Soft patches that drift and change shape; gone at the waterline.
float2 Q = P.xy / 700 + Time * float2(0.02, 0.013);
Q += 0.6 * sin(Q.yx * 1.7 + Time * 0.05);
float Patches = sin(Q.x * 1.9) * sin(Q.y * 2.3) + 0.5 * sin(Q.x * 4.1 + 1.3) * sin(Q.y * 3.7 + 0.7);
float Depth = (Weights.r - 0.5) * 100;
OutOpacity = 0.25 * smoothstep(-0.6, 1.0, Patches) * smoothstep(0, 15, Depth);
return float3(0.62, 0.70, 0.76);
```

- [ ] **Step 5:** Run `scripts/ue py scripts/create_map_materials.py`. Expected: ends with `map materials built`, and `Content/MapSurfaces/M_MapMist.uasset` exists. Restore any other `.uasset` the script rewrote with `git checkout -- <file>`, so only the new file is in the diff.

- [ ] **Step 6: Build the mist in `AGeneratedMap`.** Create `Mist` with the constructor's `AddMesh(TEXT("Mist"), false)`, then `SetCastShadow(false)`. In `Build`, load `/Game/MapSurfaces/M_MapMist.M_MapMist` once with `LOAD_NoWarn | LOAD_Quiet`. If loaded: fill a mesh with `AddWater(..., 40.f)`, `ApplyMesh(Mist, ..., false)`, and set `MistMaterial` on the Pool section after `ApplyMesh`, which would otherwise leave the water material on it. If not loaded: `Mist->ClearAllMeshSections()`.

- [ ] **Step 7:** Build, then `scripts/ue test SkirmishSandbox.Map`. Expected: `TESTS PASS`, both new tests included.

- [ ] **Step 8: Check the missing-asset path.** Move `M_MapMist.uasset` out of `Content`, run `scripts/ue shot` with `-SandboxSeed=1`, and check there is no sheet over the water and no error in `scripts/ue log`. Move it back and confirm `git status` shows it unchanged.

- [ ] **Step 9: Look at it.** Screenshot the sandbox course beside the pond (`-SandboxUnit=Dwarves:Warriors`) and a map with a river. Accept when the mist is noticeable, the shoreline is still clear, and it has no hard edge at the bank. Tune only the constants in the HLSL. If the pond is out of frame, say so and leave that view to the owner.

- [ ] **Step 10: Commit** `Add mist over the water`, with the C++, script, tests and `M_MapMist.uasset`.

---

### Task 3: Scouted ground

**Files:**
- Create: `Public/ScoutedGround.h`, `Private/ScoutedGround.cpp`, `Private/Tests/ScoutTests.cpp`
- Modify: `Private/ArmyFieldQueries.h`, `Private/ArmyFieldQueries.cpp`, `Public/ArmySightComponent.h`, `Private/ArmySightComponent.cpp`

**Interfaces:**
- Produces:

```cpp
// Which ground a Team has seen this match, in 2 m cells over a square map centred on the origin. No world, no actors.
struct SKIRMISHSANDBOX_API FScoutedGround
{
    static constexpr double CellCm = 200.0;
    void Reset(float InSizeCm);              // all unseen; 0 means no map
    int32 Num() const;                       // cells; 0 with no map
    float GetSizeCm() const;
    FVector2D Centre(int32 Cell) const;
    bool IsCellSeen(int32 Cell) const;
    bool IsSeen(const FVector2D& P) const;   // P is clamped into the map; true with no map
    void MarkSeen(int32 Cell);
    // 0 seen to 1 unseen, blended between cell centres and clamped at the edges.
    float Shade(const FVector2D& P) const;
    // Goes up with every Reset and every newly seen cell, and never goes back.
    uint32 GetRevision() const;
    // Goes up with every Reset only, so a new match can be told from newly seen ground.
    uint32 GetMatch() const;
};
```

- Produces: `const FScoutedGround& UArmySightComponent::GetScouted() const` and `int32 UArmySightComponent::ScoutGround(int32 MaxTraces)`, which returns the traces it spent.
- Produces: `bool ArmyEyeBlocked(UWorld* World, const ASandboxDummy& From, const FVector& Point, FHitResult& Hit)`; `ArmyShotBlocked` becomes a call to it with the target's location.

- [ ] **Step 1: Write the failing tests** in `ScoutTests.cpp`, names under `SkirmishSandbox.Scout.`

```cpp
SCOUT_TEST(FScoutDataTest, "Data")
bool FScoutDataTest::RunTest(const FString&)
{
    FScoutedGround Ground;
    TestTrue(TEXT("no map: nothing to hide"), Ground.IsSeen(FVector2D::ZeroVector));
    Ground.Reset(20000.f);
    TestEqual(TEXT("2 m cells"), Ground.Num(), 100 * 100);
    TestFalse(TEXT("starts unseen"), Ground.IsSeen(FVector2D(100, 100)));
    const uint32 Before = Ground.GetRevision();
    for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
    {
        if (Ground.Centre(Cell).Equals(FVector2D(100, 100), 1.0)) { Ground.MarkSeen(Cell); Ground.MarkSeen(Cell); }
    }
    TestTrue(TEXT("seen"), Ground.IsSeen(FVector2D(100, 100)));
    TestEqual(TEXT("one change"), Ground.GetRevision(), Before + 1);
    TestEqual(TEXT("clear at its middle"), Ground.Shade(FVector2D(100, 100)), 0.f);
    TestEqual(TEXT("half way to the next"), Ground.Shade(FVector2D(200, 100)), 0.5f, 0.01f);
    // The corners, and past them.
    TestEqual(TEXT("corner"), Ground.Shade(FVector2D(10000, 10000)), 1.f);
    TestEqual(TEXT("outside"), Ground.Shade(FVector2D(-99999, 99999)), 1.f);
    TestFalse(TEXT("outside is its nearest cell"), Ground.IsSeen(FVector2D(99999, 99999)));
    const uint32 Match = Ground.GetMatch();
    Ground.Reset(20000.f);
    TestEqual(TEXT("a new match"), Ground.GetMatch(), Match + 1);
    TestFalse(TEXT("forgotten"), Ground.IsSeen(FVector2D(100, 100)));
    TestTrue(TEXT("a reset is a change"), Ground.GetRevision() > Before + 1);
    return true;
}
```

World tests share a setup on the sandbox course: `FSandboxTestWorld Sandbox(true)`; `SpawnCodes(Sandbox, TEXT("C1"))`; `Map->Build(PlanTestCourse(Rules), Rules)`; `GetMutableDefault<UArmyRulesSettings>()->Rules.Sight.SightMetresPerPoint = 100` (the test world puts it back); the Commander's anchor placed at `TestCourseStart()` with its feet on `Map->GroundPoint`; `Sight->bRevealAll = false`; `Sight->SetSides(...)`. `ScoutGround(MAX_int32)` is one full look round.

```cpp
// "LineOfSight"
TestFalse(TEXT("nothing seen yet"), Ground.IsSeen(TestCourseStart()));
Sight->ScoutGround(MAX_int32);
TestTrue(TEXT("own feet"), Ground.IsSeen(TestCourseStart()));
TestTrue(TEXT("open ground"), Ground.IsSeen(TestCourseFoeSpot(0, 2)));
TestFalse(TEXT("behind the wall"), Ground.IsSeen(TestCourseFoeSpot(0, 1)));
for (const FMapObject& Object : Map->GetPlan().Objects)
{
    if (Object.Kind == EMapObjectKind::RuinWall) { TestTrue(TEXT("the wall itself"), Ground.IsSeen(Object.Position)); }
}

// "StaysSeen": after one look, move the Commander to TestCourseFoeSpot(0, 1) and look again.
TestTrue(TEXT("now seen"), Ground.IsSeen(TestCourseFoeSpot(0, 1)));
TestTrue(TEXT("still seen from before"), Ground.IsSeen(TestCourseStart()));
Sight->SetSides(C->GetCommands(), C->GetEnemyCommands());
TestFalse(TEXT("a new match forgets"), Ground.IsSeen(TestCourseStart()));

// "Range": SightMetresPerPoint = 1, one look.
TestTrue(TEXT("near"), Ground.IsSeen(TestCourseStart()));
TestFalse(TEXT("too far"), Ground.IsSeen(TestCourseFoeSpot(0, 2)));

// "Budget"
TestTrue(TEXT("within the limit"), Sight->ScoutGround(50) <= 50);
for (int32 i = 0; i < 200; ++i) { Sight->ScoutGround(50); }
TestTrue(TEXT("small looks get there too"), Ground.IsSeen(TestCourseFoeSpot(0, 2)));

// "WipedOut": one look, then destroy every figure of side 0.
TestEqual(TEXT("nobody left to look"), Sight->ScoutGround(MAX_int32), 0);
TestTrue(TEXT("what they saw stays"), Ground.IsSeen(TestCourseStart()));

// "Corner": the Commander 1 m inside the map's (+X, +Y) corner, one look.
TestTrue(TEXT("the corner"), Ground.IsSeen(FVector2D(2499, 2499)));

// "NoMap": FSandboxTestWorld Sandbox (flat arena), SetSides, one look.
TestEqual(TEXT("no cells"), Sight->GetScouted().Num(), 0);
TestEqual(TEXT("no traces"), Sight->ScoutGround(MAX_int32), 0);
```

- [ ] **Step 2:** Run `scripts/ue build`. Expected: BUILD FAIL, `ScoutedGround.h` not found.

- [ ] **Step 3: Implement `FScoutedGround`.**

- [ ] **Step 4: Implement scouting in `UArmySightComponent`.**
  - `SetSides` resets the ground to the size of `AGeneratedMap::Find(World)`'s plan, or 0 without one. `ScoutGround` does the same first if that size has changed since.
  - `Advance` calls `ScoutGround(256)` every frame, before its 0.1 s early return. `Refresh` does not call it: battle code calls `Refresh` for its own reasons.
  - One figure looks for each living Group of side 0: `GetMembers(Group)[0]`.
  - The cursor walks the cells in steps of 3701, modulo `Num()`, so gray clears evenly and not in stripes. It carries on where the last call stopped. A call ends after `Num()` cells, or before a cell when fewer traces are left than there are living Groups.
  - Seen cells are skipped. Otherwise the cell is tested as if a figure stood there: centre 90 cm above `GroundPoint`, radius 40 cm, feet on the ground. Fill an `FArmySightContext` as `AnySpots` does (contact, distance, higher ground, trees, blocked) and ask `ArmySpots`. Check distance and trees before tracing, and trace only if the cell would otherwise be seen. Stop at the first Group that sees it.
  - If the trace is blocked, the cell still counts as seen when the plan flags its centre `Cell_Blocked` and the hit is within 400 cm of that centre in 2D. That is the near face of a boulder or wall.
  - Gather pines once a call, and only if some cell is still unseen.

- [ ] **Step 5:** Build, then `scripts/ue test SkirmishSandbox.Scout` and `scripts/ue test SkirmishSandbox.Sight`. Expected: `TESTS PASS` for both; the second shows spotting did not change. If a cell centre next to a course spot lands on the wrong side of the wall, assert on the nearest cell centre clearly behind it, not on a looser rule.

- [ ] **Step 6: Commit** `Track the ground a Team has seen`.

---

### Task 4: Gray on the minimap

**Files:**
- Modify: `Public/UI/SandboxHudState.h`, `Private/UI/SandboxHudState.cpp`, `Public/UI/SandboxHudWidgets.h`, `Private/UI/SandboxHudWidgets.cpp`
- Test: `Private/Tests/HudTests.cpp`

**Interfaces:**
- Consumes: `FScoutedGround` (`Shade`, `GetRevision`, `GetMatch`, `GetSizeCm`), `UArmySightComponent::GetScouted()`, `ScoutGround(int32)`.
- Produces: `const FScoutedGround* FSandboxHudState::Scouted = nullptr`, null when nothing is to be shaded; good only for the frame it was built.
- Produces: `TArray<FColor> GrayUnseen(const TArray<FColor>& Pixels, int32 Side, const FScoutedGround& Ground)`.
- Produces: `const TArray<FColor>& USandboxMinimapWidget::GetPicture() const`, the pixels now shown.

- [ ] **Step 1: Write the failing tests**

```cpp
// "SkirmishSandbox.Hud.GrayUnseen"
FScoutedGround Ground;
Ground.Reset(20000.f);
TArray<FColor> Pixels;
Pixels.Init(FColor(208, 110, 12), 200 * 200);
const TArray<FColor> Gray = GrayUnseen(Pixels, 200, Ground);
TestEqual(TEXT("45% towards the gray"), Gray[0], FColor(172, 119, 66));
for (int32 Cell = 0; Cell < Ground.Num(); ++Cell) { Ground.MarkSeen(Cell); }
TestTrue(TEXT("all seen: the plain picture"), GrayUnseen(Pixels, 200, Ground) == Pixels);
// Orientation: only the +X, -Y corner unseen, which is the top left of the picture.
Ground.Reset(20000.f);
for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
{
    const FVector2D At = Ground.Centre(Cell);
    if (At.X < 5000.0 || At.Y > -5000.0) { Ground.MarkSeen(Cell); }
}
const TArray<FColor> Corner = GrayUnseen(Pixels, 200, Ground);
TestTrue(TEXT("top left gray"), Corner[0] != Pixels[0]);
TestTrue(TEXT("bottom right clear"), Corner.Last() == Pixels.Last());

// "SkirmishSandbox.Hud.WhenGray": FSandboxTestWorld Sandbox(true), SpawnCodes "C1", bRevealAll = false
TestNotNull(TEXT("in a match"), BuildHudState(*C).Scouted);
C->GetSight()->bRevealAll = true;
TestNull(TEXT("everything revealed"), BuildHudState(*C).Scouted);
// On the flat arena, and while arranging (OpenArranging as in ArrangeTests.cpp):
TestNull(TEXT("no map"), BuildHudState(*Flat.Controller).Scouted);
TestNull(TEXT("arranging"), BuildHudState(*Arranging.Controller).Scouted);

// "SkirmishSandbox.Hud.MinimapGray": WBP_Minimap made as MenuTests' MakeMenuWidget does, the same generated world
Map->ShowMapOnly();
const TArray<FColor> Plain = Map->GetPicture();
Map->Refresh(BuildHudState(*C));
TestTrue(TEXT("gray at the start"), Map->GetPicture() != Plain);
// Mark one enemy figure seen with SetSeen(true) on unseen ground, then Refresh:
TestTrue(TEXT("its dot is still drawn"), Map->GetMarkers().ContainsByPredicate(
    [](const FSandboxMinimapMarker& M) { return M.Color == FLinearColor(0.9f, 0.05f, 0.03f); }));
C->GetSight()->ScoutGround(MAX_int32);
Sandbox.Tick(30);   // past the 0.2 s between pictures
Map->Refresh(BuildHudState(*C));
const TArray<FColor> Scouted = Map->GetPicture();
// Same map, new match:
C->GetSight()->SetSides(C->GetCommands(), C->GetEnemyCommands());
Map->Refresh(BuildHudState(*C));
TestTrue(TEXT("gray again at once"), Map->GetPicture() != Scouted);
Map->ShowMapOnly();
TestTrue(TEXT("the preview is plain"), Map->GetPicture() == Plain);
```

Move `OpenArranging` and `MakeMenuWidget` to `SandboxOrderTestHelpers.h` if they are private to their test files; do not copy them.

- [ ] **Step 2:** Run `scripts/ue build`. Expected: BUILD FAIL, `GrayUnseen` not declared.

- [ ] **Step 3: Implement `GrayUnseen`** with the same pixel-to-world mapping as `MinimapPixels`. Each channel is `RoundToInt(Lerp(Pixel, Gray, 0.45 * Ground.Shade(At)))` with gray `(128, 130, 132)`; alpha is kept. In `BuildHudState`, set `Scouted` unless the controller is arranging, `bRevealAll` is on, or `GetScouted().Num()` is 0.

- [ ] **Step 4: Implement the widget.** `UpdatePicture(const AGeneratedMap* Map, const FScoutedGround* Scouted)` keeps the plain pixels when the plan changes and makes the shown picture from them. Remake it at once when the plan changes, when shading turns on or off, or after a reset; for newly seen cells at most every 0.2 s of world time. `GetMatch()` tells a reset from newly seen cells. Send the pixels with `UTexture2D::UpdateTextureRegions`, giving it its own copy and freeing that in the cleanup function. `ShowMapOnly` passes null. Leave `NativePaint` alone: dots and routes already draw on top.

- [ ] **Step 5:** Build, then `scripts/ue test SkirmishSandbox.Hud` and `scripts/ue test SkirmishSandbox.Menu`. Expected: `TESTS PASS`.

- [ ] **Step 6: Look at it.** Screenshot a match on seed 1 at `-SandboxShotAfter=5` and `=30`. Accept when roads and water can be read through the gray, its edge is soft, and hills cast gray "shadows". Screenshot `-SandboxMenu=NewGame` and `-SandboxMenu=Arrange` with no gray.

- [ ] **Step 7: Commit** `Gray the minimap where nobody has looked`.

---

### Task 5: Whole-game checks and documents

**Files:**
- Modify: `docs/game-rules.md`, `docs/game-design.md`, `docs/architecture.md`, `docs/decisions.md`, `docs/current-state.md`, the spec's status line

- [ ] **Step 1:** Run `scripts/ue build`, `scripts/ue test`, `scripts/ue run 90`. Expected: `BUILD PASS`, `TESTS PASS` with no test lost against the start of the plan, `RUN PASS`.

- [ ] **Step 2: Measure** three runs exactly as in Task 1 Step 1. Pass: average under 12 ms and 99th percentile at most 2 ms above the baseline. The 99th percentile swings between about 9.4 and 17 ms from run to run on this project, so compare the ranges. If it fails, turn off mist and measure again, then lower 256 traces to 128. Report what was cut.

- [ ] **Step 3: Update the documents.**
  - `game-rules.md` section 9: replace "nothing shades what a Team cannot see" with: the battlefield is not shaded; the minimap is lightly gray over ground none of your Groups has seen this match, and seen ground stays clear.
  - `game-design.md`: haze and mist under Battlefield; the gray where the minimap and arranging are described.
  - `architecture.md`: the `Haze` and `Mist` components, `M_MapMist`, `FScoutedGround`, the traces a frame, and the new minimap behaviour.
  - `decisions.md`: line of sight over Sight circles, and why; no volumetric fog.
  - `current-state.md`: commands run with their actual results, the frame times, and what nobody has seen by eye.
  - Spec status: approved 2026-12-27 and implemented, look not yet judged.

- [ ] **Step 4: Commit** `Document the fog and the scouted minimap`.

- [ ] **Step 5: Hand over to the owner** with the before and after screenshots. Ask them to judge the haze in the tactical view, mist up close and in motion, how strong the gray is, and how quickly it clears behind a moving Group.
