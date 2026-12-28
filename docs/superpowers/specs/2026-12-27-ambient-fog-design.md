# Ambient fog and minimap scouting: design

Date: 2026-12-27. Status: approved 2026-12-27 and implemented; the owner has not judged the look yet.

Lines marked **(my call)** were chosen by the writer, not by the project owner, and can be overruled.

## Intent

The owner wants the battlefield to feel more immersive: a light fog through which the map can still be seen. They chose distance haze with a touch of mist over the water, and asked for a little gray on the minimap over ground nobody has seen yet.

## Goals

- The far side of the map softens into pale, cool blue, as in the [art direction](../../art-direction.md).
- Thin mist drifts over ponds and rivers.
- Minimap ground that none of the player's Groups has seen this match is lightly grayed. Once seen, it stays clear.

## Non-goals

- Fog that affects any rule: spotting, range, paths and damage are unchanged.
- Shading unseen ground in the 3D view, or graying ground again after a Group leaves.
- Volumetric fog, sunbeams, weather, or a fog setting in the menu.

## Anti-goals

It has failed if a spotted enemy is hard to make out, if group rings or water edges are lost, if arranging or the tactical view looks washed out, if roads and water cannot be read through the gray, or if nobody notices the fog.

## Approaches

- **Haze:** Unreal's height fog, beside the existing sun and sky. A screen effect was dropped: it needs its own material for the same look.
- **Mist:** a see-through layer in the shape of the water. Volumetric fog costs more, and local fog volumes fit winding rivers badly.
- **Minimap:** the owner chose true line of sight over plain Sight circles. Circles are simpler, but would clear ground behind a hill where an enemy could stand unspotted.

## Design

**Haze.** Added in `CreateSandboxSky`, so the generated map, sandbox course and flat arena share it. Starting values **(my call)**: none within 40 m of the camera, rising gently, never above 35% at any distance. Tuned from screenshots. If it washes out arranging or the tactical view, it is turned down in those views only.

**Mist.** `AGeneratedMap` draws a second layer about 40 cm above the water **(my call)**, with a new material made by `scripts/create_map_materials.py`. Soft moving patches, at most 25% opaque **(my call)**, fading out at the banks and around figures. No collision, no shadow. If the material is missing, there is no mist and the map still works.

**What counts as seen.** The map is split into 2 m cells **(my call)**. A cell is seen when a Group would spot an enemy figure standing there, by the existing rules: Sight distance, higher ground, trees, and solid objects or hills in the way. Details, all **(my call)**:

- One living figure looks for each Group.
- The near face of a boulder or wall counts as seen, so solid objects do not stay gray forever.
- Only cells still gray are checked, a limited number each frame, so clearing may trail a moving Group slightly.

**Minimap.** Gray is blended over the map picture with softened edges. Dots, routes and markers are drawn on top at full strength. An enemy shown by the existing rules appears even over gray ground.

**When it applies.** Gray starts when the match does and resets with every new match, rematch and sandbox restart. The New game preview and arranging stay clear. `-SandboxRevealAll` clears everything. The quiet-spell reveal shows enemies, not ground **(my call)**. The flat arena has no map picture, so it has no gray.

## Checks

- Automated tests: ground in the open clears; ground behind a hill or wall stays gray; it stays clear after the Group leaves; a new match resets it; the preview and arranging are clear; the per-frame limit holds.
- Before and after screenshots: behind the Commander, tactical view, arranging, beside water, and the minimap at match start and later.
- Frame time in a fight on a tree-heavy seed, against today's build: average under 12 ms and 99th percentile no more than 2 ms worse. If it fails, mist goes first.
- The owner judges the look.

## Documents to update

`game-rules.md` section 9 says "nothing shades what a Team cannot see"; that changes for the minimap. Also `game-design.md`, `architecture.md`, `decisions.md` and `current-state.md`.

## Left to the builder

Exact fog density and colours, the mist pattern, where the seen-ground data lives, and the number of cells checked each frame.
