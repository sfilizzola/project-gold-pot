# Skeleton Archer 03 · fractured skull and high scarf

## Status
Stage: 7, in Unreal, merged into `dev` without a play test
Waiting on you: nothing. Playing it needs an Undead army, which is not planned
Last approved: full motion, 2027-01-01, "for now", with the open points under Full motion. Baseline: commit `6c2de60`
Skipped gates: the 95% rear overlap, waived by the owner because the rear drawing does not mirror the front; the stage 7 play test, the owner asked on 2027-01-02 to merge it as it is

Built as a trial of the `blender-image-to-3d` skill, inside the [army art standard](../../Army_Art_Standard.md).

## In Unreal

Assets: `Content/Characters/Armies/Undead/Skeleton_Archer_03` (mesh with four levels, seven clips, `ABP_Skeleton_Archer_03`) and `Content/Weapons/Projectiles/SM_SkeletonArrow`. Class: `ASkirmishSkeletonArcher`, half height 88, radius 42, run 293 cm/s, arrow hidden and fired at Shoot frame 57, shown at 76. It stands behind the Elves in the editor lineup.

The game has no Undead army, so no match fields it. In a running game the console command `summon /Script/SkirmishSandbox.SkirmishSkeletonArcher` places one.

Checked: `scripts/verify_armies.py` (bones, detail levels, colors, clip lengths, moving poses), the `Characters.Field` tests, and a game screenshot with the unit temporarily swapped in as the Elf commander.

Not checked: foot locking on the moving actor, the arrow shot, transitions and the distance switch in play, and the editor lineup by eye. An offline Unreal capture drew Ranger 02 but not this model; the running game draws it. The reason was not found.

Changed at this stage: the draft moved from `Draft/` to this folder, and the hidden arrow bone is scaled to 0.001, since Unreal imports zero scale as an infinite value.

## Finished model

Master: `Skeleton_Archer_03.blend`, written by `build_model.py`; `render_model.py` makes the renders. `python3 review.py` (needs Pillow and numpy) rebuilds, scores and writes every sheet below.

8,900 triangles (budget 6,000–10,000), 175.0 cm, one material with a `Color` attribute, body, bow, string and arrow as separate meshes.

| View | IoU | Gate (95%) |
|---|---:|---|
| Front | 95.10% | pass, barely |
| Profile | 95.27% | pass, barely |
| Rear | 71.7% | waived |

Method: the skill's `world_gate.py` with its camera moved out for centimetre units, camera fixed to the drawing's pixel window. Front axis column 176.5, side 150, rear 243, ground row 754, 0.2384 cm/px. Masks: pixels more than 40 from white (sum of RGB), without the contact shadow under the soles.

Evidence: [overlays](Previews/overlays.png) · color [front](Previews/color_front.png), [profile](Previews/color_side.png), [rear](Previews/color_back.png) · [angled views](Previews/turnaround.png) · [formation](Previews/formation.png) · [follow view](Previews/follow.png)

| Detail | Drawing beside model | Differences |
|---|---|---|
| Face (must-match 1, 2) | [front](Previews/detail_head.png), [three-quarter](Previews/detail_angles.png) | Cheekbones and jaw line are simpler than drawn; the jaw line is a painted strip. Brows are lighter. |
| Scarf (3) | [front](Previews/detail_head.png) | Two wraps with straighter, harder folds and a less open collar. |
| Ribs, feet (4) | [chest](Previews/detail_chest.png), [feet](Previews/detail_feet.png) | Ribs are simple bars; gaps are narrower than drawn from behind. |
| Quiver, strap (5) | [quiver](Previews/detail_quiver.png), [rear](Previews/color_back.png) | Feathers overlap more than drawn. |
| Bracers, hands (6) | [arrow hand](Previews/detail_hand_arrow.png), [bow hand](Previews/detail_hand_bow.png) | Fewer studs visible on the bow arm; fingers are straight bars with rounded tips. |
| Weapons (7) | [two angles](Previews/detail_angles.png) | Bow grip wraps are plain bands. |

Also: parts are separate shells inside each mesh, and faint horizontal bands remain on the skull and limbs. Removing them fully drops the outline below 95%.

### Fixes after the first review, 2027-01-01

| Asked for | Drawing, before, after | Result |
|---|---|---|
| 1. Face | [head](Previews/fix_face_scarf.png) | Eye sockets are cut into the skull; cheekbones and jaw lines added. |
| 2. Scarf | [head](Previews/fix_face_scarf.png) | Rebuilt as two wraps of cloth. |
| 3. Fletching | [quiver](Previews/fix_quiver_arrows.png), [held arrow](Previews/fix_arrow_hand.png) | Flat vanes. |
| 4. Quiver | [quiver](Previews/fix_quiver_arrows.png) | One straight tube with a rim. |
| 5. Fingers | [bow hand](Previews/fix_bow_hand.png), [arrow hand](Previews/fix_arrow_hand.png) | Thicker with rounded tips; only slightly curled. |
| 6. Bands | [whole front](Previews/fix_front.png) | Reduced, still visible. |

## Rig and bend test

`rig.py` holds the skeleton and weights, called by `build_model.py`. `bend.py` poses, checks and renders; it saves no poses or actions. The 30 bones follow the [Elf archers](../../Elves/Archery.md), less their cloak, so their shot timing and the exporter's `arrow` handling apply.

Every part follows one bone. Only the spine, cloth, shoulder bar and bow blend, never more than two bones a vertex. The neutral pose is the approved held pose, not the arms-out detached one proposed at the drawing review: the arms already clear the body.

| Pose | Views | Result |
|---|---|---|
| Neutral | [sheet](Previews/bend_neutral.png) | matches the approved model; outline scores unchanged |
| Deep crouch | [sheet](Previews/bend_crouch.png) | knees and hips hold |
| Arms overhead | [sheet](Previews/bend_overhead.png) | shoulders hold |
| Twisted torso | [sheet](Previews/bend_twist.png) | spine blends without tearing |
| Full bow draw | [sheet](Previews/bend_draw.png) | string stays on the limb tips; bow, string and arrow cross no body part |

Measured values are in [bend.checks.json](bend.checks.json). The crossing check covers the bow, string and arrow against the body, not body parts against each other. In the crouch the lowest point is 0.55 cm under the floor.

Open points: the tops of the thigh bones show as flat ends beside the pelvis from angled views (as in the approved model); the fingers are one rigid piece per hand; the cloth follows one bone and will need care in the run.

## Key poses

Every animation this unit needs: idle, walk, run, guard, hit, death and the shot (draw, aim and release, in one `Shoot` action). `keys.py` follows Ranger 02. Research: [bow](../../Research/Bow.md), [movement](../../Research/Movement.md).

| Action | Key frames at 30 fps | Poses |
|---|---|---|
| Idle | 1, 31 | [side](Previews/keys_Idle_side.png), [game angle](Previews/keys_Idle_game.png) |
| Walk | 1, 9, 17, 25 | [side](Previews/keys_Walk_side.png), [game angle](Previews/keys_Walk_game.png) |
| Run | 1, 9, 11, 19 | [side](Previews/keys_Run_side.png), [game angle](Previews/keys_Run_game.png) |
| Guard | 1, 31 | [side](Previews/keys_Guard_side.png), [game angle](Previews/keys_Guard_game.png) |
| Hit | 1, 6, 13 | [side](Previews/keys_Hit_side.png), [game angle](Previews/keys_Hit_game.png) |
| Death | 8, 18, 28, 47 | [side](Previews/keys_Death_side.png), [game angle](Previews/keys_Death_game.png) |
| Shoot | ready 1, nock 36, anchor 50, hold 57, release 58, reach 65, ready 80 | [side](Previews/keys_Shoot_side.png), [game angle](Previews/keys_Shoot_game.png) |

Approved by the owner, 2027-01-01:
- The shot uses the [Elf archers' timing](../../Elves/Archery.md): 80 frames, release at 58, so Unreal's arrow frames apply unchanged.
- The right hand keeps an arrow, point down, outside the shot, as drawn.
- The movement is the Ranger's, with no separate undead manner.

Measured values at the key poses are in [keys.checks.json](keys.checks.json).

## Full motion

All seven actions are in the master as `A_Skeleton_Archer_03_<Action>` at 30 fps: Idle 61 frames, Walk 33, Run 21, Guard 61, Hit 22, Death 47, Shoot 80. Videos beside Ranger 02, side and game angle, real speed and 0.4×:

```sh
MOTION=<frames folder> python3 review.py
python3 videos.py <frames folder> <video folder>
```

| Check ([motion.checks.json](motion.checks.json)) | Result |
|---|---|
| Walk | 124 cm/s (Elves 130), no frame with both feet off the floor, planted slide under 0.25 cm a frame |
| Run | 293 cm/s (Elves 300), both feet off the floor at frames 10 and 20, planted slide under 0.02 cm a frame |
| Loops | first and last poses match; Death does not loop |
| Bow, string, arrow against the body | one crossing: the string through the drawing forearm at Shoot 33–35 |

Changed from the approved key poses: the hips drop a little where a leg could not reach the floor, and the arrow is hidden from Shoot 58 to 76, as the game hides it.

Open points: the fingers open as one piece; foot slide is measured, velocity across the loop seam is not; nothing is tried in Unreal.

## Distance versions

`lods.py` (run by `review.py`) collapses LOD0 into LOD1–3, keeping the sole points, and checks every action at every level. [Comparison](Previews/lods.png): three poses per level, then the same at 200, 100 and 50 px frame height. These sizes are a proposal; switching distances are chosen in Unreal.

| Level | Body | Bow | String | Arrow | Total | Range |
|---|---:|---:|---:|---:|---:|---|
| LOD0 | 7,648 | 746 | 308 | 198 | 8,900 | 6,000–10,000 |
| LOD1 | 2,200 | 240 | 80 | 80 | 2,600 | 2,000–3,000 |
| LOD2 | 900 | 120 | 48 | 40 | 1,108 | 800–1,400 |
| LOD3 | 400 | 110 | 40 | 24 | 574 | 300–600 |

At every level ([lods.checks.json](lods.checks.json)): walk support and run airtime as at LOD0, planted slide under 0.25 cm a frame, lowest point within 0.1 cm under the floor, and the only crossing is the accepted one at Shoot 33–35 or 34–35.

Seen up close: the mint eyes are gone from LOD2; LOD3 has gaps in the limbs and loose bow tips. Mesh watertightness was not checked.

## References

| File in `ref/` | Source sheet in `docs/images/units/undead/turnarounds/` | Guides |
|---|---|---|
| `turn_front/side/back.png` | `skeleton-archer-03.png` | Proportions, held pose, overlays |
| `det_front/side/back.png` | `skeleton-archer-03-detached.png` | Body with arms out, open hands, bow and arrow shapes |
| `head_sheet.png` | `skeleton-archer-03-head.png` | Skull, crack, eyes, teeth, scarf |

[The roster drawing](../../../../docs/images/units/undead/skeleton-archer.png) shows variant 01 (no crack, looser cowl). Use it only for the faceted style.

## Measurements

Height 175 cm to the top of the skull ([height register](../../../../docs/images/scale/README.md)). On `turn_front.png` the skull top is at y 20 and the soles at y 754 (4.19 px/cm). Landmarks other than those two are read by eye, about ±1 cm.

| Landmark | y px | Height cm |
|---|---:|---:|
| Eye line | 90 | 158 |
| Chin | 148 | 145 |
| Shoulder joints | 205 | 131 |
| Bow grip (left hand) | 292 | 110 |
| Pelvis crest | 318 | 104 |
| Arrow grip (right hand) | 425 | 79 |
| Knees | 525 | 55 |
| Ankles | 690 | 15 |

## Must-match features

1. Forked crack from the crown down to the brow above the right eye.
2. Narrow glowing mint eyes under a heavy angled brow, and one missing front tooth.
3. Close-wrapped, two-fold dark teal scarf with a point at the front. No hood.
4. Open ribcage, bare spine and pelvis, thin limbs with knobbed joints, large bare feet.
5. Brown quiver on the back rising over the right shoulder, four pale-fletched arrows, diagonal chest strap.
6. Studded brown bracer on each forearm, ragged teal cloth behind the hips.
7. Tall dark recurve bow with one string in the left hand, one loose arrow point down in the right.

## Where the views disagree, and the proposed answer

| Disagreement | Proposal |
|---|---|
| The bow shows its full curve in both the front and the side view. | Resolved in the rough shape: one flat bow held at about 45°, deeper than drawn on the detached sheet, matches both. |
| The crack ends high at the back in one head view and lower, near ear height, in others. | Follow the back view: it runs down to the left rear. |
| The missing tooth shows from the front but not in the view from below. | Keep the gap. |
| The turnaround holds the gear with arms down; the detached sheet has arms out. | Model and bind from the detached pose; pose to the turnaround for overlays. |

## Simplifications

Flat facets and solid vertex colors only. Rivets as small raised shapes. Crack as a thin inset strip. Feathers as flat vanes. Fingers in sections, no bone surface texture.

## Decided by the art standard, not by the skill's defaults

Centimeters (scale 0.01), one shared material with a face-corner `Color` attribute, four distance levels, standard infantry budget (6,000–10,000 triangles up close). The skill's texture baking and GLB export do not apply.
