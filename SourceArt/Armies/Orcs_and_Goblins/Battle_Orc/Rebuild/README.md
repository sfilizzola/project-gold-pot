# Battle Orc 01 · rebuild

## Status
Stage: 7, in Unreal, approved. In the game on `art/army-v2`, not yet in `dev`
Waiting on you: merge into `dev`
Last approved: in the game with the lighter blade, 2027-01-01
Skipped gates: none

The owner chose the Battle Orc as the Army Production V2 pilot in place of Woodland Swordsman 01. The rebuild follows [drawing 01](../../../../../docs/images/units/orcs-goblins/turnarounds/battle-orc-01.png), keeps the 95% IoU minimum in profile, with 92% in front and rear because of the drawn axe (see [Rough shape](#rough-shape)), and may change anything in the current model to get closer to the drawing. The [former unit](../README.md) stays in the game on `dev` until this branch is merged. Its master is kept here as [Original.blend](Original.blend).

## Drawing specification

![Landmarks in pink, sections in blue, equipment in green](Reference/annotated.png)

[Measured specification](Reference/spec.json), version 2: 22 landmarks, 16 widths and depths, 21 equipment and surface entries with sizes, bones, materials and drawn colors. The positions were read by hand into [reference.json](reference.json). Each entry is observed, inferred (hidden but implied) or ambiguous. Drawn colors include the painting's shading, so use them as a guide to hue.

| Main size | cm |
|---|---:|
| Crown / eyes / chin above the floor | 202 / 182.5 / 145 |
| Belt top / skirt hem / boot top | 110 / 77 / 51 |
| Shoulders with pauldron | 113 wide |
| Chest | 61 wide, 55 deep |
| Belt | 62 wide, 52.5 deep |
| Boot foot | 44 wide, 56 long |
| Outside of the boots / gap between them | 119 / 31 |

### Must-match features (approved 2026-12-31)

1. Massive hunched upper body on short legs, with the head thrust forward and no visible neck.
2. Roaring face: open mouth, two large lower tusks, small bright yellow eyes under a heavy brow, long yellow-lined ears.
3. Dark iron pauldron on the left shoulder with a pale angled rim and three large spikes.
4. Oversized crescent axe in the right hand with a pale beveled edge, studded dark socket, plain brown handle and faceted pommel.
5. Bare chest and neck, with one brown studded strap crossing the back only.
6. One red band by each elbow above a stepped brown bracer.
7. Wide belt with a square pale buckle, flared leather skirt, long jagged red cloth front and rear, and heavy cuffed boots.

### Conflicts in the drawing

| Conflict | Size | Approved answer |
|---|---|---|
| Head and chin sit higher in profile | 4 cm / 3 cm | Follow the front and rear. **Owner decided 2026-12-31.** |
| Right fist and pommel sit higher in profile, while the axe head stays level | 6 cm / 10 cm | Treat the fist height as pose and raise the arm to the drawn height only when scoring the profile. Use the profile's shorter handle. |
| The rear view has a red cloth. The profile shows none behind the legs. | whole piece | Keep it, hanging close to the legs. |
| The strap is visible only from behind | hidden ends | Start it under the pauldron and tuck it into the belt at the right hip. Keep the front bare. |
| The axe head leans about 27° in front and the handle about 13°. The profile shows them in line. | about 14° | Build the axe straight and lean the whole axe about 20° when scoring the front and rear, halfway between the two. **Owner decided 2026-12-31.** |

The axe angle was found on 2026-12-31 by an agent testing the modeling skill, after the other answers were approved. The script compares positions, not angles, so it did not report it. Turning only the drawn head in the front view gives a best possible front IoU of 96.0% if it follows the handle and 97.9% at the halfway lean, before the cost of the shorter handle. The rear was not estimated.

**Correction, 2027-01-01:** that estimate turned the flat drawing and was wrong for a real axe. On the rough shape, leaning 13.5° like the handle scored 91.5% front and 91.0% rear. Leaning 20° scored 89.5% and 89.0%, because the head swings too far out and down. The axe is straight either way. **Owner decided 13.5° on 2027-01-01.**

The tool also reports the left fist and front cloth. Those are not real conflicts: the bracer and buckle hide the top of each in one view.

These choices limit the best possible profile score. Applying them to the drawing's own outline and comparing with the original gave these estimates:

| Choice | Best possible profile IoU |
|---|---:|
| Everything from the front and rear, rear cloth standing out | 92.6% |
| Proposed answers, but with the longer handle from the front | 95.8% |
| Proposed answers | 96.9% |

The shorter handle also limits the front and rear, to roughly 97–99% depending on where the hand holds it. The profile has only about 2 points to spare above the 95% minimum.

### Low-poly simplifications

None. The owner replaced the list of 2026-12-31 with the [facet rule](../../../Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet) on 2027-01-01. Small teeth, the left fist and the belt holes are modeled as drawn, and muscles are broad planes because they are drawn that way.

## Rough shape

![Rows: drawing, outline, distance from the drawing, wireframe](Rough_Shape/sheet.png)

![Current Orc, rough shape and Woodland Swordsman 01, all in Idle](Rough_Shape/lineup_front.png)

This is the record of the gray stage: LOD0 only, 2,882 triangles. `build.py` and [Battle_Orc.blend](Battle_Orc.blend) have since moved on to the [finished model](#finished-model).

| View | Current Orc | Rough shape | Minimum |
|---|---:|---:|---:|
| Front | 80.06% | 92.19% | 92% |
| Profile | 82.06% | 95.28% | 95% |
| Rear | 79.50% | 92.03% | 92% |

The current Orc was scored with the 20° lean and the rough shape with 13.5°. The rough shape gate is **ready**, with the right elbow accepted by the owner. The owner approved the shape on 2027-01-01. Every width and depth that applies passes. [Report](Rough_Shape/report.json), [gate](Rough_Shape/gate_2a.json).

Two conflicts in the drawing, answered by the owner on 2027-01-01:

1. **Axe size.** The axe is drawn about 6 cm taller and wider at the back in front and rear than in profile. No tested axe reached 95% in every view, so the model follows the profile and the front and rear minimum is 92%. Trial scores, before the last small corrections:

   | Axe | Front | Profile | Rear |
   |---|---:|---:|---:|
   | Profile size (chosen) | 92.4% | 95.0% | 91.9% |
   | Between the two | 93.4% | 93.6% | 93.1% |
   | Front size | 94.6% | 90.9% | 94.2% |

2. **Right arm.** From elbow to fist the right arm is drawn about 63 cm long and the left 43 to 47 cm. Both are built 50 cm long, as the owner chose. The right elbow is therefore 15 cm further forward than drawn and 5 cm further out.

The skeleton copy keeps its bone names, but shoulders, arms, hips, knees and ankles moved to fit the drawing. Idle was looked at on one frame only. The other actions have not been checked on the new joints.

## Finished model

![Drawing on the left, model on the right](Finished_Model/detail_full_front.png)

![Current Orc, finished model and Woodland Swordsman 01, all in Idle](Finished_Model/lineup_front.png)

`build.py` opens the former master ([Original.blend](Original.blend)), builds the colored pieces from the measurements and saves [Battle_Orc.blend](Battle_Orc.blend) in this folder. It never saves the master. LOD0 has 5,450 triangles, a little under the 6,000–10,000 standard infantry range. Blending the joints at stage 3 will add some.

| View | Current Orc | Finished model | Minimum |
|---|---:|---:|---:|
| Front | 80.06% | 92.20% | 92% |
| Profile | 82.06% | 95.08% | 95% |
| Rear | 79.50% | 92.06% | 92% |

The finished model gate is **ready**: 122 checks pass, 9 do not apply, and the 2 failures are the right elbow the owner accepted. The outlines pass narrowly, so score again after any reshaping. [Report](Finished_Model/report.json), [gate](Finished_Model/gate_2b.json), [full sheet](Finished_Model/sheet.png), [game distance](Finished_Model/follow.png).

`review.py` gained one setting. A part can be measured `with` a neighbor, because the drawn axe head box includes its pale edge while the model colors that edge as its own part.

| Detail | Evidence (drawing left, model right) | Differences that remain |
|---|---|---|
| Face | [drawing, before and now](Finished_Model/correction_head_facets.png), [six views](Finished_Model/comparison_head_6views.png), [the same in gray](Finished_Model/comparison_head_gray.png), [eyes, mouth and profile up close](Finished_Model/correction_head_details.png), [front and profile](Finished_Model/detail_face.png), [ear](Finished_Model/view_ear.png), [side of the head, last version and now](Finished_Model/correction_head_side.png) | Every plane traced from [the head turnaround](../../../../../docs/images/units/orcs-goblins/turnarounds/battle-orc-01-head.png). The crown is 4 cm lower in profile than drawn, as the owner chose. The crown has a slightly sharper middle ridge, and the tongue is flatter. A few small planes remain behind the jaw. |
| Axe | [front and profile](Finished_Model/detail_axe.png), [alone](Finished_Model/detail_axe_alone.png) | Smaller than the front and rear drawings, as the owner chose. |
| Hands and grip | [arms](Finished_Model/detail_arms.png), [drawing, before and now](Finished_Model/correction_body_arms.png), [grip from inside](Finished_Model/view_handri.png), [left fist, last version and now](Finished_Model/correction_fist.png) | Four fingers and a thumb per hand, after [the detached turnaround](../../../../../docs/images/units/orcs-goblins/turnarounds/battle-orc-01-detached.png). Kept closed (axe grip and fist) for the 21-bone rig. From the front the middle of the gripping fingers is still straighter than drawn. Behind, the hollow of the left fist is shallower than drawn. |
| Clothing and armor | [waist](Finished_Model/detail_waist.png), [pauldron and strap](Finished_Model/detail_pauldron_strap.png), [boots](Finished_Model/detail_boots.png), [boots from an angle](Finished_Model/view_boot.png), [back](Finished_Model/view_back.png). Drawing, before and now: [waist](Finished_Model/correction_body_waist.png), [torso](Finished_Model/correction_body_torso.png), [armor and axe](Finished_Model/correction_body_armor.png), [legs](Finished_Model/correction_body_legs.png) | The boot splits into two browns in profile. The thighs have fewer and softer bands. |
| Small parts | the sheets above | The pauldron has four spikes in total: top, side, front and rear. Each drawn view shows three. **Owner kept four on 2027-01-01.** |

An agent that did not build the model reviewed it twice on 2027-01-01. The first time it found three blockers, although the gate already said ready: the left fist, the rear cloth and the right elbow. After the rework it found none. It rates must-match features 1, 4, 5, 6 and 7 as matching. It rates the face (2) and pauldron (3) as partly matching, for the differences above. Its quick remaining points were then changed: fist, strap end, skirt edge, cloth slit, eyes and tusks. It has not seen that last pass, or the new ears and boots.

The owner then asked for closer ears and boots. The ears now have a curved outline with a notch and a deep cup. The boots have lighter, rounded toe planes and two ankle folds. [Drawing, before and now](Finished_Model/correction_ears_boots.png).

After merging the new detached and head turnarounds from `dev`, both hands were rebuilt to match them and have been reshaped since (see below).

On 2027-01-01 the head, brows, nose, teeth and neck were rebuilt as planes traced one by one, in place of stacked rings ([head](Finished_Model/correction_head_facets.png), [profile](Finished_Model/correction_neck.png)). The neck now leaves the skull at a crease about 176 cm up, as in the full-body drawing, and slopes out into the back. The head turnaround shows a longer neck because the head is detached there.

The owner saw that the first traced version had lost small details. Compared up close, the brows sank into the forehead, the eyes were hidden, the nose was flat and the teeth covered the upper lip. Those parts and the ears were traced again ([drawing, ring version, now](Finished_Model/correction_head_details.png)).

The owner accepted the head as good enough to continue, and the body was then traced the same way: chest and stomach plates, shoulder blades, shoulder separate from the upper arm, both hands, thighs, skirt flaps, folded cloths, wider spikes and real belt holes. Each part was compared up close with the drawing and the version before.

An agent that did not build the model reviewed the body three times on 2027-01-01. It first found a blocker the gate had passed: the skirt hem cut the rear cloth in two. That is fixed. In the last round it asked for two small fixes, a raised edge in the left fist and a ragged right thumb. Both were changed afterwards and checked by the builder only. It rated three small things slightly worse than the version before: extra planes on the back, hard folds on the rear skirt, and small pale slivers on the right upper arm from behind.

The owner then asked for all seven listed differences to be fixed: small planes on the back, rear skirt folds, slivers behind the right arm, straight gripping fingers, the straight red band, the fold in the rear cloth, and the brows and eyes. The body sheets above show the drawing, the version the owner saw and the result. The right upper arm is now one piece that ends inside the band, so its lower part has its own name, `biceps right`. The shoulder check still measures the shoulder alone, with the same limit.

A new agent without any history of the model reviewed that work in four rounds and a final spot check. It sent the work back four times, for a thin band, a kinked cloth, a cut-off arm piece, a thumb tip past the fingers and a red patch on the forearm. It ended with "ready to show" and nothing worse than the version the owner saw. It still rates the fingers as better but not exact.

The owner then asked for five more corrections: the left fist, side of the head, feet, thighs and fingers. The left fist is now four fingers that wrap over the knuckles, with the thumb on the inner side. The cheek is one broad plane, the toes and heels have cut corners, and the thighs bulge above a lower band. The gripping fingers lie square to the handle and bend at both ends. A new agent without history reviewed this in three rounds and a spot check. It sent the work back twice, for an open joint in the left fist, a ragged thumb, a dark spike above the red band and a hard crease at the right shoulder. It ended with "ready to show" and nothing required. It rates the head and feet as fixed, and the fist, thighs and fingers as better but not exact. **The owner approved the finished model on 2027-01-01.**

## Rig and bend test

![Nine poses from the front and the back: drawn, crouch, overhead, twist, four moments of the swing and two of the run](Bend_Test/sheet.png)

Passed on 2027-01-01. [`bend.py`](../../../bend.py) poses the model and lists pieces that come apart or start to touch. [Measurements](Bend_Test/bend.json), [gate](Bend_Test/gate_3.json). Close views, four directions per row: [shoulder](Bend_Test/shoulder.png), [hips](Bend_Test/hips.png), [right elbow](Bend_Test/elbow.png), [waist](Bend_Test/waist.png).

| Joint | Before | Now |
|---|---|---|
| Right elbow | Upper arm and red band parted by up to 11 cm | One continuous skin. The band follows both bones by half. |
| Left shoulder | The arm broke through the pauldron | The skin follows the collarbone near the top. The pauldron follows the arm by 40%, and the strap follows the pauldron. |
| Hips | The thighs came through the skirt | Thigh tops and skirt share one blend, so the flaps fold up over a raised leg. |
| Waist | The belly came through the buckle in a crouch | The waist stays with the hips behind the belt. |

The skeleton is the one the owner saw at stage 2. LOD0 has 5,434 triangles. In the drawn pose every check gives the approved result, except that the red band is 1.5 cm shorter in profile, within the limit. An agent without history reviewed the test three times and sent it back twice. Afterwards the pauldron was shifted by 1–2 pixels, back to its approved place, and only the builder checked that.

Known and accepted by that review: front flaps crumple when a thigh is lifted high, the pauldron flattens a little with the arm straight up, and the right shoulder keeps a step above the biceps. To raise the left arm above the shoulder, an action must lift the collarbone too.

## Key poses

Approved by the owner on 2027-01-01, who chose to design all seven actions again. Research: [axe](../../../Research/Axe.md), [walk and run](../../../Research/Movement.md). [`motion.py`](../../../motion.py) reads the poses from [keys.json](keys.json), sets each boot on the floor and points the blade along the forearm. Each image shows the front, the side and the view from behind. [Measurements](Key_Poses/measured.json).

| Action | Key poses |
|---|---|
| [Idle](Key_Poses/Idle.png) | breath out, breath in |
| [Walk](Key_Poses/Walk.png) | contact and passing, right and left |
| [Run](Key_Poses/Run.png) | contact and passing, right and left |
| [Guard](Key_Poses/Guard.png) | braced behind the left bracer |
| [Chop](Key_Poses/Chop.png) | windup, hit, follow-through, recovery |
| [Hit](Key_Poses/Hit.png) | recoil, settle |
| [Death](Key_Poses/Death.png) | struck, on his knees, falling, on the ground |

In all 21 poses the targets are in reach, the axe touches only the hand, and the deepest point below the floor is 1 cm, a boot while falling. From behind, the body hides the axe in the follow-through.

## Full motion

Approved by the owner on 2027-01-01. [Film](Motion/Battle_Orc.mp4): front, side and behind, at real and half speed. Strips: [chop](Motion/chop.png), [run and walk](Motion/gaits.png), [death](Motion/death.png). [Measurements](Motion/motion.json). In Blender, play the timeline of `Battle_Orc.blend`; markers show where each action starts.

| Action | Frames at 30 fps | Notes |
|---|---:|---|
| Idle | 61, loop | breathing |
| Walk | 33, loop | 100 cm/s. The game does not play it: a moving figure always runs |
| Run | 21, loop | 189 cm/s, the speed the game expects. Both boots leave the floor twice |
| Guard | 61, loop | small shift of weight |
| Chop | 33, as before | windup by 9, held to 12, hit at 15, lowest at 17, held to 21 |
| Hit | 19 | recoil at 5 |
| Death | 51 | knees at 21, lands at 38, still from 45 |

[`animate.py`](../../../animate.py) moves the body between the poses in [keys.json](keys.json) and checks every frame: planted boots slide at most 0.01 cm per frame, the axe touches only the right hand, the body never sinks more than 0.9 cm into the floor and the loops close. The loincloth has no bones, so it sinks up to 8 cm into the floor in the fall and boots can cross it. The mesh, weights and skeleton are the approved ones, compared by checksum.

Changes to approved key poses, made for the motion: the passing boot in the run is 12 cm up, not 20; the chop plants its right boot, with less twist in the windup so the pauldron clears the jaw; in the last death pose the body lies on the floor instead of resting on its head.

An agent without history reviewed the motion three times and asked for fixes twice, in the run, the chop and the death. Its last verdict: all seven pass. It worked from still frames.

`build.py` starts from the old master, so after running it, run `animate.py` and then [`distance.py`](../../../distance.py), both with `--save`.

## Distance versions

Passed on 2027-01-01. This is an agent gate, so the owner has not judged these.

| Level | Triangles | Range | Judged at a figure height of |
|---|---:|---:|---:|
| LOD0 | 5,434 | 6,000–10,000, lighter is allowed | |
| LOD1 | 2,980 | 2,000–3,000 | 435 px |
| LOD2 | 1,390 | 800–1,400 | 220 px |
| LOD3 | 596 | 300–600 | 110 px |

![Columns: the four levels; rows: reference, side and game direction](Distance/levels.png)

Each pair beside its switch, in guard, run and chop, from the front, left, behind and the game's direction: [1](Distance/switch_1.png), [2](Distance/switch_2.png), [3](Distance/switch_3.png). The heights are for 1080 lines and assumed 435, 220 and 110 px. Unreal switches later, at about 270, 141 and 71 px ([measured](#unreal-test-import)), so each change is smaller on screen than in these images.

Every frame of all seven actions was checked at every level: the axe touches only the right hand, and the lowest point is 0.9 cm below the floor ([measurements](Distance/distance.json)). All checks of the stage 6 gate pass, apart from the right elbow the owner accepted. The close model and skeleton did not change, compared by checksum.

An agent without history reviewed the levels four times and asked for fixes three times: the buckle, eyes, cloth, left hand and a gap at the hip. Its last verdict: all three pass. Left as they are: LOD2 fills the buckle's opening, and LOD3 has a plain black mouth, an angular axe edge and a short back strap.

Still open for stage 7: see the end of the next section.

## Unreal test import

Done on 2027-01-01 in an empty Unreal 5.9 project outside the repository, beside the current Orc. Nothing in the game changed.

- Import: 21 bones, four levels, one material, vertex colors and all seven actions. `verify_armies.py` passed for both Orcs.
- Every bone in every frame is within 0.015 cm of Blender. Height is 202.0 cm.
- Automatic switching, run as a game at 1920 x 1080 with a 90 degree view:

| Level | New Orc from | Figure height | Current Orc from |
|---|---:|---:|---:|
| 1 | 650 cm | 270 px | 625 cm |
| 2 | 1,250 cm | 141 px | 1,200 cm |
| 3 | 2,475 cm | 71 px | 2,375 cm |

- Distances were sampled every 25 cm. By default the lone camera (420 cm) shows level 0, the formation camera (650 cm) level 1 and the tactical camera (1,500 cm) level 2.
- Cost: 13,314 / 8,157 / 4,084 / 1,774 vertices after import, against 7,135 / 3,214 / 1,538 / 728 for the current Orc. Frame time was not measured.
- Unreal logs "Getting valid bind pose failed", then recreates it successfully, for the new Orc only. Bones and axe line up, so it looks harmless.

![New and current Orc at the lone, formation and tactical distances](Unreal/distances.png)

The gray ball is the test project's player marker. Lighting is a plain test scene, not the game's.

![The four levels side by side, each forced](Unreal/levels.png)

### In the game on this branch

Done on 2027-01-01, after merging the latest `dev`. The owner approved him in the game the same day.

- The master, FBX files and Unreal assets are replaced under the same names. The skeleton asset and animation blueprint stay. No code changed.
- Every bone in every frame is within 0.001 cm of Blender. `verify_armies.py` passed for all 113 sequences. The editor build, 17 character tests and 16 army tests passed.
- The skeleton asset keeps the former rest pose, up to 5 cm from the new one. Every action drives every bone, so it is not visible. Delete and re-import the skeleton if an action is ever retargeted from it.
- Screenshots show him standing, walking and fighting Dwarf Warriors in the sandbox.
- The chop lands at frame 15 of 33 instead of 22 to 24, so it reads closer to the moment the game deals damage.
- Frame time with seven Groups of Warriors on both sides, 1920 x 1080, 3,600 frames, two runs each: median 8.9 and 8.4 ms, against 8.5 and 8.7 ms with the former Orc. No measurable difference on this Mac.

Still open: the full test suite, which belongs to a release.

## Former and new compared

The pilot's technical report, 2027-01-01. Made by [`compare.py`](../../../compare.py) from the two final Blender files, with the same cameras and light. Each model stands in its own approved drawing pose. [All numbers](Comparison/numbers.json).

![Rows: drawing, former, new; columns: front, profile, rear, three-quarter](Comparison/views.png)

![Columns: drawing, former, new; rows: head, side of the head, weapon arm, waist, back, boots](Comparison/details.png)

More: [facets and wireframe](Comparison/facets.png) (thin lines at the spikes are an artifact of the wireframe), [walk and run](Comparison/actions_movement.png), [chop](Comparison/actions_combat.png), [idle, guard, hit and death](Comparison/actions_other.png), [in Unreal](Unreal/distances.png).

| | Former | New |
|---|---:|---:|
| Outline match: front / profile / rear | 80.1 / 82.1 / 79.5% | 92.2 / 95.1 / 92.1% |
| Landmarks within 4 cm | 21 of 34 | 32 of 34 |
| Widths and depths within 4 cm | 10 of 30 | 31 of 31 |
| Equipment checks passed | 7 of 37 | 38 of 38 |
| Color checks passed | 12 of 15 | 17 of 17 |
| Triangles, LOD0 to LOD3 | 2,984 / 1,322 / 674 / 300 | 5,434 / 2,980 / 1,390 / 596 |
| Vertices in Unreal | 7,135 / 3,214 / 1,538 / 728 | 13,314 / 8,157 / 4,084 / 1,774 |
| Mesh and weight defects | 0 | 0 |
| Bones, bones per vertex, materials | 21, 2, 1 | the same names, 2, 1 |
| Frames: Chop / Death, the others equal | 33 / 43 | 33 / 51 |
| Frame time, 7 Groups a side, two runs | 8.5 and 8.7 ms | 8.9 and 8.4 ms |

The counts differ because some checks do not apply to one of the models. The new Orc's two missed landmarks are the right elbow the owner accepted. Lower limits for its front and rear outline (92%) were the owner's choice because of the axe; the former Orc misses those too.

An agent without history compared both with the drawing. Verdict: replace the former, no blocker. It rated the new one better in silhouette, face, hands and axe, torso, clothing, boots, colors, facets, chop, hit and death, and equal in walk and run. What it found worse or still different:

| Point | Finding |
|---|---|
| The former Orc stands out more at 15 m | True. Its pale blade and bright green contrast with the ground. The new colors come from the drawing. |
| The blade is nearly black in Unreal | Changed afterwards, see [Blade](#blade). |
| The mouth is narrower, its inside grayish, and the buckle brownish | Small, open. |
| An opening at the right bracer | Not a gap. Checked in the [close views](Bend_Test/elbow.png) and by the mesh check. |
| Death sinks 7.7 cm into the floor | The loincloth, which has no bones. The body sinks at most 0.9 cm. |

**Recommendation:** keep the new Orc and the new workflow.

### Blade

![Full metal on the left, 30% metal on the right, in the test project](Unreal/blade.png)

The owner asked for a lighter blade on 2027-01-01. Full metal mirrors its surroundings, so a large flat blade took the color of the dark ground. The blade and its edge are now 30% metal with the same drawn colors. Lighter paint was tried too and left out, because it moves away from the drawing. The pauldron, studs, socket and pommel are still full metal.

Blender rebuilt the model through `build.py`, `animate.py` and `distance.py`. Points, faces, weights, colors, skeleton and every frame are identical to the approved model at all four levels; only the blade's metal value differs. The stage 6 gate is ready and the Unreal checks pass again. **The owner approved it on 2027-01-01.**

## Validation checks

This section and the baseline describe the current Orc, whose settings are in [review_current.json](review_current.json). [review.json](review.json) belongs to the rebuild and finds parts by name.

![Rows: drawing, unlit color, distance from the drawing, wireframe](Checks/sheet.png)

In the third row gray is shared, red is missing from the model and blue is extra. The color is darkest at 10 cm or more.

`review.py` compares the model with the drawing and the specification. Each check gives one of four answers: pass, fail, not applicable, or blocked when the settings do not say how to find something. A good result never cancels a bad one.

| Check | Provisional limit | Current Orc: pass / fail / not applicable / blocked |
|---|---|---:|
| Outline IoU, per view | at least 95% | 0 / 3 / 0 / 0 |
| Landmark positions | 4 cm, about 2% of height | 21 / 12 / 3 / 1 |
| Widths and depths | 4 cm | 10 / 20 / 0 / 1 |
| Equipment: present, position, visible size | 4 cm | 7 / 28 / 1 / 2 |
| Hue | 12 degrees | 12 / 3 / 3 / 0 |
| Parts that are not in the specification | none | 0 / 1 / 0 / 0 |

[Full report](Checks/report.json). The outline scores are 80.06% front, 82.06% profile and 79.50% rear. The baseline was 81.21%, 80.34% and 80.69%. The model is the same. Only the approved pose changed: the arm is raised in profile, and the axe leans 20° in front and rear.

The outline score is always measured at the real size and place. `iou_if_rescaled` in the report first matches the height and center, and is information only.

### Proof that the checks notice mistakes

`review_test.py` damages copies in memory and compares them with the untouched model. [Results](Checks/deliberate-mistakes.json), 2026-12-31:

| Damage | Lowest outline IoU | Caught by |
|---|---:|---|
| None | 100% | nothing failed, as it should |
| None, parts found by name | 100% | nothing failed, as it should |
| Shoulders 8 cm wider on each side | 91.6% | outline, shoulder width |
| 5% taller | 88.8% | outline, crown and chin height |
| Left hand 12 cm lower | 98.6% | fist position |
| Boots 40% longer | 97.5% | boot length, toe |
| Feet 8 cm forward | 97.7% | toe, heel |
| Pauldron 8 cm higher | 98.6% | pauldron position |
| Buckle missing | 99.4% | buckle |
| Front cloth painted blue | 100% | cloth hue |
| Unlisted blue part | 100% | unexpected parts |

Seven of the nine mistakes keep the outline above 95%, so the outline score alone would have accepted them.

### What the checks cannot tell

- Parts are found by bone and color, because the current mesh is joined. Four entries are blocked for that reason: outer shoulder, brow width without ears, axe edge and ears. A model built with `SourceArt/Armies/shapes.py` names its parts, and the checks can then find them by name.
- Equipment boxes cover only what is visible, so a neighbor that hides part of an item changes its size.
- An outline width follows the shape past the drawn window. When two parts touch, such as a fist and the skirt, it includes both. The centimeters are then too large. At the boot cuff height the current Orc shows bare leg, so that width describes the wrong part. Use the equipment sizes for those items.
- A thin strip of floor shadow beside the boots still counts as drawing.
- The face, facets and overall appeal still need a person to look.
- `follow.png` imitates the game camera in Blender. It is not an Unreal capture.
- The limits and the command for each stage are in [Quality gates](../../../Quality_Gates.md). The hue limit is still provisional. On 2026-12-31 the current Orc was not ready for the rough shape gate (37 open checks) or the finished model gate (71 open). Its mesh, weights, actions and triangle maximums pass.

### Outside tools reviewed

Read on 2026-12-31. Nothing was installed or copied.

| Tool | License | Finding |
|---|---|---|
| [blender-game-skills](https://github.com/majidmanzarpour/blender-game-skills) `world_gate.py` | MIT | Same fixed-camera method for the outline. No pose, landmark or equipment checks. |
| The same repository's `validate.py` | MIT | Mesh, weight and triangle checks before export. The quality gates check the same kinds of defect with our own code. |
| [blender-agent-skills](https://github.com/oh-ashen-one/blender-agent-skills/tree/main/concept-target-visual-gate) | MIT | Written method, no script. Its reviewer who did not build the model is worth using. |
| [blender-character](https://github.com/JCaraballo113/agent-skills/tree/main/skills/blender-character) | none found | Has an animation stretch check. Do not copy without a license. |

## Baseline

![Rows: drawing, unlit color, outline difference, wireframe](Baseline/sheet.png)

Rows from top: drawing, model color without lighting, outline difference, wireframe. In the third row gray is shared, red is only in the drawing and blue is only in the model.

| View | Intersection / union (px) | IoU | Minimum |
|---|---:|---:|---:|
| Front | 822,900 / 1,013,271 | 81.21% | 95% |
| Profile | 507,708 / 631,951 | 80.34% | 95% |
| Rear | 818,679 / 1,014,600 | 80.69% | 95% |

[Manifest](Baseline/manifest.json): camera positions, bones, clips, triangles, all 110 separate pieces, and SHA-256 of the master, drawing, FBX and Unreal files.

| | Current unit |
|---|---|
| Height | 202 cm at rest, the approved height |
| Triangles, LOD0 to LOD3 | 2,984 / 1,322 / 674 / 300. The standard infantry range for LOD0 is 6,000–10,000. |
| Skeleton | 21 bones, at most 2 influences per vertex, axe on `axe_r` under `hand_r` |
| Actions | Idle, Walk, Run, Guard, Chop, Hit, Death |
| Export | `scripts/export_armies.py`: bind pose, 30 fps, FBX unit scale, face smoothing, linear vertex colors |
| Game contract | `ASkirmishBattleOrc`: `Battle_Orc`, run speed 189 cm/s, attack `Chop` |

### Differences seen by eye

1. The model has a red collar with a tail at the back. The drawing has a bare neck and chest.
2. The drawing has a brown strap across the back. The model has none.
3. The axe handle is red instead of brown, and the blade is smaller.
4. Each bracer has two red bands and several spikes. The drawing has one wide red band at the elbow and a plain cuff with a single stud in profile.
5. The belt has side studs that are not drawn.
6. In profile the drawn head is taller and fuller at the brow and the back of the neck. The drawn boots are longer at both toe and heel.
7. The legs and boots stand further apart than drawn.
8. The skirt is a row of short points instead of broad overlapping panels, and the cloth stands away from the body in profile.

## How it was measured

- Scale is 202 cm over drawing rows 44 to 706, or 0.30514 cm per pixel, from the [height register](../../../../../docs/images/scale/README.md). It is never refitted per view.
- The floor is row 706. The midpoint between the boots is the shared horizontal origin: columns 446.5, 1038.5 and 1723.
- The master has no pose matching the drawing. The script starts from the rest pose and moves only the arms and axe, in memory. The targets in [review_current.json](review_current.json) were read off the drawing by hand. The axe grip was then moved 3.8 cm forward, because the first reading left the handle behind the drawn one. Legs, torso and head keep their rest pose, so part of the difference there may be stance.
- The mask keeps drawing pixels with any channel below 84%. In the last 20 rows a pixel must also be colored, which drops the gray floor shadow. A thin strip beside the boots remains. Pale highlights leave gaps of up to 226 pixels, about 0.1% of the outline.
- The three-quarter view has no drawing, so it has no score.

Run from the checkout root. Neither script saves the master. For another unit, pass its own master and `review.json`, with `Reference/spec.json` beside it. The Baseline folder is a record, so write new results elsewhere.

```sh
unit=SourceArt/Armies/Orcs_and_Goblins/Battle_Orc
/Applications/Blender.app/Contents/MacOS/Blender -b $unit/Rebuild/Original.blend --python-exit-code 1 -P SourceArt/Armies/review.py -- $unit/Rebuild/review_current.json /tmp/orc-review
/Applications/Blender.app/Contents/MacOS/Blender -b --python-exit-code 1 -P SourceArt/Armies/review_test.py -- $unit/Rebuild/Original.blend $unit/Rebuild/review_current.json
```

Blender 5.3.1 ran the review twice on 2026-12-31 and every output file was identical. The existing `verify_orc.py` passed on a temporary copy and reproduced the checked-in measurements exactly. Unreal was not opened.

The specification comes from a second script, which needs no model:

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/reference.py -- $unit/Rebuild/review.json $unit/Rebuild/reference.json $unit/Rebuild/Reference
```
