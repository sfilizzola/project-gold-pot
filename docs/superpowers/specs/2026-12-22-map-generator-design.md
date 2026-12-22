# Random map generator: design

Date: 2026-12-22. Status: approved by the project owner; implemented on `dev` on 2026-12-22. Not judged by a person. Measurements and known limits: docs/current-state.md.
Intended home: `docs/superpowers/specs/` in /Users/sfilizzola/Gitprojects/project-gold-pot.

Lines marked **(my call)** were chosen by the writer, not by the project owner, and can be overruled.

## Intent

The game builds a new 200 x 200 m battle map by itself: hills, water, obstacles, difficult terrain and decoration. The player sees only the finished map. The work is split into layers so it is easy to build and check, not so the player can step through it.

## Goals

- A free random map: roads, water and ruins may appear anywhere or not at all.
- Rolling hills that can be walked up everywhere. Hills hide units and block shots.
- Ponds and rivers sit slightly below ground level.
- Difficult terrain that can be crossed, but slowly.
- Every seed gives a playable map.
- The low-poly look of `docs/art-direction.md` and the colours of `docs/maps/gate/kit.md`.

## Non-goals

- Mirrored or balance-scored maps.
- Cliffs, ramps, overhangs, caves, deep or impassable water.
- Combat bonuses for high ground.
- Themes, biomes, weather, destructible scenery.
- Showing or approving generation stages, or an in-editor map editing tool.
- Saving maps to disk. The seed is enough **(my call)**.
- Multiplayer.
- Final art.

## Anti-goals

The work has failed, even if it runs, when: a unit can get trapped; the two sides cannot reach each other; objects float or are buried; there is no room to move a formation; or different seeds look alike.

## Constraints

- Unreal Engine 5.9, the existing C++ module, developed on macOS with PC as the target.
- No scenery models exist. The only character asset is the stickman.
- The current code assumes a flat 40 m floor: spawn spots, enemy positions, builder camera. Units walk in straight lines. There is no navigation mesh.
- Follow `AGENTS.md`: no worktrees, work on `dev`, verify with `scripts/ue`.
- The ruined gate study (`docs/maps/gate/`) stays a separate, unaffected piece of work.

## Approaches considered

| Approach | For | Against |
| --- | --- | --- |
| **A. Own C++ generator (chosen)** | Map is plain data first, so many seeds can be tested without opening the game. Matches how team rules are built. | Placement rules are ours to write. Tuning means settings or code. |
| B. Unreal PCG graphs | Visual tuning of scatter. | Binary assets, hard to review and test. Hills and water still need their own code. |
| C. Hand-built chunks, shuffled | Each chunk looks crafted. | Needs dozens of chunks that do not exist. Edges must match on hills. Repeats. |

The owner chose A: a free random map depends on checking that every seed is playable.

## Design

### Two steps

1. **Plan the map.** Pure C++, no actors or world. Input: seed and settings. Output: a data description (ground heights, water and road areas, a list of objects with kind, position, rotation, size, and difficult areas). The same seed, settings and build give the same result.
2. **Build the map.** Turn that data into ground mesh, water surface, objects and navigation.

### Layers, in order

| # | Layer | Content | Effect on play |
| --- | --- | --- | --- |
| 0 | Reservations | Two start zones, one walkable route between them | Later layers keep these clear |
| 1 | Ground | Hills; optional dirt roads | Walkable everywhere |
| 2 | Water | Optional ponds and rivers in low ground | Slows |
| 3 | Big objects | Boulders, pines, ruin walls and arches, fences | Block movement, shots and sight |
| 4 | Difficult terrain | Thick brush, rubble | Slows, does not block sight |
| 5 | Small objects | Grass tufts, pebbles, torches | Decoration, no collision |

A final check confirms the start zones connect and that no walkable area is sealed off. A failing map is repaired or regenerated from a seed derived from the first, so the result stays repeatable **(my call)**.

### Sizes and numbers

Starting values, all editable in Project Settings like the team rules **(my call)**:

- Start zones: 40 x 20 m, flat at 0 m, at opposite ends.
- Base ground 0 m. Hills rise to at most 8 m, slopes at most 30 degrees.
- Water: bed -0.5 m, surface -0.15 m.
- Difficult terrain, water included: half speed.
- Gaps between big objects: at least 4 m, or none (touching), so no squeeze points.
- Route between start zones: at least 8 m wide.
- Map edge: an invisible wall, dressed with rocks and trees.

### Play changes

- **New map** each time a match is started from the team builder. The seed is shown on screen and logged. `-SandboxSeed=N` fixes it **(my call)**.
- **Default flow** uses the generated map. The flat arena stays available behind a launch flag and for existing tests **(my call)**.
- **Spawning:** the team starts in one zone, the placeholder enemy blocks in the other, all standing on the ground.
- **Getting around:** move orders, followers and attackers path around obstacles. Direct control with WASD is unchanged. Paths prefer to skirt slow ground when the way round is quicker **(my call)**.
- **Slow terrain** slows whoever is in it, the controlled unit too. A group keeps moving together at its slowest member's speed, as it does now **(my call)**.
- **Line of sight:** Attack units only fire at what they can see. In range but blocked, they move until they can see **(my call)**.
- **Groups and obstacles:** each member finds its own way. A group may break shape to get past an obstacle and then re-forms **(my call, to confirm)**.
- **Groups and sight:** each member needs its own clear shot. The leader moves the group until it can see; members stay in formation and hold fire while blocked **(my call, to confirm)**.
- **Water** can be walked through anywhere.

### Look

Flat-shaded simple shapes made for the project, in the gate kit's colours. Each object kind must be replaceable by a real model later without changing the planning code.

## Delivery order

Each stage ends with something that can be run and checked.

1. Plan step with tests.
2. Build step: walk a team across a generated map with blocking obstacles.
3. Pathfinding for orders, followers and attackers.
4. Slow terrain and line of sight.

## How we know it works

- Automated tests over at least 500 seeds: start zones connected, no sealed areas, slope and gap limits held, no object overlapping a start zone, route or other blocker, same seed gives the same plan.
- `scripts/ue build`, `test`, `run`, and screenshots of several seeds from above and from ground level.
- A move order across the map arrives around obstacles.
- Target: map ready within 5 seconds of pressing Start and smooth play (60 fps) on the development Mac, both measured **(my call)**.
- A person judges the look and feel; automated checks do not.

## Left to the builder

Noise and placement methods, mesh generation technique, navigation setup, class layout, and exact densities.
