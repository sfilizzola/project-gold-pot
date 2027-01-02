# Ent from a Meshy model

## Status
Stage: 7, in Unreal, **approved** 2027-01-02
Waiting on you: nothing
Last approved: the character in the game, 2027-01-02. The owner also accepted his arms brushing his own leaves
Skipped gates: drawing and rough shape; the owner supplied the finished model and asked to do the remaining steps

**Exception to the art standard.** The standard forbids generated meshes. The owner supplied this Meshy model as approved on 2027-01-02. This applies to this unit only.

The owner allowed a third worktree for this unit on 2027-01-02, as an exception to the limit of two.

## Files

| File | What it is |
|---|---|
| `Ent_Meshy.blend` | The owner's model, unchanged |
| `build.py` | Scales it to 400 cm, adds the skeleton, weights and `Color`. Writes `Ent.blend` |
| `Ent.blend` | The master: four distance levels and the seven actions in a row on the timeline |
| `lods.py`, `distance.json` | Makes LOD1 to LOD3 and checks every action at every level |
| [`Previews/Levels.png`](Previews/Levels.png) | The four levels side by side |
| `pose.py` | Poses the Ent, measures soles, hands and contacts, draws the sheets |
| `bend.json` | The bend test poses |
| `keys.py`, `keys.json` | The key poses |
| `move.py` | Moves between the key poses, bakes the actions, plays them back and checks every frame |
| [`Previews/Motion.mp4`](Previews/Motion.mp4) | Every action from three sides, at real speed and then at a third |
| [`Previews/Keys.png`](Previews/Keys.png), [`Keys_Game.png`](Previews/Keys_Game.png) | The key poses as approved, before the stage 5 changes to Run and Hit |

From `Elves/Ent`, with `$blender` as in the [toolkit](../../../Toolkit.md):

```sh
$blender -b Ent_Meshy.blend --python-exit-code 1 -P build.py
$blender -b Ent.blend --python-exit-code 1 -P pose.py -- bend.json /tmp/Ent/bend
python3 keys.py
$blender -b Ent.blend --python-exit-code 1 -P pose.py -- keys.json /tmp/Ent/keys
$blender -b Ent.blend --python-exit-code 1 -P move.py -- /tmp/Ent/motion --render --save
$blender -b Ent.blend --python-exit-code 1 -P lods.py -- /tmp/Ent/lods --save
```

The shared `bend.py` and `motion.py` need a weapon in the right hand and a model built with `shapes.py`, so this unit has its own script.

## Key poses

| Action | Key poses (frame at 30 fps) |
|---|---|
| Idle | breath out 1, breath in 46 |
| Walk | right lands 1, left passes 17, left lands 33, right passes 49 |
| Run | right lands 1, left drives 9, left lands 17, right drives 25 |
| Guard | ready 1 |
| Smash | windup 20, hit 29, follow-through 34, recovery 48 |
| Hit | struck 8, settling 17 |
| Death | struck 8, sways 26, topples about 47, trunk lands 54 |

References: [Ents and other walking trees](../../../Research/Ent.md).

## Full motion

| Action | Frames | Notes |
|---|---|---|
| Idle | 91, loop | |
| Walk | 65, loop | 102 cm/s |
| Run | 33, loop | 277.5 cm/s |
| Guard | 61, loop | |
| Smash | 66 | hit at 29 |
| Hit | 32 | |
| Death | 72 | trunk lands at 54 |

Checked on every frame of the baked actions: all targets in reach, nothing below the floor, loops close, arms touch only his leaves, the two feet never touch each other, and a planted foot slips at most 0.7 cm. In the fall the left heel moves about 25 cm as the feet fall apart.

A fresh reviewer failed the first Run (arms almost still) and Hit (raised open hand read as a wave from behind). Both key poses changed after the owner's approval: the arms now swing in Run, and the left hand stays at shoulder height in Hit. The second review passed Run, Hit, Death, Idle and Guard; Walk and Smash passed the first and did not change. Left as they are: the feet tip as rigid plates, and Idle and Guard nearly stop at each end of the breath.

## Record

| Review item | Record |
|---|---|
| Faction, role, owner and version | Elves, Brute, first version |
| Changes to the supplied model | Scale only. Extra edges across the fingers so they bend; the surface did not move |
| Differences from the drawing | Five spread fingers with palms forward; the drawing has three curled fingers and a thumb. Accepted with the supplied model |
| Height, facing | 400 cm, faces −Y, no weapon |
| Skeleton family | `Ent`, 43 bones: the standard names, two bones in each digit, `bough_r`, `bough_l` and `crown` for the branches |
| Material, color channels and UVs | Meshy's UVs and base color texture. In Unreal he has his own material, `M_Ent`, which shows that texture; Meshy's other two textures are not used. The `Color` attribute sampled from it stays, for the exporter |
| Triangles | 8,892 / 4,400 / 2,200 / 1,100. Below the large-creature ranges, which the table treats as a reference with no minimum |
| Required animations | Idle, Walk, Run, Guard, Smash, Hit, Death. `Smash` follows the Troll and Forge Golem; the run is authored at 277.5 cm/s |
| Mesh check, 2027-01-02 | `validate.py`: 0 warnings, 0 failures. No open edges. At most four weights per point, adding up to 1 |
| Bend test, 2027-01-02 | Passed by the agent: [seven poses from three sides](Previews/Bend.png). No collapsed joint. Raised arms brush the leaves |
| Key pose numbers, 2027-01-02 | Standing soles on the floor and every limb in reach in all 21 poses. No arm passes through the trunk or legs. Arms still touch the leaves or boughs in Guard, Smash, Hit and the topple |
| Separate review of the key poses, 2027-01-02 | Ten points, all acted on: smash fists visible from the game camera, run leans more and steps longer than the walk, recovery, settling and sway no longer look alike, one knee gives in the death, fallen arms rest on the ground. The changes were checked by the builder, not by a second reviewer |
| Distance versions, 2027-01-02 | Passed by the agent: closed surfaces, no action sinks more than 1.1 cm at any level, outline, face and leaves hold at the switch sizes. Blender pictures only; the switches were not watched in the game |
| In the game | Elves' Brute, named Ent, 400 cm capsule, same radius as the other large units. The run clip plays at 400 cm/s, 1.44 times as fast as approved. The smash is listed from `pelvis`, so the whole body plays it. The Walk clip is imported but the game never asks for it |
| Engine import, play check, 2027-01-02 | Import, animation blueprint and `verify_armies.py` pass. In screenshots he shows his texture at about twice a Warrior's height, advances on the enemy, faces them, lands blows in the fight log, and has his own portrait card in an Elf team. Not checked: foot sliding in motion, the distance switches, import into an empty test project |
| Profile | Not run |
| Remaining issues | Damage lands when a swing starts, before the fists arrive, as with every unit. Swinging while moving would show the smash's legs. Hit and Death are imported but the game does not play them |
