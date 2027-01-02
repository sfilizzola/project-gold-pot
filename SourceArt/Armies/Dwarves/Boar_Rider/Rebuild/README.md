# Boar Rider rebuild from a Meshy model

## Status
Stage: 7, in Unreal
Waiting on you: play it and approve it in game
Last approved: full motion, 2027-01-02
Skipped gates: drawing, rough shape and finished model checks; the owner supplied the model and asked to start after modeling

**Exception to the art standard.** The standard forbids generated meshes. The owner made this model with Meshy and asked on 2027-01-02 to use it as a test of the workflow. This applies to this unit only.

On branch `art/boar-rider-01` this model is the one in the game. The former one is kept as `Original.blend` and stays on `dev` until the owner approves.

## Files

| File | What it is |
|---|---|
| `Boar_Rider_Meshy.blend` | The owner's model, unchanged |
| `split.py`, `build.py` | Cut it into boar, rider and hammer, close the cuts and the fists, add both rigs and weights. Write `Boar_Rider.blend` |
| `Boar_Rider.blend` | The rigged draft, LOD0 to LOD3, with all fourteen actions and a timeline of them in a row |
| `keys.py`, `keys.json` | The key poses |
| `bend.json` | The bend test poses |
| `move.py` | Moves between the key poses, bakes both rigs, plays the actions back and measures every frame |
| [`Previews/Motion.mp4`](Previews/Motion.mp4) | All seven actions, side and game camera |
| `detail.py`, `detail.json` | Makes LOD1 to LOD3, plays every action on every level |
| `promote.py` | Writes the draft over `../Boar_Rider.blend`, naming the material as the former master's |
| `Original.blend` | The former master |
| `pose.py` | Poses both rigs, measures hooves, reach and hammer contacts, draws the sheets |

From `Dwarves/Boar_Rider`, with `$blender` as in the [toolkit](../../../Toolkit.md):

```sh
$blender -b Rebuild/Boar_Rider_Meshy.blend --python-exit-code 1 -P Rebuild/build.py
python3 Rebuild/keys.py
$blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/pose.py -- Rebuild/keys.json /tmp/Boar_Rider/keys
$blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/pose.py -- Rebuild/bend.json /tmp/Boar_Rider/bend
$blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/move.py -- /tmp/Boar_Rider/motion --save
$blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/detail.py -- /tmp/Boar_Rider/lod --save
$blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/promote.py
```

The shared `bend.py`, `motion.py`, `animate.py` and `distance.py` handle one figure, not a rider on a mount, so this unit has its own scripts.

## Key poses

| Action | Key poses (frame at 30 fps) |
|---|---|
| Idle | breath out 1, breath in 31 |
| Walk | left hind lands 1, left fore 9, right hind 17, right fore 25 |
| Run | hinds land 3, stretched out 9, fores carry 14, gathered in the air 19 |
| Guard | ready 1 |
| Chop | windup 11, hit 16, follow-through 20, recovery 27 |
| Hit | thrown back 5, settling 11 |
| Death | struck 6, front collapses 17, on its side 31 |

References: [mounted rider and boar](../../../Research/Mount.md).

## Record

| Review item | Record |
|---|---|
| Faction, role, owner and version | Dwarves, heavy mounted melee, first rebuild |
| Changes to the supplied model | Cut into three meshes; open hands closed into fists; soles leveled. Shape otherwise as supplied |
| Differences from the drawing | Hammer about 126 cm long, about 77 cm in the drawing (estimate). No rein: the left fist rests on the neck strap |
| Height, facing and grip axes | 221 cm, faces −Y, hammer in `hand_r` |
| Skeleton family and bind compatibility | `Boar` 19 bones and `Rider` 21 bones, same names as the current unit. Joints moved to fit this body, so old clips do not fit |
| Material, color channels and UVs | Meshy's packed 2048 texture and its UVs, in a textured material of the unit's own, as `dev` now allows for Meshy units. `Color` is there because the exporter asks for it, and is not read |
| Triangles | LOD0 7,252, LOD1 4,216, LOD2 2,026, LOD3 1,010. The close level is the shape as supplied |
| Bend test, 2027-01-02 | Passed by the agent: [body and hammer](Previews/Bend.png), [legs](Previews/Stride.png), [seat](Previews/Seat.png). No hammer contact in any pose |
| Mesh check, 2027-01-02 | `validate.py`: 0 warnings, 0 failures. No open edges |
| Key pose numbers, 2027-01-02 | Hammer touches neither body in any of the 20 poses. Carrying hooves within 0.3 cm of the floor |
| Separate review of the key poses, 2027-01-02 | Found ten faults. Changed: last death pose now rests on the ground, windup visible from the game camera, gallop leans with the hammer trailing, struck pose no longer copies the hit or cuts the beard, hammer drops in the collapse, higher gallop flight, larger breath. Gallop poses were paired again with matching reference frames. The changes were checked by the builder, not by a second reviewer |
| Separate review in Unreal, 2027-01-02 | Seen on the earlier per-face-color import. Jagged and broken emblems: the texture replaced those colors. Left for the owner: hooves slide at riding speed (Riders move at 12.5 m/s, the gallop plays at most 7.6 m/s; the former unit had the same setting), the unit reads darker and smoother than its flat-faceted army, and the hammer blow lands low on the boar's right. Game-wide: Hit, Death and Walk are not played, and an attack moves only the rider's upper body |
| Known differences | The boar's short legs stay fairly straight when it lies dead. Its head lifts a little off the floor as it rolls. Nothing mounted was found to compare idle and guard with |
| Actions | Idle 61, Walk 33, Run 21, Guard 61, Chop 33, Hit 19, Death 43 frames at 30 fps, each as `A_Boar_…` and `A_Rider_…` |
| Timing and speed | Walk 45 cm/s, Run 190 cm/s (the game's `RunClipSpeed` for the unit is 189). Chop: windup 11, hit 16, follow-through 20 |
| Changes since the approved key poses | Front legs slide forward in the collapse instead of folding through the cloth; the left hand flies further out in the hit; the fall has a buckling pose and a bounce, and legs fold where the floor is; gallop hooves tip onto their toes earlier and the right fore lands 6 cm further back; Run keys 2 and 20 moved to 3 and 19; chop steps one hoof at a time; the guard breathes more; hammer in-betweens (`BREAKS` in `keys.py`) |
| Motion checks, 2027-01-02 | Every frame played back: no hammer contact, planted hooves slide under 0.2 cm a frame, loops close exactly. No joint turns more than 45° in a frame except the arm as the pair hits the ground (69°) |
| Separate review of the motion, 2027-01-02 | Found the fall lifting and clipping, a jolt in the gallop, floating hooves in the chop, a still guard and the left hand in the shoulder plate. All changed; the changes were checked by the builder, not by a second reviewer |
| Distance versions, 2027-01-02 | Passed by the agent: [levels](Previews/Levels.png), switches to [LOD1](Previews/Switch_1.png), [LOD2](Previews/Switch_2.png), [LOD3](Previews/Switch_3.png), [every action on every level](detail.json). Hooves at most 1.8 cm under the floor. No hammer contact on LOD0. In the fall and chop the hammer touches the rider on the simpler levels, by 0.9 cm at most |
| Unreal, 2027-01-02 | Imported with four levels, 40 bones, seven clips and its own textured material `M_Boar_Rider`. `verify_armies.py` passes, and the 18 `SkirmishSandbox.Characters` tests pass. Bone positions in Unreal match Blender in the four frames sampled (Idle, Run, Chop, Death). Seen in game sessions standing, walking and fighting |
| Chop layered over each gait, 2027-01-02 | As the game blends it: no new hammer contact over Idle, Walk, Run or Guard |
