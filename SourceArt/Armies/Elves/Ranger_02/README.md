# Ranger 02 · Elven Archers

## Status
Stage: 7, in Unreal (awaiting approval)
Waiting on you: play check in Unreal
Last approved: full motion (all animations), 2026-12-29
Skipped gates: none

## Motion 02 · 2026-12-29

[Blender master](Ranger_02.blend) · [Full sequence](Previews/Ranger_02_Motion.mp4) · [Slow-motion shot](Previews/Ranger_02_Shot.mp4) · [Motion measurements](Ranger_02.motion.json) · [Shared timeline and checks](../Archery.md)

The file opens at frame 62 in the Motion scene. Press Space for the [walk and run](../Previews/Elves_Gait.mp4). Jump to 245 for the two attacks. The right hand takes an arrow from the quiver at 257 and 336. Pause at 301 or 380 and step forward one frame for release. Select the Silhouette scene for the original comparison cameras and static pose below.

![Ranger 02 at full draw](Previews/Ranger_02_Anchor.png)

[Neutral](Previews/Ranger_02_Neutral.png) · [Ready](Previews/Ranger_02_Ready.png) · [Walk](Previews/Ranger_02_Step.png) · [Run](Previews/Ranger_02_Sprint.png) · [Pickup](Previews/Ranger_02_Pickup.png) · [Nock](Previews/Ranger_02_Nock.png) · [Release](Previews/Ranger_02_Release.png) · [Follow-through](Previews/Ranger_02_FollowThrough.png) · [Fall](Previews/Ranger_02_Fall.png)

The rig uses 31 bones and 10 actions. Measured plant speeds are 130 cm/s walking and 300 cm/s running. The Blender verifier passed all 485 frames across all four distance levels. The owner approved the model and all Motion 02 actions on 2026-12-29. Imported into `Content/Characters/Armies/Elves/Ranger_02` with `ABP_Ranger_02`, `SM_ElfArrow` (`Content/Weapons/Projectiles`) and `ASkirmishElfRanger` (Archers, Marksmen, Pathfinders). Unreal `verify_armies.py` passed; owner play check in Unreal is awaiting approval.

| Level | Body | Bow | String | Arrow | Total |
|---|---:|---:|---:|---:|---:|
| LOD0 | 7,832 | 1,080 | 40 | 162 | 9,114 |
| LOD1 | 2,310 | 210 | 40 | 64 | 2,624 |
| LOD2 | 930 | 130 | 40 | 42 | 1,142 |
| LOD3 | 406 | 74 | 40 | 26 | 546 |

[Distance versions at full draw and game sizes](Previews/Ranger_02_Distance.png)

## Static study

Draft 01, 2026-12-28. The [drawing](../../../../docs/images/units/elves/turnarounds/ranger-02.png) is approved and packed in [Ranger_02.blend](Ranger_02.blend). Sam requested rigging on 2026-12-28. This draft is the baseline for that work. This is the raised hood and copper braid variant from the [Rangers sheet](../../../../docs/images/units/elves/turnarounds/rangers.md).

![Front, right profile and rear](Previews/Ranger_02_Turnaround.png)

[Formation beside the High Archer](Previews/Ranger_02_Formation.png) · [Follow view](Previews/Ranger_02_Follow.png) · [Five-second orbit at 24 fps](Previews/Ranger_02_Review.mp4) · [Measurements](Ranger_02.checks.json)

## Drawing comparison

Each pair places the drawing on the left. The soles share a ground line. Front width follows the belt, clasp and boots. The profile sets the hood, face and arm depth. The rear sets the quiver angle over the right shoulder and the cloak folds. Three copies of this draft appear with the High Archer for scale.

| View | Comparison | Half-opacity overlay |
|---|---|---|
| Front | [Pair](Previews/Ranger_02_Compare_Front.png) | [Front](Previews/Ranger_02_Overlay_Front.png) |
| Right profile | [Pair](Previews/Ranger_02_Compare_Profile.png) | [Profile](Previews/Ranger_02_Overlay_Profile.png) |
| Rear | [Pair](Previews/Ranger_02_Compare_Back.png) | [Rear](Previews/Ranger_02_Overlay_Back.png) |

![Face from the front](Previews/Ranger_02_Compare_Face_Front.png)

![Face in profile](Previews/Ranger_02_Compare_Face_Profile.png)

[Three-quarter face](Previews/Ranger_02_ThreeQuarter.png) · [Braid](Previews/Ranger_02_Compare_Braid.png) · [Bow grip](Previews/Ranger_02_Compare_Grip.png) · [Arrow hand](Previews/Ranger_02_Arrow.png) · [Plain shading](Previews/Ranger_02_Clay.png)

The front drawing places the arrow hand slightly higher than the profile does. The model uses the front height. The shaft overlaps the thigh in projection only. The profile shows more ear and a sharper cheek than the drawing. The cloak tip falls between the front and rear reference heights. Review those differences before locking the proportions.

## Blender review

Enter camera view and scrub the marked 30 fps timeline. Frame 1 shows the portrait. Frames 31, 61 and 91 show the three body views. Frames 121 and 151 show the face. Frames 181, 211 and 241 show the braid, bow grip and arrow hand. Frame 271 shows the follow view. The orbit moves the camera around the static pose.

One Blender unit equals one centimeter, with Z up and forward along −Y. The origin sits between the soles. The drawing gives no physical dimensions. Provisional height is 174.57 cm to the hood and 169.28 cm to the top of the underlying face mesh. The fitted bodice spans 30.36 cm at the shoulders. The mantle spans 57.96 cm. Eyes, chin, belt and knee seams sit 157.44, 146.74, 109.14 and 59.34 cm above the floor.

The left hand holds the vertical bow. The right holds a vertical arrow with the point down. Both have separate collections. The quiver carries four spare arrows. The model uses one material with pigment in RGB and metallic in alpha on the face-corner Color attribute. No texture UVs are required.

Run the static verifier from the project root to refresh the measurements.

```sh
unit=SourceArt/Armies/Elves/Ranger_02
/Applications/Blender.app/Contents/MacOS/Blender -b "$unit/Ranger_02.blend" --python-exit-code 1 -P "$unit/verify.py"
```

Blender 5.3.1 counted 8,882 triangles with gear across 146 mesh objects. The standard infantry close range is 6,000–10,000. The verifier found no loose vertices, nonmanifold edges, degenerate triangles or disconnected objects. Both grips touch their palm, thumb and four fingers. The string touches only the bow. Neither handheld item intersects the wrists, cape or legs in this pose.

Layered shells overlap at attachments. The static study retains the original grip pose. Use the Motion scene for animation and the [production guide](../../Army_Art_Standard.md) for subsequent reviews.
