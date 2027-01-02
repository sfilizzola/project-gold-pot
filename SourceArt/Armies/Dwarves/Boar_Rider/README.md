# Dwarven Boar Rider

[Built from the owner's Meshy model](Rebuild/README.md), which holds the status, the record and the build steps.

[Blender master](Boar_Rider.blend) · [Motion reel](Previews/Boar_Rider.mp4) · [Portrait](Previews/Boar_Rider.png) · [Hammer side](Previews/Boar_Rider_Hammer.png) · [Front](Previews/Boar_Rider_Front.png) · [Profile](Previews/Boar_Rider_Profile.png) · [Rear](Previews/Boar_Rider_Back.png)

## Rigs and moves

Two skeletons: `Boar` (19 bones) and `Rider` (21 bones), which follows the boar's `seat` bone. The hammer follows `axe_r`. Both face −Y in Blender, in centimeters. There is no rein: the left fist rests on the neck strap. The unit is painted by Meshy's texture, in a material of its own (`M_Boar_Rider`), like the Ent.

Seven pairs of actions at 30 fps, `A_Boar_<Move>` and `A_Rider_<Move>`. The master's timeline plays them in a row, with a marker at the start of each.

| Move | Frames | Notes |
|---|---:|---|
| Idle | 61 | |
| Walk | 33 | 45 cm/s |
| Run | 21 | 190 cm/s; the game moves the unit at 189 |
| Guard | 61 | |
| Chop | 33 | windup 11, hit 16, follow-through 20; the game plays it on the rider's upper body |
| Hit | 19 | not used by the game yet |
| Death | 43 | not used by the game yet; the rider stays on the boar |

## Geometry

| Level | Boar | Rider | Hammer | Total triangles |
|---|---:|---:|---:|---:|
| 0 | 3,078 | 3,950 | 224 | 7,252 |
| 1 | 1,612 | 2,380 | 224 | 4,216 |
| 2 | 762 | 1,126 | 138 | 2,026 |
| 3 | 380 | 562 | 68 | 1,010 |

[Levels](Rebuild/Previews/Levels.png) · [Checks of every move on every level](Rebuild/detail.json)
