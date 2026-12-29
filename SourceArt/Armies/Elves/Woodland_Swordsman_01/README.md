# Woodland Swordsman 01 · Elven Warriors

## Status
Stage: 7, in Unreal (awaiting approval)
Waiting on you: play check in Unreal
Last approved: full motion (all animations), 2026-12-29
Skipped gates: none

**Draft 01 · 2026-12-29 · Owner approved the silhouette, proportions, colors and all Motion 02 actions.** The [Blender master](Woodland_Swordsman_01.blend) contains the approved [01 turnaround](../../../../docs/images/units/elves/turnarounds/woodland-swordsman-01.png). This is the [loose chestnut hair variant](../../../../docs/images/units/elves/turnarounds/woodland-swordsmen.md) with a tall gold crest and a sword in his right hand.

![Front, right profile and rear](Previews/Woodland_Swordsman_01_Turnaround.png)

[Turntable](Previews/Woodland_Swordsman_01_Review.mp4) · [Portrait](Previews/Woodland_Swordsman_01_Portrait.png) · [Formation with High Archer](Previews/Woodland_Swordsman_01_Formation.png) · [Follow camera](Previews/Woodland_Swordsman_01_Follow.png) · [Plain shading](Previews/Woodland_Swordsman_01_Clay.png)

## Review against the drawing

The drawing appears on the left of each pair. The three body views share a sole line and scale. The front sets the widths and arm spread. The right profile sets the depth of the brow, ears, hair and sword point. The back sets the outline of the hair and the longer central skirt leaf. The sword guard appears broad in both drawings. Its orientation in the model splits the difference to keep both quillons visible as the camera turns.

| View | Pair | Half-opacity overlay |
|---|---|---|
| Front | [Compare](Previews/Woodland_Swordsman_01_Compare_Front.png) | [Overlay](Previews/Woodland_Swordsman_01_Overlay_Front.png) |
| Right profile | [Compare](Previews/Woodland_Swordsman_01_Compare_Profile.png) | [Overlay](Previews/Woodland_Swordsman_01_Overlay_Profile.png) |
| Rear | [Compare](Previews/Woodland_Swordsman_01_Compare_Back.png) | [Overlay](Previews/Woodland_Swordsman_01_Overlay_Back.png) |

![Face from the front](Previews/Woodland_Swordsman_01_Compare_Face_Front.png)
![Face in profile](Previews/Woodland_Swordsman_01_Compare_Face_Profile.png)

[Three-quarter face](Previews/Woodland_Swordsman_01_ThreeQuarter.png) · [Hair and crest](Previews/Woodland_Swordsman_01_Hair.png) · [Grip comparison](Previews/Woodland_Swordsman_01_Compare_Grip.png) · [Free hand](Previews/Woodland_Swordsman_01_Hand.png)

The approved model retains the broader cheek guards, the depth of the shoulder leaves and the squarer boot toes. The overlapping plates have more visible edges in profile than the painting. The formation uses three copies of this draft beside the High Archer for scale.

## Motion 02 · approved 2026-12-29

Open scene 01 at frame 266 for the strike. Jump to frame 1 and play through 410 at 30 fps. The [motion reel](Previews/Woodland_Swordsman_01_Motion.mp4) cuts between views. The master keeps a fixed review camera. Each NLA strip references a separate action. The reel cuts directly between actions, so judge the loops inside their strips.

| Start | Action | Review |
|---:|---|---|
| 1 | Idle | Compare the low sword with [guard](Previews/Woodland_Swordsman_01_Stance.png). |
| 61 | Walk | Two 32-frame cycles at 133.9 cm/s. |
| 125 | Run | Three 20-frame cycles at 309 cm/s. Both feet clear the floor at 134 and 144 in the first cycle. [Compare strides](Previews/Woodland_Swordsman_01_Stride.png). |
| 185 | Guard | Lowered pelvis and raised blade. [Profile](Previews/Woodland_Swordsman_01_Guard_Profile.png). |
| 245 | Attack | Windup 256, strike 266, follow-through 270, recovery 278. The second strike lands at 309. Use action frame 22 for timing. |
| 331 | Hit | Recoil and settle back to idle. |
| 352 | Death | The unit falls forward and holds the sword. [Check all four levels](Previews/Woodland_Swordsman_01_Fall.png). |

![Windup, strike and follow-through](Previews/Woodland_Swordsman_01_Strike.png)

The 23-bone Elven Sword 01 rig adapts the archers’ gait to this body and carries a separate sword on `hand_r → sword_r`. It uses a dedicated bind pose. Select the armature and choose Rest Position to inspect it. Return to Pose Position for playback. The root stays at the origin. Both movements travel toward −Y when the actor advances at the listed speeds.

The fitted model aligns the handle with the blade, wraps the four fingers around the grip and closes the thumb over the handle. The cuff and wrist share the forearm movement. The [grip](Previews/Woodland_Swordsman_01_Grip.png) and [guard versus impact](Previews/Woodland_Swordsman_01_Handling.png) show the connection.

Walk uses a low carry and run raises the blade with the elbow bent. Comparing keyed channels against Motion 01 found changes only in the right upper arm, forearm, hand and sword in both loops. The [front view](Previews/Woodland_Swordsman_01_Attack_Front.png) shows the shoulder leading the diagonal cut and the off hand coming back. The [slow replay](Previews/Woodland_Swordsman_01_Attack.mp4) shows the same action from two angles at 12 fps. Visual references included [game locomotion poses](https://www.fab.com/listings/796e0265-213d-4124-95a7-ff7420c2626e), [sword running poses](https://www.gameassetdeals.com/asset/305446/sword-running-animation) and [attack timing](https://www.slynyrd.com/blog/2018/9/8/pixelblog-9-melee-attacks).

The wrist geometry adds 40 triangles. Body and sword share the study’s corner-color material. Each level keeps separate closed shells within two triangulated meshes. Toggle one LOD collection at a time in the Outliner, including its render visibility.

| Level | Body | Sword | Total |
|---|---:|---:|---:|
| LOD0 | 9,342 | 610 | 9,952 |
| LOD1 | 2,746 | 208 | 2,954 |
| LOD2 | 1,278 | 90 | 1,368 |
| LOD3 | 538 | 42 | 580 |

[Same pose and scale](Previews/Woodland_Swordsman_01_Distance.png) · [Illustrative screen sizes](Previews/Woodland_Swordsman_01_Scale.png) · [Motion measurements](Woodland_Swordsman_01.motion.json)

Blender checked 410 frames per level. Blade clearance stays above 5.73 cm. The wrist connects to the palm and bracer throughout. Only the gripping hand contacts the hilt. The check rejects any wrist, clothing or body contact with the sword and any hand contact with the blade. Overlapping armor shells remain possible. The far model omits individual fingers and facial detail.

Imported into `Content/Characters/Armies/Elves/Woodland_Swordsman_01` with `ABP_Woodland_Swordsman_01` and wired for Elf Warriors (`ASkirmishWoodlandSwordsman`). Unreal `verify_armies.py` passed; owner play check in Unreal (foot contact, strike timing, distance switching, scale beside other armies) is awaiting approval.

## Approved study · scene 02

Scene 02 preserves all 178 editable parts in the approved pose. In camera view, scrub the marked timeline at 30 fps. The five-second preview moves a separate camera around the figure at 24 fps.

| Frame | Camera |
|---:|---|
| 1 | Portrait |
| 31, 61, 91 | Front, profile, back |
| 121, 151 | Front and profile face |
| 181, 211, 241 | Hair, sword grip, empty hand |
| 271 | Follow view |

The drawing has no absolute dimensions. The provisional scale uses 0.242 cm per pixel on the source sheet. The model faces −Y with Z up and its origin between the soles. Heights above ground are in centimeters.

| Landmark | Height |
|---|---:|
| Crest | 184.56 |
| Head mesh under the crest | 174.24 |
| Eyes | 161.90 |
| Chin | 150.77 |
| Belt | 110.72 |
| Right palm center | 86.28 |
| Knee guard center | 48.16 |
| Blade tip | 2.88 |

The pauldrons span 63.89 cm. The 178 editable mesh pieces use one material with corner colors and metallic alpha. The separate sword collection contributes 610 of 9,912 triangles at the close level. The standard infantry ceiling is 10,000.

## Checks and next review

Blender 5.3.1 reopened the master and reproduced the [measurements](Woodland_Swordsman_01.checks.json). All pieces connect through mesh contacts. Each shell passed the edge, loose vertex, triangle area and color checks. The sword touches the right palm, thumb and all four fingers. These checks allow overlaps between armor shells. These measurements refer to scene 02. Use the separate motion report for scene 01.

Run both verifiers from the project root.

```sh
unit=SourceArt/Armies/Elves/Woodland_Swordsman_01
/Applications/Blender.app/Contents/MacOS/Blender -b "$unit/Woodland_Swordsman_01.blend" --python-exit-code 1 -P "$unit/verify.py"
/Applications/Blender.app/Contents/MacOS/Blender -b "$unit/Woodland_Swordsman_01.blend" --python-exit-code 1 -P "$unit/verify_motion.py"
```
