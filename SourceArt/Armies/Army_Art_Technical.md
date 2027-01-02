# Army art: technical settings

Reference for the [stage guide](Army_Art_Standard.md). Blender 5.3 · Worked example [Battle Orc](Orcs_and_Goblins/Battle_Orc/Rebuild/README.md)

Use the same quality checks for every faction. A dwarf, an elf and a boar can share them without sharing proportions or a bind pose.

## Files and names

- Keep one editable master at `SourceArt/Armies/<Army>/<Unit>/<Unit>.blend`. Match the folder and file names so the exporter finds it. Keep the unit README, verifier and measurements beside it and put images and clips in `Previews/`. Update it in place. Keep approved proportions as reference images.
- Until stage 7, in Unreal, work in a subfolder: `<Unit>/Draft/<Unit>.blend` for a new unit, `<Unit>/Rebuild/<Unit>.blend` for a rebuild. Keep the draft's verifier, measurements and `Previews/` in that subfolder too.
- `SourceArt/Armies/units.json` lists the masters that `scripts/export_armies.py` exports and `scripts/create_army_animbps.py` builds blueprints for. Unlisted drafts are skipped.
- Name actions `A_<Unit>_<Action>`. A unit with two rigs uses the rig name in place of `<Unit>`. Keep underscores out of the action name itself: the exporter reads only what follows the last one. It exports every action in the file, so before stage 7 delete bend-test, key-pose and other scratch actions. Only the unit's listed actions remain, each present for every rig.
- At every distance level, the close one included, the exporter needs at least one mesh more than there are rigs (for example body + weapon, or body + bow + string + arrow). Their names end in `_LOD0`, `_LOD1`, `_LOD2` and `_LOD3`. `LOD1_Body` is not found; `Body_LOD1` is.
- Name the colour attribute `Color`.

## Clean the mesh

- Work in centimeters, with one Blender unit equal to one centimeter, metric scale 0.01, Z up and the face toward −Y. Put the root on the floor between the feet. Check applied scale and rotation before binding.
- Spend triangles on silhouette, joint shapes and equipment. Merge continuous bands and remove buried caps where safe. Weld only within a continuous surface. Keep independently moving armor parts separate even when stored in a single mesh.
- Recalculate outward normals on closed pieces. Inspect thin surfaces, coplanar faces, isolated vertices, duplicate faces and internal intersections. Check manifold edges per shell, positive triangle area and stable triangulation before the armature modifier. Closed pieces can still intersect.
- Share one material per unit; the import accepts exactly one. In this palette, use a face-corner Color attribute with RGB pigment and alpha metallic. Preserve the flat facets. Document any texture UVs separately. No unique baking UVs are required for these solid colors. A unit from the [meshy-units skill](../../.claude/skills/meshy-units/SKILL.md) uses one textured material instead; Unreal import of such units is not supported yet.
- Check the weapon's grip pivot, wrist axis and blade travel through the striking arc. Keep the weapon separable.

## Skeleton

- Build the neutral pose before animating. Relax arms away from the torso, bend elbows and knees slightly and keep feet flat. Allow enough space for armor and equipment. Neutral wrists can rotate the weapon away from its ready orientation.
- Share a skeleton within a compatible body family. Reuse the approved armature data, rest transforms, roll, names and parent relationships for a compatible unit. Fit the new mesh to that bind pose. If limb lengths or anatomy must change, version the skeleton and test retargeting.
- Use root → pelvis → spine_01 → spine_02 → neck_01 → head. Branch clavicle → upperarm → lowerarm → hand from spine_02 and thigh → calf → foot from pelvis. Add _r and _l from the character's perspective. Keep equipment under the gripping hand. The example uses axe_r.
- Normalize every vertex. Prefer one rigid influence for a plate or weapon. Blend adjacent bones at joints. Start with a maximum of four influences and measure in engine. Check that the rigid pieces move together, with no loose equipment or collapsing elbows.

## Actions

- Use separate named actions at 30 fps. Record contact frames, strike timing and any root translation. Keep shared locomotion distinct from equipment-specific clips.
- Keep the rig, neutral pose, detail levels and all individual actions in the same Blender file. Leave the move under review active. Use videos for previews.
- The game loads `Idle`, `Walk`, `Run`, `Guard`, one close-attack action and one shooting action. The last two can be the same action: the Dwarf Commander's `Chop` serves as both, and a ranged unit with no close attack can use its shot. `Hit` and `Death` are required in the Blender file, although the game does not play them yet.

## Build distance versions

Count triangles per figure after triangulation, including weapons and gear. Count a rider and mount together. These provisional ranges allow more detail where it improves the match to the approved drawing. A lighter model can pass review. Record any overage and the feature it preserves.

| Figure | LOD0 · close | LOD1 | LOD2 | LOD3 · far |
|---|---:|---:|---:|---:|
| Standard infantry | 6,000–10,000 | 2,000–3,000 | 800–1,400 | 300–600 |
| Elite infantry | 10,000–14,000 | 5,000–7,000 | 2,000–2,800 | 1,000–1,400 |
| Commander | 16,000–24,000 | 8,000–12,000 | 3,200–4,800 | 1,600–2,400 |
| Mounted unit | 16,000–28,000 | 8,000–14,000 | 3,200–5,600 | 1,600–2,800 |
| Large creature | 16,000–30,000 | 8,000–15,000 | 3,200–6,000 | 1,600–3,000 |

Use the mounted row for a mounted commander. Standard infantry retains its own distance targets for formations. For the other rows, LOD1, LOD2 and LOD3 start at 50%, 20% and 10% of the LOD0 range. Revisit these estimates after profiling in Unreal.

- **LOD0** — Compare the face, hairline, hands, weapon curves and armor layers against the approved close-ups. Spend additional triangles on visible differences.
- **LOD1** — Preserve the head shape, eyes, beard, faction colors and role. Simplify small ornaments first.
- **LOD2** — Preserve major color areas, stride and weapon profile. Combine trim and simplify cross sections.
- **LOD3** — Preserve the outline, weapon family, team patch and foot contacts.

Keep joint centers, sole contact points, attachment axes and silhouette landmarks aligned. Compare versions in the same pose, then at intended screen sizes. Check popping in motion. Choose switching thresholds from real gameplay views and profiling.

## Export and Unreal

- The commands are in [Rebuilding the library](README.md#rebuilding-the-library). Close the Unreal project first. The import replaces generated assets, so check for local edits.
- Ask the owner which army role a new unit fills. Every Dwarf and Orc & Goblin role already has a model; Elves have Commander (`High_Archer`), Warriors (`Woodland_Swordsman_01`) and Archers/Marksmen/Pathfinders (`Ranger_02`), while Elf Guards, Riders and Brute still await models.
- Add a new unit by hand to:
  - `SourceArt/Armies/units.json`, with the bone where the upper body starts: `spine_01`, or `rider_spine_01` when mounted. Both `scripts/export_armies.py` and `scripts/create_army_animbps.py` read it. Set `ARMY_UNITS=<name>` to export, import or build blueprints for named units only.
  - `scripts/create_skirmish_map.py`, the startup lineup. Dwarves stand on the left (`X 0`), Orcs & Goblins on the right (`X 0`), and Elves centred in front (`X -600`).
  - `SkirmishArmyBodies.h` and `.cpp` in `Source/SkirmishSandbox/Characters`: a class with height, width, run speed and attack actions, and its role in `SkirmishBodyFor`. Without the role it never appears.
- A thrown or shot weapon also has its model, hand or weapon bone, release frame and rearm frame (and launch bone if different from `hand_r`) in `SkirmishArmyBodies.cpp`. They must match the throw/shoot action. For animated arrows parented to `root` in Blender, the exporter reparents `arrow` under `spine_02` while preserving world transforms.
- For Unreal, export one skeletal level at a time in the bind pose with the intended armature, centimeter conversion once, face smoothing, fixed triangles and no added leaf bones. Bake actions individually at 30 fps. Check that the import preserves normals, color alpha, weapon attachment and bone hierarchy.
- Confirm facing and height against a measured actor before reusing a yaw correction. Test animation events, transitions, foot sliding, shadows and LOD changes.
- Profile a representative formation for sections, draw calls, skinning, frame time and memory. Record hardware, troop count and view distance before setting final budgets.

### What the pilot found in Unreal

Measured with the Battle Orc (202 cm) in a game session at 1920×1080 with a 90° view, 2027-01-01.

- **Metal.** Full metal (alpha 1.0) on a large flat face reflects the dark ground and looks black. On the axe blade, 0.3 kept the drawn color. Small parts can take more. Judge it in Unreal before calling the finished model final.
- **Distance switch.** With switch sizes 1.0, 0.5, 0.25 and 0.125, he changed level at 650, 1,250 and 2,475 cm, when he was about 270, 141 and 71 pixels tall. Judge the levels at those sizes. The sheets of `distance.py` assume 435, 220 and 110, which is stricter.
- **Real switching needs a game session.** Editor viewports and scene captures always show the close level.
- **Skeleton asset.** Reimporting does not update the rest pose stored in an existing skeleton (up to 5 cm off for the Orc). It does not show, because every action moves every bone. Check bones in a playing action.
- **Cost.** With seven Groups a side, 5,434 triangles instead of 2,984 made no measurable difference to frame time.

Epic references · [Skeletal mesh FBX pipeline](https://dev.epicgames.com/documentation/unreal-engine/fbx-skeletal-mesh-pipeline-in-unreal-engine) · [Skeletal mesh rendering](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-rendering-paths-in-unreal-engine)
