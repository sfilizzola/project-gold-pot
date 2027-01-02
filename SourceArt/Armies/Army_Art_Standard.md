# Army art guide: from drawing to Unreal

Version 2, 2027-01-01. Follow this for every 3D character, new or rebuilt. Go through the stages in order.

| Stage | What the owner sees | Who passes it |
|---|---|---|
| 1. Drawing | The drawing, where its views disagree, the must-match features | **Owner** |
| 2a. Rough shape | A plain gray model laid over the drawing | **Owner** |
| 2b. Finished model | Full views and close-ups of the face, weapons, clothing and small parts | **Owner** |
| 3. Rig and bend test | Evidence in the unit's README | Agent |
| 4. Research and key poses | The key poses beside their references | **Owner** |
| 5. Full motion | Video of every action beside its reference | **Owner** |
| 6. Distance versions | Evidence in the unit's README | Agent |
| 7. In Unreal | The unit in the game | **Owner** |

The [toolkit](Toolkit.md) has every command, how to [start](Toolkit.md#start-a-character) or [resume](Toolkit.md#resume-interrupted-work) a unit, what to do [when a check fails](Toolkit.md#when-a-check-fails) and the [rollout order](Toolkit.md#rollout). Use the [`blender-image-to-3d` skill](Toolkit.md#use-the-blender-image-to-3d-skill) for techniques at each stage. Where it differs from this guide, this guide decides.

Also read: [technical settings](Army_Art_Technical.md) before opening Blender, [ranged, large and mounted units](Army_Art_Special_Units.md) when one applies, and the [research notes](Research/README.md) before animating.

Agents build all models and animations in Blender. Do not bring in generated meshes, except Meshy models and textures made from approved drawings with the [meshy-units skill](../../.claude/skills/meshy-units/SKILL.md). Do not bring in ready-made animations or motion capture. Other people's animations are references to study.

## Army height sheets

Use the [height register and army sheets](../../docs/images/scale/README.md) for relative scale. The printed heights are visual targets in centimeters. Record body height and headgear separately in the unit review. Unreal collision dimensions serve a separate gameplay purpose.

**Every new squad needs a place on its army sheet and the [combined lineup](../../docs/images/scale/all-armies.png) before modeling starts.** Include both updated sheets in the drawing review. Repeat the update when a squad leaves, its approved height changes or its representative drawing changes.

1. Agree on the height with the owner. Measure from the common floor to the helmet, crest or head. Include the mount, rider, plume and antlers as one figure. For a creature in its natural stance use the highest body point, including a hunched back or canopy. Exclude weapons and shadows.
2. Add one row per squad to the register using an approved front view. Variants share the target. Enter the source crop and measurement landmarks in pixels as described there. Mark provisional drawings as drafts.
3. From the checkout root on macOS run `swift SourceArt/Armies/HeightSheets.swift`. The renderer preserves aspect ratio at 3 pixels per centimeter, with grid lines every 25 cm. Expand the grid for taller units while keeping that scale.
4. Compare the roster with the sheet. Check every label, all feet at zero, height marks, weapon clearance and neighboring silhouettes. Commit the register, source art and both updated PNGs together. Check the combined lineup from shortest to tallest, including army names.

## Rebuild the drawing facet by facet

Treat an approved drawing as a render of a finished 3D model whose Blender file was lost. Rebuild that model. **The drawing and our model should look like two renders of the same asset.** This covers the whole figure: face, hair, hands, clothing, armor, weapons, ornaments and mounts.

- **Reproduce what you can see.** Match each visible face's shape, size and direction, where its corners and edges sit, and how densely the faces are packed. Include bevels, thickness, curves, layers and deliberate asymmetry. Do not swap drawn facets for a simpler shape or an even grid, and do not mirror a side that is drawn differently.
- **Separate shape from paint.** An edge is where the surface turns. A shadow, highlight or color change alone is not an edge. A light line along an edge may be a bevel or only paint: compare it in other views. Color must not stand in for a missing facet.
- **Hidden areas** continue the construction of the visible ones and look convincing from every angle.
- **Exact topology cannot be read from a drawing.** Match the visible result and choose the triangles behind it to suit the joints and the [triangle ranges](Army_Art_Technical.md#build-distance-versions). If a drawn facet does not fit the range or the rig, ask the owner.
- **Unclear or contradictory facets** that affect the result go to the owner with the other disagreements at stage 1, or at the next owner gate if found later.

Stage 2a judges the large masses only. Facets are judged at stage 2b and preserved in the close version afterwards. Distance versions simplify as before.

## Rules at every stage

**Starting**

- Read the unit's README first. If it has no [status block](#unit-status-and-record), say which stage the unit appears to be at and why, and confirm with the owner before working.
- One stage at a time. Do not start the next until the current one passes. Keep unapproved work marked as draft.

**At an owner gate**

- First let a fresh agent that did not build the work compare it with the drawing or reference, and fix what it finds. Give it the images and must-match features, not your opinion. On the Battle Orc, a wrong fist and a cloth cut by the skirt passed every automatic check.
- Show the required views, list the differences and defects you can see yourself, and stop.
- Name the stage when you ask, and show what you are asking about. Do not expect the owner to remember stage numbers.
- Only a clear yes passes a gate, and only for what was shown. "Better" or "carry on" is not a yes: ask.
- The owner may skip a gate. Record it as skipped and go on to the next stage. The unit stays unapproved until the owner approves what was skipped.

**Who decides**

- The owner: silhouette, proportions, colors, equipment, how an action should feel, whether to accept a known defect and whether to skip a stage.
- The agent: how the mesh is built, bone weights, file layout and fixes that change nothing approved.

**Corrections**

- Turn the owner's notes into a numbered list. Answer every item with the drawing, the version before and the version after in one image. A fix can lose a detail that was right before.
- Check that approved parts did not change.
- If the same point fails twice, stop. Say what cannot be achieved and offer choices.
- If a request changes something approved at an earlier stage, reopen that stage. Say what later work must be redone and ask before redoing it. Set the status block back to that stage.

**Evidence**

- Keep full-body views, close comparisons, formation, follow view, measurements and unresolved differences together. From stage 5, include a preview reel.
- Record which version the owner approved. Keep its renders as the baseline and repeat the same views after each later stage. Flag visible changes to approved features.
- An agent gate passes on evidence saved in the unit's folder and linked from its README.
- Report only checks you ran. A Blender pass covers authoring only.

## 1. Drawing

**Needs:** a drawing of the unit.

**Do:** follow [character-reference-analysis](../../.claude/skills/character-reference-analysis/SKILL.md), which measures the drawing with `reference.py`.

- Collect the roster description, side and rear details, colors and role-defining equipment. Record any correction to misleading perspective in the reference.
- Open all three sheets: the full turnaround, the detached body and equipment, and the head. The turnaround sets sizes. The other two show hands, equipment and head planes that it hides. Using them late cost the Battle Orc several correction rounds.
- Check for front, side and back views at one scale on one ground line, with equipment visible. Match the body height, measuring headgear separately. Record the eye line, chin, shoulder width, belt, knees and grips. Keep scale provisional where the drawing gives no dimensions.
- List where the views disagree and what is hidden. Propose how to settle each and which view guides it. Compare the size of each large item across views: the Orc's axe was drawn in two sizes, and the owner had to choose.
- Do not read the lean of a weapon from a flat view alone. Test it on the rough shape.
- Write five to seven **must-match features**, such as a tall crest or leaf-shaped shoulders.
- Study enlarged crops to see how the [facets](#rebuild-the-drawing-facet-by-facet) are built. List any visible geometry you propose to simplify and why. Anything not on the approved list is reproduced.

**Show:** the drawing, the disagreements, the must-match features and the simplifications.

**Passes when** the owner accepts the drawing and has corrected the lists. For an already approved drawing, only the lists need approval.

## 2a. Rough shape

**Needs:** stage 1, the drawing, passed.

**Do**

- Block in major masses, equipment and negative spaces in plain gray. No detail yet.
- Use the skeleton of the current unit or of the closest body family from the start, because the comparison poses the arms with it. Joint centers may still move. Weights and bending are finished at stage 3.
- Use the [High Archer comparisons](Elves/High_Archer/README.md) as the example of drawing and model side by side.
- Overlay orthographic renders on each drawing at the same scale. Correct width in front, depth in profile and gear placement from behind. Keep cameras fixed while revising the mesh.
- Measure silhouette intersection over union (IoU) separately for front, profile and rear. Divide the number of pixels inside both silhouettes by the number inside either. Include equipment and preserve gaps. Use the same reference masks, ground line, scale and camera alignment across revisions. Document how the masks were made and report each score with the overlays.
- Check recognition from behind at the over-shoulder camera height. Keep the primary weapon readable and leave the aiming area clear.

**Show:** half-transparent overlays from the front, side and back, a formation beside existing figures and the follow-camera view.

**Passes when** front, profile and rear **each reach at least 95% IoU** and the owner approves silhouette and proportions. Compare the unrounded scores to the threshold. A higher score in one view cannot compensate for another. Approved proportions do not change afterwards without asking.

## 2b. Finished model

**Needs:** stage 2a, the rough shape, passed.

**Do**

- Trace the drawn planes one by one for the head, hands and torso. Stacked rings leave an even grid that looks nothing like the drawing.
- Check the neck in profile: head and torso must read as two parts.
- Add the face, equipment and colors. Then [clean the mesh](Army_Art_Technical.md#clean-the-mesh).
- Repeat the Stage 2a overlays with the same cameras, scale and reference masks. Each view must still reach 95% IoU. This measures the outline only. A bent handle, a misplaced eye or the wrong facets can pass that check.
- Review every applicable row below, including visible details outside the Stage 1 must-match list. Compare the drawing on the left with the same crop and angle on the right. Use plain shading to find gaps and intersections and a color render to check the palette and materials.

### Required detail review

| Area | What to inspect | Evidence to show |
|---|---|---|
| Facets, on every part | Compare the shape, size, direction and density of the faces, edge placement and bevels with the [drawing](#rebuild-the-drawing-facet-by-facet). Check that each drawn edge turns sharply enough to show in plain gray. | Plain gray crops beside the drawing at the same camera, pose and scale: head, torso, limbs and each large item, from the front, profile and rear. Overlay the model's edges on the drawing where placement is in doubt. |
| Face and expression | Eye depth, gaze, brow angles, nose profile, ears, mouth opening, teeth, chin, hair, beard and headgear. Check the equivalent features on a mask, muzzle or mount. | Enlarged front and profile comparisons plus a three-quarter view to reveal depth. |
| Weapon shape | Check the weapon in isolation. Match length, thickness, shaft shape, head, socket, cutting edge and end cap. If the drawing shows a straight shaft, check that its cross sections line up from end to end. | Two isolated angles and a ready profile. For edged weapons show the sharpened edge facing forward. |
| Hands and grips | Trace the handle through each gripping hand. Check the palm, opposing thumb and curled fingers from both ends. Check clearance from cuffs, limbs and clothing. A mesh intersection alone cannot show a convincing grip. | Close-ups in hand from the side and underneath, showing where the handle enters and leaves the fist. |
| Clothing and armor | Follow each layer around the body. Compare fit, hems, seams, overlapping plates, belts, straps, cuffs and boots. Check the back, fastening points and exposed edges for gaps or clipping. | Front and rear crops plus a side view wherever layers overlap. |
| Small parts and markings | Compare the count, spacing, scale, shape, color and placement of visible details such as studs, buckles, trim and tattoos. Check that patterns continue around curved surfaces and attachments sit flush. | Enlarged crops of each distinct detail and another angle for anything that wraps around or attaches to the body. |

**Show** the front, profile, rear, formation and follow views alongside the detail comparisons. In the unit README, link the evidence for each applicable row and each must-match feature. Record what matches, what differs and any approved simplifications. One crop can cover several checks if each detail is clear.

For corrections, show the drawing, previous model and revision together at the same scale. Repeat the affected checks and verify that approved parts stayed fixed. See the Berserker [face](Dwarves/Berserker/Rebuild/Previews/Finish02/FacesReview.png), [hatchet in hand](Dwarves/Berserker/Rebuild/Previews/Finish04/HandsReview.png), [isolated handle](Dwarves/Berserker/Rebuild/Previews/Finish04/HatchetReview.png) and [grip from below](Dwarves/Berserker/Rebuild/Previews/Finish04/GripReview.png).

Fix the differences you can see before showing the model. **Passes when** the detail review is complete and the owner approves the finished likeness, colors and equipment, including any remaining differences. Save that revision and its views as the baseline for rigging.

## 3. Rig and bend test

**Needs:** stage 2b, the finished model, passed.

**Do**

- Build the neutral pose and [skeleton](Army_Art_Technical.md#skeleton).
- Run [`bend.py`](bend.py), which poses a deep crouch, an arm overhead, a twisted torso, the full weapon swing and the run. It needs the standard skeleton and actions in the file. Look at every pose, because it measures gaps and contacts but cannot tell which ones show. Pieces that lie on each other need the same blend between bones. Mounted units also test the mount's longest stride.

**Save:** an image of each pose from two sides, in the README.

**Passes when** no joint collapses, no equipment comes loose, nothing goes through the body, and the model still matches the approved views.

## 4. Research and key poses

**Needs:** stage 3, the rig and bend test, passed.

**Do**

1. Write in the README every animation the unit needs:
   - All units: idle, walk, run, guard, hit and death.
   - Its close attack, if it has one.
   - Ranged units: its throw or shot. Bows also draw, aim and release.
2. Check the [research notes](Research/README.md) for the weapon type. Reuse what fits.
3. Look for references for the rest, cheapest to use first:
   1. Animations from video games and Unreal animation libraries.
   2. Real-life videos, if those give no usable example.
   3. Any other video or reference.
4. Save what you learn in the research notes. Cite only what you have actually seen. If you cannot view a video, say so and find another or ask.
5. Pose only the key moments of each action. For an attack: windup, hit, follow-through and recovery. For walk and run: both contacts and the passing poses. [`motion.py`](motion.py) poses a one-handed unit from a file such as the [Battle Orc's](Orcs_and_Goblins/Battle_Orc/Rebuild/keys.json), and fails if a pose is out of reach, sinks into the floor or puts the weapon through the body.

**Show:** the animation list, and each key pose beside its reference frame. Show reference frames in the chat or from a temporary folder; do not commit them.

**Passes when** the owner approves the key poses.

## 5. Full motion

**Needs:** stage 4, research and key poses, passed.

**Do:** animate between the approved poses, in any order of actions. Check each action yourself before showing it:

- **Against the reference.** Compare frames for timing, weight and what moves first.
- **Feet.** In-place walk and run should match the intended travel speed. Compare planted foot travel to actor displacement. Confirm the character's forward axis in profile. During the planted phase of in-place movement, the foot must travel opposite that axis. Check each leg independently. Calculate the nominal actor speed by dividing the planted travel by the contact time.
- **Walk against run.** Compare them from the same camera. Change stride timing, recovery height, lean and arm drive. For a running gait with flight, verify an interval when both soles clear the ground. A walk should maintain support.
- **Idle against guard.** Put idle and guard side by side or back to back. Use a lowered center of mass, a protective weapon position and a clear change in arm silhouette.
- **Hits.** The windup, hit and recovery read clearly from the game camera.
- **Loops.** For loops, match first and last poses and check velocity across the seam.
- **Extremes.** Inspect a frame before and after each extreme. Watch the blade, both hands, beard, shoulders, skirt, knees and heels. Check weapon clearance, floor penetration, hovering, sliding, silhouettes and recovery into idle.
- **Two-handed weapons.** Solve both arms from a shared shaft and two grip points. Check reach before baking, measure secondary grip drift over the locked interval and test the approach and release visually. Document which hands may contact the weapon for each clip.

[`animate.py`](animate.py) moves a unit between its key poses, rolls planted boots without slipping and fails on sliding, sinking, a weapon in the body or an open loop. It does not check armor and the free hand against the body: look at those.

Run automated checks again after editing.

**Show:** every action beside its reference, from the side and from the game camera, at real and slow speed. Show the animation list from stage 4 checked against the actions in the Blender file.

**Passes when** every listed animation is inside the unit's Blender file and the owner approves the motion.

## 6. Distance versions

**Needs:** stage 5, full motion, passed. Building them earlier means redoing them.

**Do:** make three simpler copies with the ranges and priorities in [Build distance versions](Army_Art_Technical.md#build-distance-versions). Name the meshes of all four levels, the close one included, as [Files and names](Army_Art_Technical.md#files-and-names) says.

[`distance.py`](distance.py) makes them from a model built with `shapes.py`. It simplifies each named piece where the change shows least, and fails when a level sinks into the floor or the weapon cuts the body in any action. In `review.json`, `keep_until` lists the pieces that may not vanish and `importance` the ones that matter most. It does not see gaps or lost features, so look at its `switch_1` to `switch_3` sheets.

**Save:** triangle counts, a comparison in the same pose and at intended screen sizes, and the motion checks at every level.

**Passes when** all four levels have the required meshes and names, the checks pass at every level and the approved features stay recognizable at the intended distance.

## 7. In Unreal

**Needs:** stage 6, distance versions, passed.

**Do:** read [Export and Unreal](Army_Art_Technical.md#export-and-unreal) before changing anything. Commit the working state. Import into an empty test project first, and check size, facing, colors, metal and the distance switch there before replacing anything. Move the draft to the unit folder, export, import, add a new unit to the lists and run the Unreal check. Verify foot locking again with the moving actor. Until the owner approves, say "awaiting approval" in the status block and commit messages.

**Show:** tell the owner how to see the unit in the game and what to look at: walk and run against the feet, when the hit lands, transitions, size beside other units and the distance switch. Say what you could not check.

**Passes when** the owner has played with the unit and approves it. Keep the approved study, bind pose, rigged file, clip list, screenshots, measured counts and checks together. Record unresolved defects.

## Rebuilding a unit

"Rebuild the Dwarf Commander" runs the same stages on an existing unit.

- Start at stage 1 with the approved turnaround sheet in `docs/images/units/<army>/turnarounds`, not the older single picture. If there are several variants, ask which one, unless the unit's rebuild README already names it. Ask what is wrong with the current unit.
- If `Rebuild/<Unit>.blend` already exists, it is earlier work: check it first and never overwrite it. Otherwise copy the master to `<Unit>/Rebuild/Original.blend`, which stays unchanged, and let the build script write `<Unit>/Rebuild/<Unit>.blend`. Work there. Keep the draft's previews, measurements and verifier in `Rebuild/` too. The current unit stays in the game.
- Keep the unit's name, folder and the action names the game already uses. The Dwarf Commander's attack is `Chop`.
- If height, run speed, throw release or rearm timing, or a weapon bone's name changes, or the unit needs a new skeleton, tell the owner before stage 7. The game may need a code change.
- At stage 7, run [`compare.py`](compare.py) to show former and new side by side.
- At stage 7, replace the master, its measurements and previews with the draft. Git keeps the old ones. If the unit fails in the game, restore from git the master and its files, the unit's `FBX/<Unit>/` folder, its assets under `Content/Characters/Armies` and any script or code changes.
- A request for part of a unit, such as only its animations, starts at the first affected stage. Earlier stages count as passed as they stand; say so in the status block.

## Existing units

Only the rebuilt Battle Orc is approved under this standard (owner, 2027-01-01). Every other model starts again at stage 1 against its new turnaround images when the owner asks, and stays in the game unchanged until then. An unfinished unit continues from its current stage and gets a status block when work resumes. The Battle Orc was rebuilt first, and this version includes what he taught. The [rollout](Toolkit.md#rollout) proposes who comes next.

## Unit status and record

Put this at the top of each unit README and keep it current. During a rebuild the block lives in `Rebuild/README.md`, and the unit's own README only links to it:

```markdown
## Status
Stage: 4, research and key poses
Waiting on you: approve the key poses
Last approved: finished model, 2026-12-29
Skipped gates: none
```

Record below it:

| Review item | Record |
|---|---|
| Faction, role, owner and version | |
| Reference, must-match features and approved deviations | |
| Height, facing and grip axes | |
| Skeleton family and bind compatibility | |
| Material, color channels and UVs | |
| Required animations and their research notes | |
| Triangles per level including gear | |
| Actions, timing, contacts and speed | |
| Automated results and visual review | |
| Correction rounds per gate, owner's verdict on likeness and animation | |
| Remaining issues and sign-off | |
| Engine import, play check and profile | |
