# Map Surface Detail and Fractal Trees Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give the generated map visible depth with CC0 PBR detail under the existing palette, and grow fractal broadleaf trees alongside the pines.

**Architecture:** A Python script builds two materials (single surface, blended ground) that project textures from world position; `AGeneratedMap` keeps setting the palette colour from C++ on instances of them. `MapShapes` adds vertex colours (ground weights, object tint) and a second tree look for pine spots. The planner does not change.

**Tech Stack:** Unreal Engine 5.9 C++, ProceduralMeshComponent, editor Python (`MaterialEditingLibrary`), ambientCG textures, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-27-map-surface-detail-design.md](../specs/2026-12-27-map-surface-detail-design.md)

## Global Constraints

- The palette of `docs/maps/gate/kit.md` and hard low-poly facets stay. Textures add detail and do not supply colour. `MapColourValue` stays the only source of colours.
- Map planning is unchanged: the same seed gives the same plan, collision, paths, sight and slow ground.
- Textures are CC0, 1K, in Git LFS. Sources and licence are recorded.
- Units, HUD, the flat arena and `MeshOverrides` models get no textures. `Unseen` sections are never drawn.
- Map ready within 5 seconds of Start.
- Frame rate pass mark (owner's decision), full screen, during a fight (`-SandboxAttack`), on a tree-heavy seed: average `FrameTime` under 12 ms, and 99th percentile no more than 2 ms above a fresh baseline with the same settings.
- If it fails, cut in this order: the large faint variation layer, then tree branch depth, then ambient occlusion.
- Work on `dev` (no worktrees), commit after each task, never push to or merge into `main`.
- `scripts/ue` refuses to run while the editor has the project open: ask the owner to close it.
- Do not claim a build, test or look passed without observing it. The owner judges looks.
- Commit messages end with `Co-Authored-By: Claude Sonnet 5.6 <noreply@anthropic.com>`.

## Review Focus

- Material assets missing (clone without LFS pull, script not run): the map draws in flat colours and nothing crashes. Task 3.
- A rematch or regenerate on the same actor keeps materials and grows the new seed's trees, with nothing left over. Tasks 3 and 8.
- A packaged build loads the materials, which are referenced only by path. Task 3.
- Road, banks and pond beds stay fully dirt after blending. Task 6.
- A small pine spot still gets a broadleaf inside its footprint. Task 8.

---

### Task 1: Tactical screenshot flag and baseline

**Files:**
- Modify: `Source/SkirmishSandbox/Private/SandboxGameMode.cpp` (beside `-SandboxMapShot`)
- Modify: `docs/development-workflow.md` (launch flags paragraph)

**Produces:** launch flag `-SandboxTactical` (non-shipping): raises the tactical view 1.5 s after start. Baseline images in `Saved/SurfaceShots/before_{follow,tactical,above}.png`.

- [ ] **Step 1:** Add the flag. In a 1.5 s timer call `ASandboxController::TacticalPressed(Now)` then `TacticalReleased(Now)` with the same time, which is a tap.
- [ ] **Step 2:** Run `scripts/ue build`. Expected: `BUILD PASS`.
- [ ] **Step 3:** Take the baseline. Open each image and check the view is what its name says.

```bash
scripts/ue shot Saved/SurfaceShots/before_follow.png   -SandboxSeed=1
scripts/ue shot Saved/SurfaceShots/before_tactical.png -SandboxSeed=1 -SandboxTactical
scripts/ue shot Saved/SurfaceShots/before_above.png    -SandboxSeed=1 -SandboxMapShot
```

- [ ] **Step 4:** Measure the baseline as in "Measuring frame rate" (3600 frames, full screen, `-SandboxAttack`, on the seed among 1–20 with the most pines; record the seed and resolution). Note median and 99th percentile `FrameTime`, and `buildMs` from the `SANDBOX_MAP` log line.
- [ ] **Step 5:** Commit the flag and the doc line.

### Task 2: Texture sources

**Files:**
- Create: `scripts/fetch_map_textures.py`, `SourceArt/MapTextures/SOURCES.md`, `SourceArt/MapTextures/*.jpg`
- Modify: `.gitattributes` (add `SourceArt/MapTextures/*.jpg filter=lfs diff=lfs merge=lfs -text`)

**Produces:** files `T_<Set>_Color.jpg`, `T_<Set>_Normal.jpg`, `T_<Set>_Rough.jpg` for `Grass`, `Earth`, `Stone`, `Bark`, `Foliage`; `T_Water_Normal.jpg` only.

| Set | ambientCG ID | Alternates |
| --- | --- | --- |
| Grass | Grass004 | Grass001, Grass005 |
| Earth | Ground109 | Ground110 |
| Stone | Rock063 | Rock064 |
| Bark | Bark014 | Bark015 |
| Foliage | ScatteredLeaves009 | Ground106 |
| Water | Ice003 (ripple normal) | Ice002 |

- [ ] **Step 1:** Write the script: standard library only; download `https://ambientcg.com/get?file=<ID>_1K-JPG.zip` (User-Agent `map-texture-fetch`) into a new temporary directory; copy out only the members `<ID>_1K-JPG_Color.jpg`, `_NormalDX.jpg`, `_Roughness.jpg` under the names above; fail loudly if a member is missing. Run it with `python3 -I`.
- [ ] **Step 2:** Run it. Expected: 16 jpg files. Look at each colour map; bark should show vertical ridges. Swap to an alternate if a set is fine-grained or wrong, and record the ID used.
- [ ] **Step 3:** Write `SOURCES.md`: set, ID, `https://ambientcg.com/a/<ID>`, licence CC0 (`https://docs.ambientcg.com/license/`).
- [ ] **Step 4:** Commit. Check `git lfs ls-files` lists the jpgs.

### Task 3: Surface material and first five colours

**Files:**
- Create: `scripts/create_map_materials.py`, `Content/MapSurfaces/*` (generated)
- Modify: `Public/GeneratedMap.h`, `Private/GeneratedMap.cpp`, `Config/DefaultGame.ini`
- Test: `Private/Tests/MapPlayTests.cpp`

**Consumes:** Task 2 files.

**Produces:** `/Game/MapSurfaces/T_<Set>_{Color,Normal,Rough}`, `M_MapSurface`, instances `MI_Map_<EMapColour name>` for `Meadow`, `DryGrass`, `Dirt`, `Stone`, `Shadow`. Parameters: vector `Color`; textures `ColorTex`, `NormalTex`, `RoughTex`; scalars `Scale`, `NormalStrength`, `VarStrength`, `MacroScale`, `MacroStrength`, `RoughBase`, `RoughStrength`. `AGeneratedMap` uses a dynamic instance of `MI_Map_<name>` when it loads, else `BasicShapeMaterial`, and sets `Color` either way.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Map.SurfaceMaterials`: generate seed 5; for every section of `Ground`, `Solid` and `Decor` with vertices and index Meadow, DryGrass, Dirt, Stone or Shadow, the material's `Parent` is named `MI_Map_<name>` and its `Color` equals `FLinearColor(MapColourValue(c))`. Call `Generate(6)` and assert the same again.
- [ ] **Step 2:** `scripts/ue test SkirmishSandbox.Map.SurfaceMaterials`. Expected: FAIL (parent is `BasicShapeMaterial`).
- [ ] **Step 3:** Write the script, following `create_hud_assets.py` for imports. Import settings: Color sRGB default compression; Normal `TC_NORMALMAP`, no sRGB; Rough `TC_MASKS`, no sRGB. The script rebuilds the material graph and instance parameters on every run (the script is the source of truth). `M_MapSurface`: tangent-space normal **off**; one Custom node fed by absolute world position, vertex normal WS, the textures and parameters; main output base colour, extra outputs `OutNormal` (float3) and `OutRough` (float1); `Color` is multiplied in as `Tint`. Node code:

```hlsl
float3 W = pow(abs(N), 4); W /= dot(W, 1);
float2 X = P.yz / Scale, Y = P.xz / Scale, Z = P.xy / Scale;
float3 L = float3(0.299, 0.587, 0.114);
float Mean = max(dot(ColorTex.SampleLevel(ColorTexSampler, 0.5, 16).rgb, L), 0.001);
#define LUM(uv) (dot(Texture2DSample(ColorTex, ColorTexSampler, uv).rgb, L) / Mean)
float V = LUM(X) * W.x + LUM(Y) * W.y + LUM(Z) * W.z;
float M = LUM(P.xy / MacroScale);
float3 TX = UnpackNormalMap(Texture2DSample(NormalTex, NormalTexSampler, X)).xyz;
float3 TY = UnpackNormalMap(Texture2DSample(NormalTex, NormalTexSampler, Y)).xyz;
float3 TZ = UnpackNormalMap(Texture2DSample(NormalTex, NormalTexSampler, Z)).xyz;
TX.xy *= NormalStrength; TY.xy *= NormalStrength; TZ.xy *= NormalStrength;
float3 NX = float3(TX.xy + N.yz, abs(TX.z) * N.x);
float3 NY = float3(TY.xy + N.xz, abs(TY.z) * N.y);
float3 NZ = float3(TZ.xy + N.xy, abs(TZ.z) * N.z);
OutNormal = normalize(NX.zxy * W.x + NY.xzy * W.y + NZ * W.z);
float R = Texture2DSample(RoughTex, RoughTexSampler, X).r * W.x + Texture2DSample(RoughTex, RoughTexSampler, Y).r * W.y
    + Texture2DSample(RoughTex, RoughTexSampler, Z).r * W.z;
OutRough = saturate(RoughBase + (R - RoughTex.SampleLevel(RoughTexSampler, 0.5, 16).r) * RoughStrength);
return saturate(Tint * lerp(1, V, VarStrength) * lerp(1, M, MacroStrength));
```

Starting values: `Scale` grass 300, earth 300, stone 250, bark 100, foliage 150, water 600; `NormalStrength` 1, `VarStrength` 0.5, `MacroScale` 1700, `MacroStrength` 0.25, `RoughBase` 0.9, `RoughStrength` 0.3.

- [ ] **Step 4:** `scripts/ue py scripts/create_map_materials.py`. Expected: `PY PASS`.
- [ ] **Step 5:** Load the parents in `ApplyMesh` with `LoadObject<UMaterialInterface>(..., LOAD_NoWarn | LOAD_Quiet)`. Add to `DefaultGame.ini` under `[/Script/UnrealEd.ProjectPackagingSettings]`: `+DirectoriesToAlwaysCook=(Path="/Game/MapSurfaces")`.
- [ ] **Step 6:** `scripts/ue build`, then `scripts/ue test SkirmishSandbox.Map`. Expected: both PASS.
- [ ] **Step 7:** Check the fallback: move `Content/MapSurfaces` aside, run `scripts/ue shot Saved/SurfaceShots/fallback.png -SandboxSeed=1`, expect flat colours and `SHOT` pass, move it back.
- [ ] **Step 8:** `scripts/ue shot` once more and search `Saved/AgentLogs/shot.log` for `Failed to compile`. Expected: none (the headless script does not compile shaders, so this is the real shader check).
- [ ] **Step 9:** Commit.

### Task 4: Owner checkpoint

**Consumes:** Task 1 baseline.

- [ ] **Step 1:** Take `after_{follow,tactical,above}.png` with the Task 1 commands. Open them. Adjust the Task 3 values until surfaces show depth without tiling or mud, rerunning the script.
- [ ] **Step 1b:** Apply the light tune in `CreateSandboxSky` (`Private/SandboxSky.cpp`): sun pitch -42 (was -55), sky light intensity 0.8, and an unbound `UPostProcessComponent` with ambient occlusion intensity 0.6 and radius 150. `scripts/ue build` and `scripts/ue test`, expected PASS (it also affects the flat arena). Take `lit_{follow,tactical,above}.png`. Commit it separately so it can be reverted alone.
- [ ] **Step 2:** Measure frame time and `buildMs` as in Task 1. Record both sets of numbers in `docs/current-state.md`; commit.
- [ ] **Step 3: STOP.** Show the owner the three versions of each view (`before`, `after`, `lit`) side by side, and the numbers. If they say the depth is right, continue. If not, skip Tasks 5 and 6 and still do Tasks 7b and 8 (owner's decision: trees regardless); Task 7's tint needs `FMapMesh::Tint` and `Colors` from Task 6, so skip it too. Trees are then drawn in flat colours, so add the `Colors` array only if needed by a later task. The light tune stays or is reverted on the owner's judgement of the `lit` shots.

### Task 5: Bark, foliage and water

**Files:** Modify `scripts/create_map_materials.py`, `Private/Tests/MapPlayTests.cpp`.

**Produces:** `MI_Map_Timber` (Bark), `MI_Map_Needles` and `MI_Map_Tips` (Foliage), `MI_Map_Pool`.

- [ ] **Step 1:** Extend `SurfaceMaterials` to every `EMapColour` except `Unseen`, including `Water`. Run it. Expected: FAIL on Timber.
- [ ] **Step 2:** Add the instances. `Pool` uses the water normal with `NormalStrength` 0.25, `VarStrength` 0, `MacroStrength` 0, `RoughBase` 0.5, `RoughStrength` 0; give it the grass Color and Rough textures, which its strengths zero out.
- [ ] **Step 3:** Run the script, then `scripts/ue test SkirmishSandbox.Map`. Expected: PASS. Shot and shader-log check as Task 3 Step 8.
- [ ] **Step 4:** Commit.

### Task 6: Ground blending

**Files:** Modify `Private/MapShapes.h`, `Private/MapShapes.cpp`, `Private/GeneratedMap.cpp`, `scripts/create_map_materials.py`; test `Private/Tests/MapPlayTests.cpp`.

**Produces:**
- `FMapMesh::FSection::Colors` (`TArray<FColor>`, one per vertex) and `FColor FMapMesh::Tint = FColor::White`.
- `void Triangle(EMapColour, FVector A, FVector B, FVector C, const FVector& Outward)` gives all three corners `Tint`; overload `... const FColor (&Corners)[3])` gives each its own, swapped along with the corners.
- `AddGround` puts every face in the `Meadow` section with R = meadow, G = dry grass, B = dirt, summing to 255.
- `M_MapGround`, `MI_Map_Ground` with vectors `MeadowColor`, `DryColor`, `DirtColor` and the Grass and Earth texture sets.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Map.GroundWeights`, for seeds 1 to 20, calling `MapShapes::AddGround` directly: only the Meadow section has vertices; `Colors.Num() == Vertices.Num()`; `R + G + B == 255` for each; and every face whose centre is below the water surface or has `Cell_Road` has B = 255 on all three corners. Also assert that over all seeds some vertex has 0 < B < 255 on a face, i.e. some face mixes corner values.
- [ ] **Step 2:** Run it. Expected: FAIL to compile (`Colors` missing).
- [ ] **Step 3:** Implement. Per grid vertex: dirt if any adjacent face meets the current dirt rule, else dry if `PerlinNoise2D(vertex / 1700 + (Seed & 255, 0.5)) > 0.2`, else meadow. Pass `Colors` to `CreateMeshSection`. After `ApplyMesh(Ground, ...)` set the Meadow section to a dynamic `MI_Map_Ground` with the three palette colours (fallback: leave the flat meadow material).
- [ ] **Step 4:** `M_MapGround`: the Task 3 sampling once per texture set (share the code as a string in the script), then with vertex colour `C`: `b = saturate((C.b - 0.5 + (VEarth - 1) * 0.35) * 1.5 + 0.5)`; colour `lerp(VGrassTerm * (MeadowColor*C.r + DryColor*C.g) / max(C.r + C.g, 0.001), VEarthTerm * DirtColor, b)`; normal and roughness `lerp(grass, earth, b)`, normal renormalised.
- [ ] **Step 5:** Update `SurfaceMaterials`: the ground's Meadow section has parent `MI_Map_Ground`.
- [ ] **Step 6:** Build, run the script, `scripts/ue test SkirmishSandbox.Map`. Expected: PASS. Shots; roads and pond banks must read clearly.
- [ ] **Step 7:** Commit.

### Task 7: Object tint

**Files:** Modify `Private/MapShapes.cpp`, `Private/GeneratedMap.cpp`, `scripts/create_map_materials.py`; test `Private/Tests/MapPlayTests.cpp`.

**Consumes:** `FMapMesh::Tint`, `Colors` (Task 6).

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Map.ObjectTint`: calling `AddObject` for every object of seed 5 twice gives identical `Colors`; every channel is in [224, 255] with R = G = B; at least two different values occur.
- [ ] **Step 2:** Run it. Expected: FAIL (all 255).
- [ ] **Step 3:** At the start of `AddObject` set both meshes' `Tint` to a grey from `HashCombine(Seed, Index)` in [224, 255], without consuming the `Look` stream (that would change existing shapes). In `M_MapSurface`, multiply `Color` by the vertex colour. Flat fallback materials ignore it.
- [ ] **Step 4:** Build, script, `scripts/ue test`. Expected: PASS. Shots on seeds 1, 5 and 12.
- [ ] **Step 5:** Commit.

### Task 7b: Trees stop walking only

The written rules say Trees do not block shots or sight, but the built-in pine does (owner's decision, 2026-12-27: follow the rules).

**Files:** Modify `Public/GeneratedMap.h`, `Private/GeneratedMap.cpp`, `docs/decisions.md`; test `Private/Tests/MapPlayTests.cpp`.

**Produces:** a `Trees` mesh component on `AGeneratedMap` that collides like `Solid` but ignores `ECC_Visibility`. `BuildObjects` passes its mesh as the `Solid` argument of `AddObject` for Pine spots.

- [ ] **Step 1:** Change the blocker test so a pine stops a unit (on `Trees`) and lets the visibility trace through; other kinds are unchanged. Include `Trees` in the footprint-vertex check and in `SurfaceMaterials`.
- [ ] **Step 2:** `scripts/ue test SkirmishSandbox.Map`. Expected: FAIL to find `Trees`.
- [ ] **Step 3:** Add the component and route Pine spots to it.
- [ ] **Step 4:** `scripts/ue build`, `scripts/ue test`. Expected: PASS. If an army or combat test relied on a pine blocking, report it before changing the test.
- [ ] **Step 5:** Record the change in `docs/decisions.md`; commit.

### Task 8: Fractal trees

**Files:** Modify `Private/MapShapes.h`, `Private/MapShapes.cpp`; test `Private/Tests/MapPlayTests.cpp`.

**Produces:** `bool MapShapes::IsBroadleaf(int32 Seed, const FVector2D& Position)`: `FMath::PerlinNoise2D(Position / 4000.0 + FVector2D(Seed & 255, 17.5)) > 0`, so kinds come in patches and most groves are one kind (owner's decision).

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Map.FractalTrees`, over seeds 1 to 20, building each Pine spot alone into fresh meshes:
  - broadleaf share over all spots is between 0.35 and 0.65;
  - of all pairs of pine spots closer than 500 cm, at least 0.8 are the same kind;
  - the collision mesh of a broadleaf spot has positions only in the `Unseen` section, all within the footprint radius horizontally, reaching from below the lowest ground to within 1 cm of the highest foliage vertex;
  - every `Decor` vertex is within `Min(HalfExtent) + 1` cm horizontally of the spot centre and no higher than `GroundRange.Y + Height + 1`;
  - the lowest foliage vertex (Needles or Tips) is at most 160 cm above `HeightAt(centre)`;
  - building twice gives identical vertices;
  - a footprint with radius 40 cm and height 250 cm still passes the two bounds.
- [ ] **Step 2:** Run it. Expected: FAIL to compile.
- [ ] **Step 3:** Implement. A broadleaf spot emits one hidden (`Unseen`) volume into its collision mesh, shaped around the crown: footprint radius from `Ground.X - SinkCm` up to the crown's widest height, tapering to the crown top. It stops walking and the follow camera (which pulls in as it does for a pine). `AddBroadleaf` draws into `Decor` from its own `FRandomStream`:
  - trunk: 6-sided Timber prism from `Ground.X - SinkCm` to 0.25 × height, radius 0.22 × R;
  - three branches from its top, 120° apart (±25°), tilted 30–50° from vertical; each splits into three the same way, to depth 3; child length × 0.75, radius × 0.65; 4- or 5-sided Timber prisms;
  - every branch end gets a faceted clump (two 6-sided cones base to base), radius 0.22–0.3 × R, Needles or Tips;
  - six low clumps around the trunk top, their bottoms within 160 cm of the ground;
  - clamp every clump centre to `R - clumpRadius` from the axis and `top - clumpRadius` in height, and branch ends likewise.
- [ ] **Step 4:** Build, `scripts/ue test`. Expected: PASS, including the existing blocker tests unchanged.
- [ ] **Step 5:** Shots (follow, tactical, above, seeds 1 and 12) and frame time and `buildMs` on the seed with the most pines among 1–20. If over budget, reduce depth to 2. A rematch in the running game must show new trees and nothing left over.
- [ ] **Step 6:** Commit.

### Task 9: Verification and handoff

**Files:** Modify `docs/current-state.md`, `docs/decisions.md`, `docs/architecture.md`, `docs/development-workflow.md`, the spec's status line.

- [ ] **Step 1:** `scripts/ue build`, `scripts/ue test`, `scripts/ue run 90`. Expected: all PASS.
- [ ] **Step 2:** Record: what was built, commands and their actual output, before and after frame time and build time, the texture decision (and that variation is derived in the material from the colour map), how to rerun the two scripts, and that nobody has judged it by hand yet.
- [ ] **Step 3:** Commit on `dev`. Show the owner the screenshots and ask for a hand-played match.
