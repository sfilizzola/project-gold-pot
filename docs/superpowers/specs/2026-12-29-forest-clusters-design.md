# Walkable forest clusters: design

Date: 2026-12-29. Status: approved by the project owner in brainstorming on 2026-12-29; awaiting written spec review before planning.

## Intent

Today's generated maps scatter blocking trees in loose groves where units walk around each trunk. That reads as sparse obstacles rather than a hiding place. The owner wants trees to gather into dense, immediately readable forest clusters — "blocks of trees" on hard terrain with fallen logs — that Groups walk straight into at half speed to hide, cross, or set up an ambush.

## Goals

- Every generated map has **3 to 5 distinct forest clusters** of mixed sizes, at least one large enough to hold a real ambush.
- Each forest reads at a glance from outside and from tactical view as a **dense block of trees** (overlapping crowns, dark mossy/shaded floor, fallen logs around the floor and edges).
- Groups walk **through** forest trees and logs with no collision, moving at the map's normal slow-ground factor (`SlowSpeedFactor`, currently 0.5×).
- Existing tree rules apply everywhere inside a forest with no combat or sight rule changes: **Concealed** (−66% spotting distance) and **ranged cover** (−25% incoming ranged damage).
- Forests preserve the **surprise effect**: the canopy stays completely opaque to the camera unless one of your Groups is inside it, or an enemy Group you can currently see is inside it.
- No lone trees remain in the map interior; solid `Pine` trees stay only in the border ring lining the map edge.

## Non-goals

- New combat or sight rules (no deeper hiding tier, no first-strike ambush damage bonus, no extra speed penalty for logs).
- Destroyable, burning, or animated/swaying trees.
- Special computer-opponent tactics for seeking or avoiding forests (the opponent already treats `Cell_Slow` as higher path cost via `FMapPathfinder`).
- Mirrored or symmetric forest placement.
- Authored Blender tree or log meshes (everything is built procedurally in `MapShapes`, consistent with the existing map generator).

## Design

### 1. Player experience

- **Placement and count:** Each 200 × 200 m generated map places **3 to 5 forests** at random interior spots, with mixed sizes: at least one **large** forest (about 26–34 m across) and the rest **medium or small** (about 12–22 m across). Forests stay out of both start areas, roads, water, the main route corridor (`Cell_Route`), and the edge ring strip. Forests do not overlap each other or solid blockers.
- **Shape and look:** Each forest is an organic, wavy-edged patch rather than a hard circle or square.
  - **Canopy:** Dense `ForestTree` objects spaced roughly **2.0–2.5 m** apart with wider crowns (diameter ~2.6–3.4 m) and varied heights (~5.5–9.0 m) so crowns touch and overlap into one continuous "block of trees". A forest uses the existing patch-based mix of pines and faceted broadleafs (`MapShapes::IsBroadleaf`).
  - **Floor:** The ground mesh shades forest cells slightly darker than open meadow so the exact slow-ground boundary reads on the terrain as well as under the canopy.
  - **Fallen logs:** 3 to 8 `FallenLog` objects per forest (scaled to forest area), laid along the edges and across the floor at varied angles. Logs have no collision and add no extra slow penalty; they visually signal walkable hard terrain.
- **Movement and hiding:** Every cell inside a forest is flagged `Cell_Forest | Cell_Slow`. Walking through a forest moves at `SlowSpeedFactor` (0.5×), and pathfinding (`FMapPathfinder`) treats it like any other slow ground — Groups route around a forest when open ground is quicker and walk straight through when ordered inside or when cutting across is shorter. Because trees stand ~2–2.5 m apart and `TreeNearCm` is 200 cm, every spot inside a forest is automatically covered by `SkirmishInTrees`: Groups inside show the `Concealed` chip, take −25% ranged damage, and are spotted from 66% less distance (~11 m for a Sight 2 melee Group).
- **Edge ring:** The solid border ring (`PlanRing`) keeps its `Boulder` and `Pine` mix unchanged. `PlanGroves` is removed so no scattered blocking trees appear in the interior; interior `Boulder`, `RuinWall`, `RuinArch`, and `Fence` counts remain near today's levels.

### 2. Surprise-preserving see-through canopy

- **Default state:** Forest foliage and trunks are **100% opaque** to the camera. Looking across or down onto a forest from action view or tactical view shows a solid block of trees, never giving away whether anything is inside.
- **When trees open up:** Trees become see-through **only around reveal spots** during a match:
  1. Any living **friendly Group** with at least one living member standing on a `Cell_Forest` cell.
  2. Any living **enemy Group currently seen by the viewer's side** with at least one living member standing on a `Cell_Forest` cell.
  Each qualifying Group contributes one reveal spot at the average position of its living members inside `Cell_Forest`, with a cutout radius wide enough to frame the Group (~3.0 m). Unseen enemies never produce a reveal spot. In a two-player match, each player's machine evaluates reveal spots from its own local view, so neither machine ever leaks hidden enemies.
- **How the cutout looks:** Forest trees render on their own non-colliding mesh (`Forest`) using a dedicated `Masked` material (`M_MapForest`, a variant of `M_MapSurface`). For each active reveal spot `G`, pixels of the forest mesh that lie inside a tapered cylinder/cone between the live camera position and `G` (plus a ~2.5 m halo around `G`) are thinned with a screen-space dither (`OpacityMask`), letting the player clearly see the Group and its immediate surroundings without translucency sorting glitches. The shadow pass skips the cutout (`ShadowPassSwitch`), so forest ground shadows stay solid while looking through the canopy.
- **Camera collision:** Forest trees have no collision on any channel (no `ECC_Pawn`, no `ECC_Visibility`, no `ECC_Camera`), so the camera never snaps inward when a Group enters a forest and click-to-order rays hit the ground and units underneath cleanly.
- **Lens safeguard:** If the player backs their controlled Group right up against the *outside* edge of a forest so the camera lens itself sits inside an overhanging branch, the material clips forest pixels within **100 cm of the camera position** so a single leaf triangle never fills the screen. Outside that 100 cm lens sphere, an unentered forest remains opaque.

### 3. Architecture and files

Layering follows `docs/architecture.md#where-code-lives` (`Map` never includes `Player`, `Characters`, or `Sight`).

| Area / File | Change |
| --- | --- |
| `Map/MapGenSettings.h`, `MapGenSettings.cpp` | Add `ForestTree` and `FallenLog` to `EMapObjectKind`. Add `MinForests = 3` and `MaxForests = 5` to `FMapRules` (validated in `FMapRules::Validate`); keep forest dimensions and tree spacing as constants in `MapForest.cpp`, matching `MapScatter.cpp`. |
| `Map/MapPlan.h`, `MapPlan.cpp` | Add `Cell_Forest = 64` to `EMapCell`. Add `IsTreeKind(EMapObjectKind)` returning true for `Pine` and `ForestTree`. `ForestTree` and `FallenLog` return `false` from `IsBlockingKind` and `IsSlowingKind` (slowness comes from the forest patch's `Cell_Slow` cells, not individual log/tree footprints). |
| `Map/MapLayers.h`, `Map/MapForest.cpp` *(new)* | New layer `MapLayers::PlanForests(FMapPlan&, const FMapRules&, FRandomStream&)`, called by `PlanMap` after `PlanTerrain` and before `PlanObjects`. Places 3–5 wavy patches (1 large + remaining small/medium) clear of `Cell_Start \| Cell_Route \| Cell_Road \| Cell_Water` and edge margin, falling back to alternative centres and smaller radii so at least 3 always fit. Stamps `Cell_Forest \| Cell_Slow` on each patch and populates `ForestTree` (dense jittered hex grid, ~2.0–2.5 m spacing) and `FallenLog` objects (floor and rim). Update `docs/code-map.md`. |
| `Map/MapScatter.cpp` | Remove `PlanGroves` and its pine quota so interior trees come solely from forests. Update `TryBlocker` / `PlanSlowPatches` / `PlanSmall` to avoid `Cell_Forest` for blockers and slow patches (grass/pebbles may skip `Cell_Forest` too). Keep `PlanRing` solid edge pines unchanged. |
| `Map/MapShapes.h`, `MapShapes.cpp` | Add `AddForestTree` (pine or lighter depth-2 broadleaf with wider overlapping crown, no hidden collision prism) and `AddFallenLog` (faceted horizontal trunk prism with optional stub/end taper seated on the slope). Update `AddGround` to encode `Cell_Forest` in vertex colour alpha (`Weights.a`) for darker forest floor shading (and flat-colour fallback when `bBlend` is false). |
| `Map/GeneratedMap.h`, `GeneratedMap.cpp` | Add `UProceduralMeshComponent* Forest` (no collision, `CastShadow = true`), route `ForestTree` geometry into it and `FallenLog` into `Decor`. Load `M_MapForest` instances (fallback to `BaseMaterial` if missing). Expose `SetForestRevealSpots(TConstArrayView<FVector> Spots)` updating a fixed array of shader parameters (up to 16 `(X, Y, Z, Radius)` vectors — enough for every Group on both teams). |
| `scripts/create_map_materials.py` | Update `M_MapGround` to darken ground subtly where `Weights.a > 0` (forest floor). Add `M_MapForest` (`BLEND_Masked`, triplanar texture projection identical to `M_MapSurface`, plus dithered camera-to-spot cutout, 100 cm lens safeguard, and `ShadowPassSwitch` keeping ground shadows solid) with instances `MI_MapForest_Needles`, `MI_MapForest_Tips`, `MI_MapForest_Timber`. |
| `Combat/SkirmishFieldQueries.cpp` | In `SkirmishGatherPines`, include `IsTreeKind(Object.Kind)` (`Pine` and `ForestTree`) so existing concealment and ranged-cover math works automatically inside forests. |
| `Player/SkirmishViewComponent.cpp` | Each frame during `Match`, gather one reveal spot per living friendly Group with a member on `Cell_Forest` and per living seen enemy Group with a member on `Cell_Forest`, and pass them to `AGeneratedMap::SetForestRevealSpots`. Clear the list outside `Match`. |
| `UI/SkirmishHudState.cpp` | In the minimap builder, colour `Cell_Forest` cells dark green (distinct from open meadow and brown `Cell_Slow` brush/rubble). |
| `Sandbox/TestCourse.cpp` | Replace the 6 solid `Pine` objects with a small walkable forest patch (`Cell_Forest \| Cell_Slow`, dense `ForestTree`s + `FallenLog`s) clear of all start and foe spots, so Stage 1 can be visually judged and playtested in the unit sandbox. |

### 4. Performance budget

- **Target:** Same as the map-surface-detail spec (`docs/superpowers/specs/2026-12-27-map-surface-detail-design.md`): map build well under 5 s, average frame time **under 12 ms**, and 99th percentile no more than 2 ms worse than today on a tree-heavy seed at full screen in a fight.
- **How we stay within budget:**
  - Dense 3–5 forests produce roughly 180–260 `ForestTree` objects per map.
  - Forest pines stay ~60 triangles each; forest broadleaves drop from fractal depth 3 (~830 tris) to depth 2 (~220–280 tris) with wider leaf clumps so the canopy looks denser at roughly one-third the triangle count per broadleaf.
  - All forest trees share a single `Forest` procedural mesh with only 3 material sections (`Needles`, `Tips`, `Timber`) — 3 draw calls total for every forest on the map.
  - Reveal-spot loop in `M_MapForest` exits immediately when `SpotCount == 0` (the common case when no visible Group is in a forest).

### 5. Build and review stages

1. **Stage 1 — Sandbox forest + see-through checkpoint:** Implement `EMapObjectKind::{ForestTree, FallenLog}`, `Cell_Forest`, `AddForestTree`, `AddFallenLog`, `Forest` mesh, `M_MapForest` + `M_MapGround` floor tint, `SetForestRevealSpots` wiring in `SkirmishViewComponent`, `SkirmishGatherPines`, and the small forest on `TestCourse`. Capture screenshots (outside opaque, friendly Group inside open, enemy hidden vs. seen, tactical view) and **stop for owner visual sign-off** before expanding to full maps.
2. **Stage 2 — Generated map forests + minimap:** Implement `Map/MapForest.cpp`, remove `PlanGroves` from `MapScatter`, update minimap colours in `SkirmishHudState`, and update affected existing map/play tests.
3. **Stage 3 — Performance check, full tests, docs:** Measure build time and frame time on a heavy seed against the 12 ms target, run `-DisableAdaptiveUnity` build and full `scripts/ue test`, and update `docs/code-map.md`, `docs/game-design.md`, `docs/decisions.md`, and `docs/current-state.md`.

### 6. Verification and automated tests

- **Planner tests (`Map/Tests/`):**
  - Across multiple seeds: every generated map has 3 to 5 forests, at least one large, and every `Cell_Forest` cell is also `Cell_Slow` and clear of `Cell_Start`, `Cell_Route`, `Cell_Road`, `Cell_Water`, and `Cell_Blocked`.
  - No interior `Pine` objects remain; edge ring still places solid pines/boulders.
  - Determinism: the same seed produces the identical plan, trees, and logs.
  - Connectivity: `IsFullyConnected` and `IsStartAreaUsable` hold across seeds.
- **Play and integration tests:**
  - Units walk straight through a forest without collision and move at `SlowSpeedFactor` (0.5×).
  - A Group standing anywhere inside a forest is `Concealed` and receives −25% ranged cover from `SkirmishInTrees`.
  - Reveal spots: `SkirmishViewComponent` passes a reveal spot for a friendly Group in `Cell_Forest`, passes a reveal spot for a *seen* enemy Group in `Cell_Forest`, and passes **no** reveal spot for a *hidden* enemy Group in `Cell_Forest` or for Groups outside forests.
  - Minimap draws `Cell_Forest` in dark green, distinct from meadow and non-forest `Cell_Slow`.
- **Visual & manual checks:** Screenshots in Stage 1 and Stage 2 verified by the owner, plus `scripts/ue build`, `-DisableAdaptiveUnity`, `scripts/ue test`, and `scripts/ue run`.
