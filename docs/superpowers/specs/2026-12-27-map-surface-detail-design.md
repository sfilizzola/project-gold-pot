# Map surface detail with PBR textures and fractal trees: design

Date: 2026-12-27. Status: approved by the project owner on 2026-12-27; implemented on `dev` the same day. The finished map is not yet judged by a person (docs/current-state.md).

Lines marked **(my call)** were chosen by the writer, not by the project owner, and can be overruled.

## Intent

The owner finds the generated map's flat colours plain. They want more depth while the game stays low-poly. They asked for PBR textures to be researched and used, then added fractal trees, to grow alongside the pines.

## Goals

- Surfaces on the generated map show visible depth: grain, cracks, ridges and soft variation.
- The palette of [kit.md](../../maps/gate/kit.md) and the hard low-poly facets stay. Textures add detail and do not supply colour.
- Meadow, dry grass and dirt blend softly into each other on the ground.
- Fractal broadleaf trees stand among the pines, faceted and low-poly, and no two need look alike.
- The change is judged by eye, from before and after screenshots at the in-game camera.

## Non-goals

- Textures on units, HUD or the flat arena **(my call)**.
- Authored models, other new props, grass or foliage systems.
- Trees that sway, grow during play or can be destroyed.
- Animated or reflective water. Water gets at most a faint still ripple in its normal **(my call)**.
- Changes to map planning: the same seed gives the same plan, collision, paths, sight and slow ground.
- Themes, biomes, weather, parallax or displacement, user settings.

## Anti-goals

The work has failed, even if it runs, when: the map looks photo-real or muddy; flat-coloured units look pasted on; ground types or water become harder to tell apart; a texture visibly tiles or shimmers at play distance; or nobody can see the difference from the play camera.

## Constraints

- Unreal Engine 5.9, C++ module, developed on macOS, PC as target.
- The map is built at runtime by `AGeneratedMap` from `MapShapes`: procedural meshes, one section per `EMapColour`, unshared vertices, no UVs, engine `BasicShapeMaterial` with a colour parameter.
- The map is ready within 5 seconds of Start. Frame rate is judged full screen, in a fight, on a tree-heavy seed: average under 12 ms and 99th percentile no more than 2 ms worse than today's. If it fails, cut the large variation layer, then tree depth, then ambient occlusion.
- Binary assets go through Git LFS. Texture sources must be CC0.
- `Unseen` sections collide and are never drawn. `MeshOverrides` models keep their own materials.
- Follow `AGENTS.md`: no worktrees, work on `dev`, verify with `scripts/ue`, never push to `main`.

## Approaches considered

| Approach | For | Against |
| --- | --- | --- |
| **A. Palette colours plus PBR detail (chosen)** | Adds depth and keeps the style and the match with unit models. | Custom material, ground mesh change, textures in LFS. Fine detail may vanish at camera distance. |
| B. Full PBR textures supplying colour | Richest surfaces. | Larger style change, units may look pasted on, few good free stylized sets. |
| C. No textures: colour variation, darker bases, lighting | Cheapest, no downloads. | Not the PBR route asked for, close-up surfaces stay smooth. |

The owner chose A.

For the fractal trees:

| Approach | For | Against |
| --- | --- | --- |
| **Grown in C++ at map build (my call)** | Fits the existing generator, repeatable from the seed, every tree can differ, no binary assets. | Triangle count and build time need watching. |
| A few variants modelled in Blender | Hand-tuned shapes. | They repeat, add LFS assets, and are no longer generated fractals. |
| Unreal's procedural or geometry tools | Visual tuning. | Binary assets that are hard to review and test, the reason the owner passed over this for the map. |

## Design

### Textures

CC0 sets from ambientCG or Poly Haven, 1K, one set for each kind of surface **(my call)**:

| Surface | Palette entries | Detail wanted |
| --- | --- | --- |
| Grass | Meadow, DryGrass | Soft clumped grain |
| Earth | Dirt | Pebbly grain |
| Stone | Stone, Shadow | Broad cracks and pits |
| Bark | Timber | Vertical ridges |
| Foliage | Needles, Tips | Broken, leafy mottling |
| Water | Pool | Faint ripple, normal only |

Each set gives a normal map, a roughness map and a greyscale variation map that lightens and darkens the palette colour around it, so the average colour of a surface stays the palette colour. Broad shapes are preferred over fine grain, because fine grain disappears from the camera. A short text file records each set's source page and licence.

### Material

One project material with an instance for each palette entry, replacing `BasicShapeMaterial` on the generated map. It projects the textures from world position along three axes, since the meshes have no UVs. Colour, texture set, scale, and strength of normal, roughness and variation are parameters. A second, larger and fainter layer of variation hides repetition. Surfaces stay mostly matte. The assets are made by a Python script in `scripts/`, like the other generated assets **(my call)**.

### Ground blending

The ground becomes able to mix meadow, dry grass and dirt. Each ground vertex carries how much of each it has, and the material mixes colour and detail from those weights. Faces stay flat shaded. Transitions are about one height cell wide, with the texture detail breaking up the edge **(my call)**. Road, banks and pond beds stay clearly dirt. What slows a unit does not change.

### Fractal trees

- A trunk splits into smaller branches by the same rule a few times over, with angles, lengths and thickness varied. Faceted leaf clumps close the branch ends. Bark and foliage textures apply **(my call)**.
- The planner is not changed. Each tree spot it already places is built as a pine or a broadleaf. Kinds come in patches chosen from seed and position, so most groves are one kind; over many seeds it is about half each. A spot therefore keeps its position, size and rules: it blocks movement and conceals units as a pine does.
- A pine blocks as before; a broadleaf's hidden blocker follows its crown, over the same footprint. The camera pulls in for both, as today. Trees of either look stop no shot or sight, as the written rules say (owner's decision, a change from today's built-in pine). The broadleaf stays inside the footprint and its crown starts low, so that what the player sees roughly matches what blocks **(my call)**.
- Same seed, same trees. Colours come from the Needles and Tips palette entries **(my call)**.
- A Pine entry in `MeshOverrides` replaces both looks **(my call)**.
- Branch depth is limited so the 5 second and 60 fps targets hold, measured on a tree-heavy seed.

### Added with the textures

Taken from approach C as part of the recommendation **(my call to include; can be dropped)**:

- Each object's colour varies slightly in brightness, repeatably from seed and object index.
- A light tune of sun angle, sky light and ambient occlusion in the shared sky. This also affects the flat arena.

### Checkpoint before the full work

First, grass, earth and stone only, without ground blending, on one seed. Before and after screenshots from the follow camera, the tactical camera and above go to the owner. It shows three versions of each view: today, textures only, and textures with the light tune. Colour variation is left out. The rest follows only if they say the depth is right.

Fractal trees are a separate step after it, with their own screenshots, so each change is judged on its own. They go ahead even if the textures are turned down at the checkpoint.

## How we know it works

- Existing map tests pass unchanged. A test checks that every drawn section gets the project material and that ground weights add up to one **(my call)**.
- A test checks that the same seed grows the same trees, that they stay inside their footprints and that what blocks is unchanged **(my call)**.
- `scripts/ue build`, `test`, `run`, and `shot` on several seeds.
- Map build time and frame rate are measured before and after, with a fresh baseline under the same settings **(my call)**.
- The owner judges the screenshots and a hand-played match. Automated checks do not judge looks.

## Left to the builder

Branching numbers and leaf clump shape, which exact texture sets, how the weights are stored on the mesh, the material graph, scales and strengths, and the colour variation method.
