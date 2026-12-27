# Army unit production guide

Blender 5.3 · Draft 1 · First example [Dwarven Warrior](Dwarves/Warrior/README.md)

Use the same review process for every faction. Share a skeleton within a compatible body family. A dwarf, an elf and a boar can use the same quality checks without sharing proportions or a bind pose.

## 1. Approve a silhouette

- Collect the roster description, side and rear details, colors and role-defining equipment. Record any correction to misleading perspective in the reference.
- Compare a front view, profile, rear view and formation thumbnail. Check recognition from behind at the over-shoulder camera height. Keep the primary weapon readable and leave the aiming area clear.
- Get proportions and colors approved. Keep one editable master at `SourceArt/Armies/<Army>/<Unit>/<Unit>.blend`. Match the folder and file names so the exporter finds it. Keep the unit README, verifier and measurements beside it and put images and clips in `Previews/`. Update it in place. Keep approved proportions as reference images.

## 2. Clean the mesh

- Work in centimeters, with one Blender unit equal to one centimeter, metric scale 0.01, Z up and the face toward −Y. Put the root on the floor between the feet. Check applied scale and rotation before binding.
- Spend triangles on silhouette, joint shapes and equipment. Merge continuous bands and remove buried caps where safe. Weld only within a continuous surface. Keep independently moving armor parts separate even when stored in a single mesh.
- Recalculate outward normals on closed pieces. Inspect thin surfaces, coplanar faces, isolated vertices, duplicate faces and internal intersections. Check manifold edges per shell, positive triangle area and stable triangulation before the armature modifier. Closed pieces can still intersect.
- Share one material where practical. In this palette, use a face-corner Color attribute with RGB pigment and alpha metallic. Preserve the flat facets. Document any texture UVs separately. No unique baking UVs are required for these solid colors.
- Save a profile render showing the sharpened edge pointing forward in the ready pose. Check the grip pivot, wrist axis and blade travel through the striking arc. Keep the weapon separable.

## 3. Establish a skeleton family

- Build the neutral pose before animating. Relax arms away from the torso, bend elbows and knees slightly and keep feet flat. Allow enough space for armor and equipment. Neutral wrists can rotate the weapon away from its ready orientation.
- Reuse the approved armature data, rest transforms, roll, names and parent relationships for a compatible unit. Fit the new mesh to that bind pose. If limb lengths or anatomy must change, version the skeleton and test retargeting. Use a separate mount rig with seat and hand anchors for riders.
- Use root → pelvis → spine_01 → spine_02 → neck_01 → head. Branch clavicle → upperarm → lowerarm → hand from spine_02 and thigh → calf → foot from pelvis. Add _r and _l from the character's perspective. Keep equipment under the gripping hand. The example uses axe_r.
- Normalize every vertex. Prefer one rigid influence for a plate or weapon. Blend adjacent bones at joints. Start with a maximum of four influences and measure in engine. Check that the rigid pieces move together, with no loose equipment or collapsing elbows.

## 4. Author and test movement

Use separate named actions at 30 fps. In-place walk and run should match the intended travel speed. Compare planted foot travel to actor displacement. Record contact frames, strike timing and any root translation. Keep shared locomotion distinct from equipment-specific clips.

Review idle, walk, run, guard, attack, hit and death. For loops, match first and last poses and check velocity across the seam. Inspect a frame before and after each extreme. Watch the blade, both hands, beard, shoulders, skirt, knees and heels. Check weapon clearance, floor penetration, hovering, sliding, silhouettes and recovery into idle. Run automated checks again after editing.

## 5. Build distance versions

| Level | Initial infantry budget including gear | Preserve first |
|---|---:|---|
| 0 | 2,000–3,000 | Close camera, expression, grip, armor trim |
| 1 | 1,000–1,500 | Helmet, eyes, beard, faction colors and role |
| 2 | 400–700 | Large color areas, stride and weapon profile |
| 3 | 150–300 | Outline, weapon family, team patch and foot contacts |

These are starting estimates for infantry. Record exceptions for large creatures or mounts. Simplify small ornaments first, then combine bands and simplify cross sections. Keep joint centers, sole contact points, attachment axes and silhouette landmarks aligned. Compare versions at the same pose, then at intended screen sizes. Check popping in motion. Choose switching thresholds from real gameplay views and profiling.

## 6. Handoff and engine validation

Keep the approved study, bind pose, rigged file, clip list, screenshots, measured counts and checks together. Record unresolved defects. A Blender pass covers authoring only.

For Unreal, export one skeletal level at a time in the bind pose with the intended armature, centimeter conversion once, face smoothing, fixed triangles and no added leaf bones. Bake actions individually at 30 fps. Check that the import preserves normals, color alpha, weapon attachment and bone hierarchy. Confirm facing and height against a measured actor before reusing a yaw correction. Test animation events, transitions, foot sliding, shadows and LOD changes. Profile a representative formation for sections, draw calls, skinning, frame time and memory. Record hardware, troop count and view distance before setting final budgets.

Epic references · [Skeletal mesh FBX pipeline](https://dev.epicgames.com/documentation/unreal-engine/fbx-skeletal-mesh-pipeline-in-unreal-engine) · [Skeletal mesh rendering](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-rendering-paths-in-unreal-engine)

## Copy for each unit

| Review item | Record |
|---|---|
| Faction, role, owner and version | |
| Reference and approved deviations | |
| Height, facing and grip axes | |
| Skeleton family and bind compatibility | |
| Material, color channels and UVs | |
| Triangles per level including gear | |
| Actions, timing, contacts and speed | |
| Automated results and visual review | |
| Remaining issues and sign-off | |
| Engine import, play check and profile | |

## Motion review additions from Warrior A02

- Confirm the character's forward axis in profile. During the planted phase of in-place movement, the foot must travel opposite that axis. Check each leg independently. Calculate the nominal actor speed by dividing the planted travel by the contact time. Verify foot locking again with the moving actor.
- Compare a walk and a run from the same camera. Change stride timing, recovery height, lean and arm drive. For a running gait with flight, verify an interval when both soles clear the ground. A walk should maintain support.
- Put idle and guard side by side or back to back. Use a lowered center of mass, a protective weapon position and a clear change in arm silhouette.
- For a two-handed weapon, solve both arms from a shared shaft and two grip points. Check reach before baking, measure secondary grip drift over the locked interval and test the approach and release visually. Document which hands may contact the weapon for each clip.
- Keep the rig, neutral pose, detail levels and all individual actions in the same Blender file. Leave the move under review active. Use videos for previews.

## Ranged attacks

- Keep the held weapon separate. Identify the gripping hand and the frame when control passes to the projectile. Mark the release on the action and each occurrence in the review timeline.
- Review anticipation, release, follow-through and recovery from the side. Check hand contact up to release, clearance around the head and limbs, flight direction, and the return to a usable ready pose.
- Record the preview speed, gravity, visibility reset and rearm timing. When integrating with the game, confirm who owns the projectile and remove preview-only flight before enabling a gameplay projectile. Check for duplicate weapons or an empty grip during interrupted attacks.
- See the [Goblin Spearman](Orcs_and_Goblins/Goblin_Spearman/README.md) for a thrown weapon example.

## Large infantry review

- Compare the large unit beside approved infantry on the same floor using an orthographic camera. Measure height in the neutral pose and record how the ready stance changes the silhouette.
- Check low hands against toes, thighs and the floor during breathing, turns, locomotion and falls. Compare the back, heels and hands at every detail level when the character falls.
- Mark the strike in the action and each preview repetition. For a low strike, measure the weapon's closest approach to the floor at each detail level. Keep the attacking hand in contact with the grip.
- Document additional triangles by feature. Review the [Troll example](Orcs_and_Goblins/Troll/README.md) before applying a larger budget to another unit.
