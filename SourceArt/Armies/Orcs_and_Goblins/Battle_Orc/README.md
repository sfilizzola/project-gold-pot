# Battle Orc · Orcs and Goblins

## Status
Stage: 7, in Unreal, approved. In the game on `art/army-v2`, not yet in `dev`
Waiting on you: merge into `dev`
Last approved: in the game with the lighter blade, 2027-01-01
Skipped gates: none

[Blender master](Battle_Orc.blend) · [Film of all actions](Rebuild/Motion/Battle_Orc.mp4) · [Record of the rebuild](Rebuild/README.md) · [Former and new compared](Rebuild/README.md#former-and-new-compared)

![Drawing, former and new](Rebuild/Comparison/views.png)

| Item | Value |
|---|---|
| Role | Orc Warriors, `ASkirmishBattleOrc` |
| Drawing | [battle-orc-01](../../../../docs/images/units/orcs-goblins/turnarounds/battle-orc-01.png) |
| Height | 202 cm |
| Skeleton | 21 bones, axe on `axe_r` under `hand_r`, empty left fist |
| Triangles, LOD0 to LOD3 | 5,434 / 2,980 / 1,390 / 596 |
| Actions at 30 fps | Idle 61, Walk 33 (100 cm/s), Run 21 (189 cm/s), Guard 61, Chop 33 (hit at 15), Hit 19, Death 51 |

In Blender, press Space to play the timeline. Markers show where each action starts.

To change him, edit the files in `Rebuild/`, run `build.py`, then `animate.py` and `distance.py` with `--save`, copy `Rebuild/Battle_Orc.blend` over the master, and export and import as in [Rebuilding the library](../../README.md#rebuilding-the-library).

The former Orc is [Rebuild/Original.blend](Rebuild/Original.blend). Its previews, measurements and verifier are in git before this change.
