# High Archer · Elven Commander

## Status
Stage: 7, in Unreal (awaiting approval)
Waiting on you: play check in Unreal
Last approved: full motion (all animations), 2026-12-29
Skipped gates: none

## Motion 02 · 2026-12-29

[Blender master](High_Archer.blend) · [Full sequence](Previews/High_Archer_Motion.mp4) · [Slow-motion shot](Previews/High_Archer_Shot.mp4) · [Motion measurements](High_Archer.motion.json) · [Shared timeline and checks](../Archery.md)

The file opens at frame 62 in the Motion scene. Press Space for the [walk and run](../Previews/Elves_Gait.mp4). Jump to 245 for the two attacks. The right hand takes an arrow from the quiver at 257 and 336. Pause at 301 or 380 and step forward one frame for release. Select the Silhouette scene for the original comparison cameras and static pose below.

![High Archer at full draw](Previews/High_Archer_Anchor.png)

[Neutral](Previews/High_Archer_Neutral.png) · [Ready](Previews/High_Archer_Ready.png) · [Walk](Previews/High_Archer_Step.png) · [Run](Previews/High_Archer_Sprint.png) · [Pickup](Previews/High_Archer_Pickup.png) · [Nock](Previews/High_Archer_Nock.png) · [Release](Previews/High_Archer_Release.png) · [Follow-through](Previews/High_Archer_FollowThrough.png) · [Fall](Previews/High_Archer_Fall.png)

The rig uses 31 bones and 10 actions. Measured plant speeds are 138.58 cm/s walking and 319.8 cm/s running. The Blender verifier passed all 485 frames across all four distance levels. The owner approved the model and all Motion 02 actions on 2026-12-29. Imported into `Content/Characters/Armies/Elves/High_Archer` with `ABP_High_Archer`, `SM_ElfArrow` and `ASkirmishHighArcher` (Elf Commander). Unreal `verify_armies.py` passed; owner play check in Unreal is awaiting approval.

| Level | Body | Bow | String | Arrow | Total |
|---|---:|---:|---:|---:|---:|
| LOD0 | 11,810 | 1,468 | 40 | 136 | 13,454 |
| LOD1 | 6,044 | 660 | 40 | 68 | 6,812 |
| LOD2 | 2,634 | 214 | 40 | 38 | 2,926 |
| LOD3 | 1,124 | 144 | 40 | 22 | 1,330 |

[Distance versions at full draw and game sizes](Previews/High_Archer_Distance.png)

## Static study

The owner gave draft 03 initial visual approval on 2026-12-28. Use this version as the baseline for the face, silhouette, proportions and colors during cleanup. Final scale and production readiness remain open. The [drawing](../../../../docs/images/units/elves/turnarounds/high-archer.md) is approved. The [Blender master](High_Archer.blend) includes both drawings as packed images.

The close-ups show the approved drawing on the left and the model on the right. In Blender, use camera view at frame 121 for the face from the front and 151 for the right profile. The revised jaw, nose, eyelids, ears, hairline and crown use the same geometry in both views.

![Front close-up comparison](Previews/High_Archer_Compare_Front.png)

![Profile close-up comparison](Previews/High_Archer_Compare_Profile.png)

![Front, right profile and back](Previews/High_Archer_Turnaround.png)

[Scale beside the Dwarven Warrior](Previews/High_Archer_Formation.png) · [Follow camera](Previews/High_Archer_Follow.png) · [Static review reel](Previews/High_Archer_Review.mp4) · [Measurements](High_Archer.checks.json)

In Blender, enter camera view and scrub to frame 1 for the portrait, 31 for the front, 61 for the right profile or 91 for the back. The right hand holds the loose arrow nearer the body so the bow remains visible in profile. The quiver carries five arrows. The bow and loose arrow have separate collections.

Blender 5.3.1 measured 193 cm from the floor to the crown tip, retaining the first draft's provisional scale. The model faces −Y. All 260 mesh objects use corner colors. The static check found no nonmanifold edges, degenerate triangles or intersections between the cape and either handheld item. The string touches both limbs of the bow.

The detailed study has 13,098 triangles including equipment. The static scene keeps the original trim, hair and grip pose. Compare the Motion scene with the approved views above during review.
