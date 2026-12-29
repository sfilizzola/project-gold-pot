# Walkable Forest Clusters Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace interior scattered blocking groves with 3–5 dense, walkable forest clusters on hard terrain (`Cell_Forest | Cell_Slow`) with fallen logs and a surprise-preserving dithered see-through canopy.

**Architecture:** `Map/MapForest` plans wavy forest patches after `PlanTerrain` and before `PlanObjects`, stamping `Cell_Forest | Cell_Slow` and placing non-colliding `ForestTree` and `FallenLog` objects. `AGeneratedMap` renders `ForestTree` geometry into a dedicated no-collision `Forest` procedural mesh using a `Masked` triplanar material (`M_MapForest`) driven by reveal spots pushed each frame from `USkirmishViewComponent` (living friendly Groups and living *seen* enemy Groups on `Cell_Forest` only), while `SkirmishGatherPines` includes `ForestTree` so existing concealment (−66% spotting) and ranged cover (−25% damage) apply automatically.

**Tech Stack:** Unreal Engine 5.9 (C++ `SkirmishSandbox` module, `UProceduralMeshComponent`, HLSL custom material expressions via Python `scripts/create_map_materials.py`), macOS build & `scripts/ue` verification harness.

**Spec:** `docs/superpowers/specs/2026-12-29-forest-clusters-design.md`

## Global Constraints

- Work directly on `dev` in the main checkout; never use git worktrees; never push to or merge into `main`.
- Keep every source file under 600 lines (tests aside); follow `docs/code-map.md` area layering (`Map` never includes `Player`, `Characters`, or `Sight`).
- Update `docs/code-map.md` in the same task whenever a source file is added, renamed, or removed (`scripts/ue test` fails otherwise).
- No new combat or sight rules: existing `TreeConcealPercent` (66%), `TreeCoverPercent` (25%), `TreeNearCm` (200 cm), and `SlowSpeedFactor` (0.5×) apply unchanged.
- Performance target: map build well under 5 s; full-screen fight average frame time under 12 ms on a heavy seed, 99th percentile no more than 2 ms worse than baseline.
- Verify each task with `scripts/ue build && scripts/ue test --changed`. Before reporting the feature finished, run `Build.sh` with `-DisableAdaptiveUnity` and the full `scripts/ue test`.
- **Owner visual gate after Stage 1 (Task 4):** capture screenshots of the sandbox forest and wait for explicit owner approval before starting Stage 2 (Task 5).

## Review Focus

1. **Hidden enemy leak in reveal spots:** An unseen enemy Group (`!Member->IsSeen()`) standing on `Cell_Forest` must never produce a reveal spot, while a living friendly Group or *seen* enemy Group on `Cell_Forest` must. *(Pinned in Task 4.)*
2. **Ground blend vertex weights:** Encoding `Cell_Forest` in `FColor.A` (`Weights.a`) must keep `R + G + B == 255` on every blended ground vertex and must not break dirt roads/beds in flat fallback (`bBlend == false`). *(Pinned in Task 2.)*
3. **Stale reveal spots and missing material assets:** Leaving a match must clear `SetForestRevealSpots({})`, and building a map without `/Game/MapSurfaces/MI_MapForest_*` must fall back to `BaseMaterial` without null materials or crashes. *(Pinned in Tasks 3 & 4.)*
4. **Constrained seeds and zero-forest rules:** `PlanForests` must stay deterministic, never overlap `Cell_Start | Cell_Route | Cell_Road | Cell_Water` or violate edge margin even when a river and road cross the map, fall back to smaller radii so `MinForests` fit, and produce zero forests when `MinForests == 0 && MaxForests == 0`. *(Pinned in Task 5.)*
5. **Edge-ring `Pine` tests after `PlanGroves` removal:** Removing interior groves must keep edge-ring `Pine`s solid and `FMapBlockersTest` / `FMapFractalTreesTest` green while adding non-colliding `ForestTree` and `FallenLog` coverage. *(Pinned in Task 6.)*

---

## Stage 1 — Sandbox Forest + Surprise-Preserving See-Through Canopy

### Task 1: Forest cell flag, object kinds, rules validation, and tree queries

**Files:**
- Modify: `Source/SkirmishSandbox/Map/MapGenSettings.h`
- Modify: `Source/SkirmishSandbox/Map/MapGenSettings.cpp`
- Modify: `Source/SkirmishSandbox/Map/MapPlan.h`
- Modify: `Source/SkirmishSandbox/Map/MapPlan.cpp`
- Modify: `Source/SkirmishSandbox/Combat/SkirmishFieldQueries.cpp`
- Test: `Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp`
- Test: `Source/SkirmishSandbox/Combat/Tests/SkirmishBattleTests.cpp`

**Interfaces:**
- Consumes: `EMapObjectKind`, `FMapRules`, `EMapCell`, `SkirmishGatherPines`
- Produces:
  - `EMapObjectKind::ForestTree`, `EMapObjectKind::FallenLog`
  - `FMapRules::MinForests = 3`, `FMapRules::MaxForests = 5` (validated in `FMapRules::Validate`)
  - `EMapCell::Cell_Forest = 64`
  - `SKIRMISHSANDBOX_API bool IsTreeKind(EMapObjectKind Kind)` (true for `Pine` and `ForestTree`)
  - `SkirmishGatherPines(UWorld*)` includes every object where `IsTreeKind(Object.Kind)` is true

- [ ] **Step 1: Write failing tests**

In `Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp`, add `MAP_TEST(FMapForestKindsTest, "ForestKindsAndRules")`:
- Assert `Cell_Forest == 64` and `(Cell_Forest & (Cell_Start | Cell_Route | Cell_Road | Cell_Water | Cell_Slow | Cell_Blocked)) == 0`.
- Assert `IsTreeKind(EMapObjectKind::Pine)` and `IsTreeKind(EMapObjectKind::ForestTree)` are true; `IsTreeKind(EMapObjectKind::FallenLog)` and `IsTreeKind(EMapObjectKind::Boulder)` are false.
- Assert `IsBlockingKind` and `IsSlowingKind` are false for both `ForestTree` and `FallenLog`.
- Assert default `FMapRules`: `MinForests == 3`, `MaxForests == 5`, `Validate()` is true.
- Assert `Validate()` rejects `MinForests = -1`, `MaxForests = 65`, and `MinForests = 5, MaxForests = 3`, and accepts `MinForests = 0, MaxForests = 0`.

In `Source/SkirmishSandbox/Combat/Tests/SkirmishBattleTests.cpp`, add a check (or new test `BATTLE_TEST(FBattleForestTreeGatherTest, "ForestTreesCountForCover")`) that builds a minimal `FMapPlan` containing one `ForestTree` at `(500, 0)` with size `(300, 300, 700)` on `AGeneratedMap`, calls `SkirmishGatherPines(World)`, and asserts `Pines.Num() == 1`, `Pines[0].At.Equals(FVector2D(500, 0), 0.1)`, and `FMath::IsNearlyEqual(Pines[0].RadiusCm, 150.0, 0.1)`.

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: FAIL to compile (`ForestTree`, `Cell_Forest`, `IsTreeKind`, `MinForests` undefined).

- [ ] **Step 3: Implement enum values, rules fields, `IsTreeKind`, and `SkirmishGatherPines` update**

- `MapGenSettings.h`: append `ForestTree, FallenLog` to `EMapObjectKind`; add `UPROPERTY(EditAnywhere, Category = "Objects") int32 MinForests = 3;` and `MaxForests = 5;` to `FMapRules`.
- `MapGenSettings.cpp`: validate `MinForests >= 0 && MaxForests >= MinForests && MaxForests <= MaxPondLimit` (64).
- `MapPlan.h` / `MapPlan.cpp`: add `Cell_Forest = 64` to `EMapCell`; declare and define `bool IsTreeKind(EMapObjectKind Kind)` returning `Kind == EMapObjectKind::Pine || Kind == EMapObjectKind::ForestTree`. Leave `IsBlockingKind` and `IsSlowingKind` returning `false` for `ForestTree` and `FallenLog`.
- `Combat/SkirmishFieldQueries.cpp`: in `SkirmishGatherPines`, replace `Object.Kind == EMapObjectKind::Pine` with `IsTreeKind(Object.Kind)`.

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Map/MapGenSettings.h Source/SkirmishSandbox/Map/MapGenSettings.cpp Source/SkirmishSandbox/Map/MapPlan.h Source/SkirmishSandbox/Map/MapPlan.cpp Source/SkirmishSandbox/Combat/SkirmishFieldQueries.cpp Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp Source/SkirmishSandbox/Combat/Tests/SkirmishBattleTests.cpp
rtk git commit -m "feat(map): add ForestTree, FallenLog, Cell_Forest and tree query support"
```

---

### Task 2: Forest tree & fallen log procedural geometry + forest floor ground weights

**Files:**
- Modify: `Source/SkirmishSandbox/Map/MapShapes.h`
- Modify: `Source/SkirmishSandbox/Map/MapShapes.cpp`
- Test: `Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp`

**Interfaces:**
- Consumes: `EMapObjectKind::{ForestTree, FallenLog}`, `Cell_Forest`, `MapShapes::IsBroadleaf`, `MapShapes::AddObject`, `MapShapes::AddGround`
- Produces:
  - `MapShapes::AddObject(Plan, Object, Index, Solid, Decor)`:
    - `EMapObjectKind::ForestTree`: writes pine or **depth-2** broadleaf geometry (trunk `Timber`, foliage `Needles`/`Tips`) solely into `Decor` (nothing into `Solid`, no `Unseen` volume). Crown stays inside `Object.Size` footprint & height.
    - `EMapObjectKind::FallenLog`: writes a horizontal faceted bark trunk (`Timber`) seated along the slope solely into `Decor` (nothing into `Solid`).
  - `MapShapes::AddGround(Plan, WaterSurfaceCm, Mesh, bBlend)`:
    - When `bBlend == true`: sets `FColor.A = 255` on vertices belonging to a `Cell_Forest` face, `0` elsewhere, while preserving `R + G + B == 255` on every vertex.
    - When `bBlend == false`: uses `EMapColour::Needles` on non-bare `Cell_Forest` faces so flat-colour fallback distinguishes forest floor from meadow and keeps roads/beds `Dirt`.

- [ ] **Step 1: Write failing tests**

In `Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp`, add `MAP_PLAY_TEST(FMapForestShapesTest, "Map.ForestShapes")`:
- Build a small synthetic `FMapPlan` (2000 × 2000 cm, `HeightCellCm = 200`, `FlagCellCm = 100`, sloped hill) with a 600 × 600 cm patch stamped `Cell_Forest | Cell_Slow` and one `Cell_Road` strip outside it.
- Call `MapShapes::AddObject` for two `ForestTree` spots (one pine where `!IsBroadleaf`, one broadleaf where `IsBroadleaf`, both size `(300, 300, 700)`) and one `FallenLog` (size `(380, 60, 60)`):
  - Assert `Solid` has **0 vertices** across all sections (including `Unseen`) for all three objects.
  - Assert `ForestTree` pine and broadleaf both produce vertices in `Decor` (`Timber`, `Needles`/`Tips`), stay within `Radius + 1 cm` horizontally and `Range.Y + Height + 1 cm` vertically, are deterministic across two calls, and the depth-2 broadleaf has **under 450 triangles** (well below depth-3's ~830).
  - Assert `FallenLog` produces `Timber` vertices in `Decor`, seated on the ground (`min Z <= Range.X + 5`, `max Z <= Range.Y + Height + 10`), deterministic.
- **Review Focus #2 (ground blend weights):** Call `MapShapes::AddGround(Plan, -15.f, Blended, true)` and `AddGround(Plan, -15.f, Flat, false)`:
  - Assert every vertex in `Blended` satisfies `int32(C.R) + C.G + C.B == 255`.
  - Assert vertices on `Cell_Forest` faces have `C.A == 255` and vertices far outside have `C.A == 0`.
  - Assert `Flat` has vertices in both `EMapColour::Needles` (forest floor) and `EMapColour::Dirt` (road).

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: FAIL (`AddObject` hits `default: break;` so `ForestTree` and `FallenLog` emit 0 vertices; `Blended` has `C.A == 255` everywhere).

- [ ] **Step 3: Implement `AddForestTree`, `AddFallenLog`, and forest floor encoding in `MapShapes.cpp`**

- `AddPine`: allow writing into `Decor` directly (reuse `AddPine` with crown starting at `Centre + 140.0` cm or `Centre + 90.0` cm so trunks read underneath while crowns overlap densely at canopy height, and wider `Width` tiers `1.05, 0.85, 0.60` clamped inside `Radius`).
- `AddBroadleaf`: parameterize `int32 Depth` and `bool bAddBlocker` (default `Depth = 3, bAddBlocker = true` for solid edge `Pine`s; call with `Depth = 2, bAddBlocker = false` for `ForestTree` so `ForestTree` stays under ~300 triangles with wider overlapping leaf clumps inside `Radius` and zero `Unseen` collision).
- `AddFallenLog`: 6-sided horizontal cylinder along the footprint's local X axis (`-HalfExtent.X .. +HalfExtent.X`) in 3–4 ground-following segments so the log sits flush on slopes, with slightly tapered/cut ends and optional small stub branch (`Timber`, cap both ends).
- `AddGround`:
  - In `bBlend == true`, mark `TBitArray<> Forest(false, Side * Side)` for corners of faces whose centre has `Cell_Forest` (matching the existing `Dirty` bit-array pattern). Write `FColor(R, G, B, bForest ? 255 : 0)` (note: `FColor(R, G, B)` defaults `A = 255`, so explicitly pass the 4th alpha argument `bForest ? 255 : 0`!).
  - In `bBlend == false`, colour non-bare `Cell_Forest` faces `EMapColour::Needles`.
- Keep `MapShapes.cpp` well under 600 lines (currently 530 lines — keep helper reuse tight so it stays under 600).

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS` (including existing `Map.GroundWeights` and `Map.FractalTrees`).

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Map/MapShapes.h Source/SkirmishSandbox/Map/MapShapes.cpp Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp
rtk git commit -m "feat(map): add dense forest tree, fallen log and forest floor geometry"
```

---

### Task 3: `Forest` mesh component, `M_MapForest` & `M_MapGround` shaders, and `SetForestRevealSpots`

**Files:**
- Modify: `scripts/create_map_materials.py`
- Modify: `Source/SkirmishSandbox/Map/GeneratedMap.h`
- Modify: `Source/SkirmishSandbox/Map/GeneratedMap.cpp`
- Modify (generated assets): `Content/MapSurfaces/M_MapGround.uasset`, `Content/MapSurfaces/M_MapForest.uasset`, `Content/MapSurfaces/MI_MapForest_{Needles,Tips,Timber}.uasset`
- Test: `Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp`

**Interfaces:**
- Consumes: `EMapObjectKind::{ForestTree, FallenLog}`, `MapShapes::AddObject`, `MapShapes::AddGround`
- Produces:
  - `/Game/MapSurfaces/M_MapForest` and instances `MI_MapForest_Needles`, `MI_MapForest_Tips`, `MI_MapForest_Timber`
  - `AGeneratedMap::Forest` (`UProceduralMeshComponent`, named `TEXT("Forest")`, `NoCollision`, `CastShadow = true`)
  - `static constexpr int32 MaxForestRevealSpots = 16;` on `AGeneratedMap`
  - `void AGeneratedMap::SetForestRevealSpots(TConstArrayView<FVector> Spots)` — updates `SpotCount` and `RevealSpot0..RevealSpot15` (`RGB = WorldPos`, `A = 300.f`) on `ForestMaterials`; empty view sets `SpotCount = 0`.
  - `const TArray<FVector>& AGeneratedMap::GetForestRevealSpots() const` (for testing and inspection)

- [ ] **Step 1: Write failing tests**

In `Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp`, add `MAP_PLAY_TEST(FMapForestMeshTest, "Map.ForestMeshAndReveal")`:
- Build a small synthetic `FMapPlan` with 3 `ForestTree` objects and 2 `FallenLog` objects on `AGeneratedMap`.
- Assert a `UProceduralMeshComponent` named `TEXT("Forest")` exists, has `GetCollisionEnabled() == ECollisionEnabled::NoCollision`, casts shadows, and has vertices in `Needles`/`Tips`/`Timber`.
- Assert `SweepSingleByChannel` (`ECC_Pawn`), `LineTraceSingleByChannel` (`ECC_Visibility`), and `SweepSingleByChannel` (`ECC_Camera`) all pass straight through the `ForestTree` and `FallenLog` locations without hitting `Forest` or `Decor`.
- Assert every drawn section of `Forest` has a `UMaterialInstanceDynamic` whose parent is `MI_MapForest_Needles`, `MI_MapForest_Tips`, or `MI_MapForest_Timber`, tinted with `MapColourValue`.
- Call `Map->SetForestRevealSpots({ FVector(100, 200, 50), FVector(-300, 400, 50) })`:
  - Assert `Map->GetForestRevealSpots().Num() == 2`.
  - Assert each `Forest` section's dynamic material reports scalar `SpotCount == 2.f`, vector `RevealSpot0 == (100, 200, 50, 300)`, vector `RevealSpot1 == (-300, 400, 50, 300)`.
- Call `Map->SetForestRevealSpots({})`: assert `GetForestRevealSpots().Num() == 0` and scalar `SpotCount == 0.f`.
- **Review Focus #3:** Verify passing 20 spots clamps cleanly to `MaxForestRevealSpots` (16) without crashing or writing out of bounds.

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: FAIL to compile (`SetForestRevealSpots` / `GetForestRevealSpots` not declared).

- [ ] **Step 3: Update `scripts/create_map_materials.py` and rebuild map material assets**

In `scripts/create_map_materials.py`:
- In `GROUND_CODE`: use `Weights.a` (vertex colour alpha: `1` on forest cells, `0` outside) to darken and cool-tint the floor toward mossy forest ground (`float3 Floor = lerp(float3(1,1,1), float3(0.58, 0.64, 0.50), Weights.a);` multiplied into the final base colour before `saturate`).
- Add `forest_material()` creating `M_MapForest`:
  - `blend_mode = unreal.BlendMode.BLEND_MASKED`, `opacity_mask_clip_value = 0.5`, `two_sided = True`, `tangent_space_normal = False`.
  - Same inputs as `surface_material()` plus `CamPos` (`MaterialExpressionCameraPositionWS`), `ScreenPos` (`MaterialExpressionScreenPosition`, pixel coordinates), `SpotCount` (scalar, default 0), and `RevealSpot0..RevealSpot15` (vector parameters, default `(0,0,0,0)`).
  - HLSL `FOREST_CODE` outputs `OutNormal`, `OutRough`, and `OutMask`:
    - Starts `OutMask = 1.0`.
    - **Lens safeguard:** if `length(P - CamPos) < 100.0`, set `OutMask = 0.0` (prevents a branch right on the lens from blocking the whole screen).
    - **Reveal cutout:** `[branch] if (SpotCount > 0.5)` loop `i = 0..15` (`if (i >= (int)SpotCount) break;`): for `S = Spots[i]` (`S.xyz` = spot, `S.w` = radius ~300 cm):
      - Project `P` onto segment `CamPos -> S.xyz` (`t = saturate(dot(P - CamPos, V) / max(dot(V, V), 1.0))`, where `V = S.xyz - CamPos`).
      - Only clip between camera and just past the spot (`t > 0.05` and distance from `P` to `S.xyz` along or around the cone: `ConeRadius = lerp(80.0, S.w, t)`, `d = length(P - (CamPos + V * t))`, plus sphere `length(P - S.xyz) < S.w * 0.85`).
      - Compute `Open = max(1.0 - smoothstep(ConeRadius * 0.45, ConeRadius, d), 1.0 - smoothstep(S.w * 0.45, S.w * 0.85, length(P - S.xyz)))`.
      - Track `MaxOpen = max(MaxOpen, Open)`.
    - Apply 4×4 Bayer screen-space dither (`Threshold` from `int2(floor(ScreenPos.xy)) & 3`): `OutMask = (1.0 - MaxOpen * 0.92) > Threshold ? 1.0 : 0.0` (leaving ~8% stipple at the deepest cutout or 0% right at the centre so units read crisply while keeping the foliage vibe).
  - Wire `OutMask` through `MaterialExpressionShadowPassSwitch` (`Default = OutMask`, `Shadow = Constant(1.0)`) into `MP_OPACITY_MASK` so ground shadows stay solid while looking through the canopy!
- Build instances `MI_MapForest_Needles` (`Foliage`, `Scale=150`), `MI_MapForest_Tips` (`Foliage`, `Scale=150`), `MI_MapForest_Timber` (`Bark`, `Scale=100`).
- Run: `scripts/ue py scripts/create_map_materials.py`
  Expected: prints `map materials built` with no errors.

- [ ] **Step 4: Add `Forest` mesh and `SetForestRevealSpots` to `AGeneratedMap`**

- `GeneratedMap.h`: add `static constexpr int32 MaxForestRevealSpots = 16;`, `void SetForestRevealSpots(TConstArrayView<FVector> Spots);`, `const TArray<FVector>& GetForestRevealSpots() const { return ForestRevealSpots; }`, `UPROPERTY() TObjectPtr<UProceduralMeshComponent> Forest;`, `UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> ForestMaterials;`, `TArray<FVector> ForestRevealSpots;`.
- `GeneratedMap.cpp`:
  - In constructor: `Forest = AddMesh(TEXT("Forest"), false);` (no collision, casts shadow).
  - Helper `LoadForestSurface(EMapColour)` loading `/Game/MapSurfaces/MI_MapForest_<Name>.MI_MapForest_<Name>` (fallback to `BaseMaterial` when asset is absent — Review Focus #3).
  - In `BuildObjects()`: create `FMapMesh ForestMesh;`. When `Object.Kind == EMapObjectKind::ForestTree`, call `MapShapes::AddObject(Plan, Object, Index, SolidMesh, ForestMesh);` (and `FallenLog` goes into `DecorMesh`). Apply `ForestMesh` to `Forest` using `ForestMaterials` (no collision) and reapply current `ForestRevealSpots` (resetting to empty on `Build` so a new map starts clean).
  - Implement `SetForestRevealSpots`: clamp to `MaxForestRevealSpots`, store in `ForestRevealSpots`, and update `SpotCount` + `RevealSpot0..RevealSpot15` (`FLinearColor(P.X, P.Y, P.Z, 300.f)`) on every non-null `ForestMaterials` entry.

- [ ] **Step 5: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 6: Commit**

```bash
rtk git add scripts/create_map_materials.py Content/MapSurfaces Source/SkirmishSandbox/Map/GeneratedMap.h Source/SkirmishSandbox/Map/GeneratedMap.cpp Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp
rtk git commit -m "feat(map): add Forest mesh, M_MapForest dithered cutout shader and reveal spots"
```

---

### Task 4: Reveal-spot gathering in `SkirmishViewComponent` + `TestCourse` forest + Stage 1 visual gate

**Files:**
- Modify: `Source/SkirmishSandbox/Player/SkirmishViewComponent.h`
- Modify: `Source/SkirmishSandbox/Player/SkirmishViewComponent.cpp`
- Modify: `Source/SkirmishSandbox/Sandbox/TestCourse.cpp`
- Test: `Source/SkirmishSandbox/Player/Tests/CameraTests.cpp` and `Source/SkirmishSandbox/Sandbox/Tests/UnitSandboxTests.cpp`

**Interfaces:**
- Consumes: `AGeneratedMap::Find`, `AGeneratedMap::SetForestRevealSpots`, `AGeneratedMap::GetForestRevealSpots`, `FMapPlan::FlagsAt`, `Cell_Forest`, `USkirmishMatchComponent::Find`, `USkirmishRosterComponent::GetGroupCount`/`GetMembers`, `ASkirmishCharacter::IsSeen`
- Produces:
  - `USkirmishViewComponent::UpdateForestReveal()` (called from `UpdateGroupCamera` during `Match`, and cleared on `Reset` / non-`Match`)
  - `PlanTestCourse` replaces its 6 solid `Pine`s with a compact walkable forest cluster (`Cell_Forest | Cell_Slow`, ~16 `ForestTree`s + 3 `FallenLog`s) centered at `(850, -900)`, radius ~450 cm

- [ ] **Step 1: Write failing tests**

In `Source/SkirmishSandbox/Player/Tests/CameraTests.cpp`, add `SkirmishSandbox.Player.ForestRevealSpots`:
- Spawn a match on `TestCourse` (which has a `Cell_Forest` patch around `(850, -900)`).
- With both friendly and enemy Groups outside `Cell_Forest`, tick `UpdateGroupCamera`: assert `Map->GetForestRevealSpots().Num() == 0`.
- Move a friendly Group member into `(850, -900)`, tick: assert `GetForestRevealSpots().Num() == 1` near `(850, -900)`.
- Move the friendly Group back out, and place an enemy Group at `(850, -900)` with `SetSeen(false)` (hidden — **Review Focus #1**): tick and assert `GetForestRevealSpots().Num() == 0`.
- Mark that enemy Group `SetSeen(true)` (seen): tick and assert `GetForestRevealSpots().Num() == 1` near `(850, -900)`.
- Call `View->Reset()` (**Review Focus #3**): assert `GetForestRevealSpots().Num() == 0`.

In `Source/SkirmishSandbox/Sandbox/Tests/UnitSandboxTests.cpp`, extend the `TestCourse` test to assert:
- `(850, -900)` has `Cell_Forest | Cell_Slow` and NOT `Cell_Blocked`.
- `TestCourseStart()` and all `TestCourseFoeSpot(...)` remain free of `Cell_Blocked` and `Cell_Forest`.
- `PlanTestCourse` contains both `ForestTree` and `FallenLog` objects and zero `Pine` objects.

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: FAIL (`TestCourse` still has solid `Pine`s; `SkirmishViewComponent` does not update reveal spots).

- [ ] **Step 3: Implement `UpdateForestReveal` in `SkirmishViewComponent` and replace `TestCourse` pines**

- `SkirmishViewComponent.cpp`:
  - Helper `UpdateForestReveal()`: find `AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())`. If `!Map`, return. If `Flow().GetStep() != ESkirmishStep::Match`, call `Map->SetForestRevealSpots({})` and return.
  - Otherwise query `USkirmishMatchComponent* Match = USkirmishMatchComponent::Find(GetWorld())`. Gather spots into `TArray<FVector> Spots`:
    - Friendly roster (`Match->GetCommands()->GetRoster()`): for each Group, average `GetActorLocation()` of living members where `(Plan.FlagsAt(FVector2D(Loc.X, Loc.Y)) & Cell_Forest) != 0`; if at least one member qualifies, append the average.
    - Enemy roster (`Match->GetEnemyCommands()->GetRoster()`): same, but require `Member->IsSeen()` as well!
  - Call `Map->SetForestRevealSpots(Spots)`.
  - Call `UpdateForestReveal()` at the end of `UpdateGroupCamera` and call `if (AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())) { Map->SetForestRevealSpots({}); }` in `Reset()`.
- `TestCourse.cpp`:
  - Remove the 6 `EMapObjectKind::Pine` objects at `X={600,900,1200}, Y={-1100,-700}`.
  - Stamp a compact wavy patch centred at `(850, -900)` with radius ~420 cm (`Cell_Forest | Cell_Slow`, staying clear of `(-2000,0)`, `(500,0)` wall, and `(1800,-1200)` west foe spot).
  - Add ~15–18 `ForestTree` objects on a ~210 cm jittered hex grid inside the patch (size `(260..320, 260..320, 580..800)`) plus 3 `FallenLog` objects around the floor/edge (length `280..360`, diameter `50..60`).

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 5: Commit Stage 1**

```bash
rtk git add Source/SkirmishSandbox/Player/SkirmishViewComponent.h Source/SkirmishSandbox/Player/SkirmishViewComponent.cpp Source/SkirmishSandbox/Sandbox/TestCourse.cpp Source/SkirmishSandbox/Player/Tests/CameraTests.cpp Source/SkirmishSandbox/Sandbox/Tests/UnitSandboxTests.cpp
rtk git commit -m "feat(forest): wire surprise-preserving reveal spots and sandbox forest patch"
```

- [ ] **Step 6: Stage 1 Owner Visual Gate — capture screenshots and STOP for owner approval**

Capture screenshots on `TestCourse` using `scripts/ue shot`:
1. Looking at the sandbox forest from outside (no Group inside — verify opaque "block of trees" + fallen logs + shaded floor):
   `scripts/ue shot Saved/AgentLogs/forest-stage1-outside.png -SandboxUnit=Dwarves:Warriors -SandboxFoe=Orcs:Warriors -SandboxFoeMoves=no -SandboxFoeAttacks=no -SandboxShotAfter=3`
2. Tactical view from above:
   `scripts/ue shot Saved/AgentLogs/forest-stage1-tactical.png -SandboxUnit=Dwarves:Warriors -SandboxFoe=Orcs:Warriors -SandboxFoeMoves=no -SandboxFoeAttacks=no -SandboxTactical -SandboxShotAfter=4`
3. Friendly Group moved inside the forest (verify dithered see-through cutout + Concealed chip; use `-SandboxControl=free` + `-SandboxOrders=` or a quick screenshot once positioned inside `(850, -900)`).

Inspect all screenshots with `Read`, show them inline to the owner, and **wait for explicit owner sign-off** before starting Task 5.

---

## Stage 2 — Generated Map Forests + Minimap

### Task 5: `Map/MapForest.cpp` forest cluster layer

**Files:**
- Create: `Source/SkirmishSandbox/Map/MapForest.cpp`
- Modify: `Source/SkirmishSandbox/Map/MapLayers.h`
- Modify: `Source/SkirmishSandbox/Map/MapPlan.cpp`
- Modify: `docs/code-map.md`
- Test: `Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp`

**Interfaces:**
- Consumes: `FMapPlan`, `FMapRules::{MinForests, MaxForests, SizeCm, FlagCellCm, EdgeMarginCm, MinGapCm, RouteWidthCm}`, `EMapCell::{Cell_Start, Cell_Route, Cell_Road, Cell_Water, Cell_Slow, Cell_Forest}`, `EMapObjectKind::{ForestTree, FallenLog}`
- Produces:
  - `void MapLayers::PlanForests(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)` called by `PlanMap` right after `PlanTerrain` and before `PlanObjects`

- [ ] **Step 1: Write failing tests**

In `Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp`, add `MAP_TEST(FMapForestsTest, "ForestClusters")`:
- Across `Seed = 1 .. 30` with default `FMapRules`:
  - Flood-fill connected components of `Cell_Forest` cells on `Plan.Flags`: assert component count is within `[Rules.MinForests, Rules.MaxForests]` (3..5) on every seed.
  - Assert at least one component has area ≥ 350 m² (roughly ≥ 22 m diameter; target large forest is 26–34 m across).
  - Assert every `Cell_Forest` cell also has `Cell_Slow`, and has NONE of `Cell_Start | Cell_Route | Cell_Road | Cell_Water | Cell_Blocked`.
  - Assert every `Cell_Forest` cell centre is at least `Max(EdgeMarginCm, MinGapCm)` inside the map edge.
  - Assert every `ForestTree` stands on a `Cell_Forest` cell, and every `Cell_Forest` cell is within `350 cm` (less than `TreeNearCm + RadiusCm`) of at least one `ForestTree` — proving 100% concealment coverage everywhere inside every forest.
  - Assert each forest has at least 3 `FallenLog`s within its patch/rim.
- **Review Focus #4:**
  - Assert determinism: `PlanMap(Seed, Rules)` called twice yields identical `Flags` and `Objects` for `Seed = 1..5`.
  - Assert `Rules.MinForests = 0; Rules.MaxForests = 0;` yields zero `Cell_Forest` cells, zero `ForestTree`s, and zero `FallenLog`s.
  - Assert `IsFullyConnected(Plan)` and `IsStartAreaUsable(Plan, 0/1)` remain true across all 30 seeds.

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: FAIL (`PlanMap` places 0 forests).

- [ ] **Step 3: Implement `Map/MapForest.cpp`, wire into `PlanMap`, and update `docs/code-map.md`**

In `Source/SkirmishSandbox/Map/MapForest.cpp`:
- `MapLayers::PlanForests(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)`:
  - Pick `Target = Stream.RandRange(Rules.MinForests, Rules.MaxForests)`. If `Target <= 0`, return.
  - Margin from map edge: `Margin = FMath::Max(Rules.EdgeMarginCm, Rules.MinGapCm)`.
  - Maintain placed patch descriptors `{ Centre, BaseRadius, Amp2, Phase2, Amp3, Phase3 }` so new patches check separation (`Distance >= R1 + R2 + Max(MinGapCm, 400.0)`).
  - For each forest `i = 0 .. Target - 1`:
    - Target radius: for `i == 0` (the guaranteed large forest), `1300..1700` cm (26–34 m diameter); for `i > 0`, `600..1100` cm (12–22 m diameter).
    - Radial shape `EdgeAt(Angle) = Radius * (1 + Amp2 * sin(2*Angle + Phase2) + Amp3 * sin(3*Angle + Phase3))` with `Amp2, Amp3` in `0.05..0.12`.
    - Try candidate centres across the interior (e.g. 60 tries per radius step, stepping radius down by 15% down to 500 cm if needed so at least `MinForests` fit even on river+road seeds). Reject any candidate whose cells touch `Cell_Start | Cell_Route | Cell_Road | Cell_Water | Cell_Forest`, cross `Margin`, or come closer than `Rules.RouteWidthCm * 0.5` to any `Plan.Route` segment.
    - Stamp `Cell_Forest | Cell_Slow` on every cell whose centre lies inside `EdgeAt(Angle)`.
    - Populate `ForestTree` objects on a jittered hexagonal grid inside the patch: step `220..240` cm, jitter ±`45` cm, keep inside `EdgeAt(Angle) - 80` cm (and verify `FlagsAt(P) & Cell_Forest`), size `(Width, Width, Height)` with `Width` in `260..340` cm and `Height` in `550..900` cm.
    - Populate `LogCount = FMath::Clamp(FMath::RoundToInt32(AreaM2 / 120.0), 3, 8)` `FallenLog` objects around the floor and outer rim (`0.45..0.95 * EdgeAt(Angle)`), length `280..480` cm, diameter `45..70` cm, random yaw.
- `MapLayers.h`: declare `void PlanForests(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream);`.
- `MapPlan.cpp`: call `MapLayers::PlanForests(Plan, Rules, Stream);` between `PlanTerrain` and `PlanObjects`.
- `docs/code-map.md`: add `| MapForest | Layers: dense walkable forest clusters, trees and fallen logs. |` under `## Map`.

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Map/MapForest.cpp Source/SkirmishSandbox/Map/MapLayers.h Source/SkirmishSandbox/Map/MapPlan.cpp Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp docs/code-map.md
rtk git commit -m "feat(map): add MapForest cluster planner layer"
```

---

### Task 6: Remove interior groves in `MapScatter`, colour forests on minimap, and update play tests

**Files:**
- Modify: `Source/SkirmishSandbox/Map/MapScatter.cpp`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.cpp`
- Test: `Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp`
- Test: `Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp`
- Test: `Source/SkirmishSandbox/UI/Tests/HudTests.cpp`

**Interfaces:**
- Consumes: `Cell_Forest`, `EMapObjectKind::{Pine, ForestTree, FallenLog}`, `MinimapPixels`
- Produces:
  - Interior `MapScatter` places zero `Pine` objects (`PlanGroves` removed); `PlanRing` keeps solid edge `Pine`s; blockers, slow patches, and grass/pebbles keep off `Cell_Forest`.
  - `MinimapPixels` colours `Cell_Forest` cells dark green (`FColor(38, 72, 34)` before height lighting), distinct from open meadow (`78, 96, 52`) and brown `Cell_Slow` (`96, 84, 56`).

- [ ] **Step 1: Write failing tests**

- In `Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp`: add assertion in `FMapForestsTest` (or new `MAP_TEST(FMapNoInteriorPinesTest, "NoInteriorPines")`) across 20 seeds that every `EMapObjectKind::Pine` sits in the edge ring (within `Rules.EdgeMarginCm` of a map edge) and that no blocking object overlaps any `Cell_Forest` cell.
- In `Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp`:
  - Add `MAP_PLAY_TEST(FMapForestWalkAndConcealTest, "Map.ForestWalkAndConceal")`: on a generated map (seed 5), find a `Cell_Forest` interior point, assert `Map->SpeedFactorAt(GroundPoint)` equals `Rules.SlowSpeedFactor` (0.5), assert `SweepSingleByChannel` (`ECC_Pawn`) across the forest hits nothing, and assert `SkirmishInTrees(SkirmishGatherPines(World), At, At, ArmyRules.Field.TreeNearCm)` is true.
  - Extend `FMapSurfaceMaterialsTest` to also check `Forest` component sections use `MI_MapForest_*`.
- In `Source/SkirmishSandbox/UI/Tests/HudTests.cpp`: add a test checking `MinimapPixels` on a plan with `Cell_Forest`, open meadow, and non-forest `Cell_Slow` produces three distinct colours with the `Cell_Forest` pixel darkest green (`G > R && G > B` and darker than meadow).

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: FAIL (interior pines still placed by `PlanGroves`, minimap draws `Cell_Forest` as brown `Cell_Slow`).

- [ ] **Step 3: Update `MapScatter.cpp`, `SkirmishHudState.cpp`, and `MapPlayTests.cpp`**

- `MapScatter.cpp`:
  - Remove `PlanGroves` and its `Pines` quota in `Run()`. Keep boulder and fence counts comparable to before: compute `Boulders = FMath::RoundToInt32(Left * Stream.FRandRange(0.25f, 0.55f))` and `Fences = FMath::RoundToInt32(Left * Stream.FRandRange(0.03f, 0.12f))`, leaving the remaining budget unused rather than flooding the map with boulders.
  - In `TryBlocker`: forbid `Cell_Route | Cell_Road | Cell_Water | Cell_Forest`.
  - In `PlanSlowPatches`: forbid `Cell_Route | Cell_Road | Cell_Water | Cell_Slow | Cell_Blocked | Cell_Forest`.
  - In `PlanSmall`: add `Cell_Forest` to `Taken` for grass tufts and pebbles.
- `UI/SkirmishHudState.cpp`:
  - In `MinimapPixels`: add `else if (Flags & Cell_Forest) { Pixel = FColor(38, 72, 34); }` immediately before `else if (Flags & Cell_Slow)`.
- `Map/Tests/MapPlayTests.cpp` (**Review Focus #5**):
  - Check `FMapFractalTreesTest` and `FMapBlockersTest`: verify edge-ring `Pine`s still satisfy both tests (`Pairs > 0`, `Tried[Pine] >= 5`). Also include `ForestTree` in `FMapFractalTreesTest`'s broadleaf share & determinism checks (asserting zero `Unseen` blocker vertices for `ForestTree`).

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Map/MapScatter.cpp Source/SkirmishSandbox/UI/SkirmishHudState.cpp Source/SkirmishSandbox/Map/Tests/MapPlanTests.cpp Source/SkirmishSandbox/Map/Tests/MapPlayTests.cpp Source/SkirmishSandbox/UI/Tests/HudTests.cpp
rtk git commit -m "feat(map): remove interior groves and show forests on the minimap"
```

---

## Stage 3 — Performance Check, Full Verification, and Wiki Handoff

### Task 7: Performance measurement, `-DisableAdaptiveUnity` build, full tests, and docs update

**Files:**
- Modify: `docs/game-design.md`
- Modify: `docs/decisions.md`
- Modify: `docs/current-state.md`

**Interfaces:**
- Consumes: completed Stages 1 & 2
- Produces: verified build/test/frame-rate numbers, generated-map screenshots, and updated project wiki

- [ ] **Step 1: Capture Stage 2 screenshots on generated seeds**

Run:
```bash
scripts/ue shot Saved/AgentLogs/forest-stage2-map-seed1.png -SandboxSeed=1 -SandboxMapShot
scripts/ue shot Saved/AgentLogs/forest-stage2-play-seed1.png -SandboxSeed=1 -SandboxTeam=Dwarves:Warriors,Berserkers -SandboxTactical -SandboxShotAfter=4
```
Inspect both screenshots with `Read` to verify forest clusters, minimap green patches, and clean terrain integration.

- [ ] **Step 2: Measure build time and frame rate on a heavy seed**

Launch a full-screen fight with `-csvCaptureFrames=600` (per `docs/development-workflow.md#measuring-frame-rate`) on a 5-forest seed:
```bash
ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
"$ENGINE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/SkirmishSandbox.uproject" \
  -game -windowed -ResX=1280 -ResY=720 -SandboxTeam=Dwarves:Guards,Warriors,Berserkers,Riders -SandboxSeed=1 -SandboxAttack -csvCaptureFrames=600
```
Read `SANDBOX_MAP` `planMs`/`buildMs` from the log and compute average + 99th-percentile `FrameTime` from the CSV. Confirm build time < 5 s and average frame time < 12 ms (if over 12 ms, reduce forest broadleaf clump count or spacing slightly and re-measure).

- [ ] **Step 3: Run non-adaptive-unity build, full test suite, and `scripts/ue run`**

```bash
ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
"$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex -DisableAdaptiveUnity
scripts/ue test
scripts/ue run 90
```
Expected: 0 errors, `TESTS PASS` (all tests green, `docs/code-map.md` check passes), `RUN PASS`.

- [ ] **Step 4: Update project wiki docs**

- `docs/game-design.md` (`## Battlefield` and `## Sandbox`): describe walkable dense forest clusters with fallen logs, half speed, concealment/cover, surprise-preserving see-through canopy, and solid edge-ring pines.
- `docs/decisions.md`: add a `## 2026-12-29: Walkable dense forest clusters with surprise-preserving canopy` entry superseding interior blocking groves while preserving solid edge-ring pines.
- `docs/current-state.md`: record what was implemented, exact test/build/frame-rate observations, and what still awaits hand-play judgement.

- [ ] **Step 5: Commit docs**

```bash
rtk git add docs/game-design.md docs/decisions.md docs/current-state.md
rtk git commit -m "docs: document walkable forest clusters and verification results"
```
