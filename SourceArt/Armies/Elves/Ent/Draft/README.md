# Ent from a Meshy model

## Status
Stage: 4, research and key poses
Waiting on you: approve the key poses
Last approved: finished model and texture, supplied by the owner, 2027-01-02
Skipped gates: drawing and rough shape; the owner supplied the finished model and asked to do the remaining steps

**Exception to the art standard.** The standard forbids generated meshes. The owner supplied this Meshy model as approved on 2027-01-02. This applies to this unit only.

The owner allowed a third worktree for this unit on 2027-01-02, as an exception to the limit of two.

## Files

| File | What it is |
|---|---|
| `Meshy.blend` | The owner's model, unchanged |
| `build.py` | Scales it to 400 cm, adds the skeleton, weights and `Color`. Writes `Ent.blend` |
| `Ent.blend` | The rigged draft, LOD0 only, no actions yet |
| `pose.py` | Poses the Ent, measures soles, hands and contacts, draws the sheets |
| `bend.json` | The bend test poses |
| `keys.py`, `keys.json` | The key poses |
| [`Previews/Keys.png`](Previews/Keys.png), [`Keys_Game.png`](Previews/Keys_Game.png) | The key poses from the front and from the game camera |

From `Elves/Ent`, with `$blender` as in the [toolkit](../../../Toolkit.md):

```sh
$blender -b Draft/Meshy.blend --python-exit-code 1 -P Draft/build.py
$blender -b Draft/Ent.blend --python-exit-code 1 -P Draft/pose.py -- Draft/bend.json /tmp/Ent/bend
python3 Draft/keys.py
$blender -b Draft/Ent.blend --python-exit-code 1 -P Draft/pose.py -- Draft/keys.json /tmp/Ent/keys
```

The shared `bend.py` and `motion.py` need a weapon in the right hand and a model built with `shapes.py`, so this unit has its own script.

## Key poses

| Action | Key poses (frame at 30 fps, provisional) |
|---|---|
| Idle | breath out 1, breath in 46 |
| Walk | right lands 1, left passes 17, left lands 33, right passes 49 |
| Run | right lands 1, left drives 9, left lands 17, right drives 25 |
| Guard | ready 1 |
| Smash | windup 20, hit 29, follow-through 34, recovery 48 |
| Hit | struck 6, settling 15 |
| Death | struck 8, sways 26, topples 42, down 56 |

References: [Ents and other walking trees](../../../Research/Ent.md).

## Record

| Review item | Record |
|---|---|
| Faction, role, owner and version | Elves, Brute, first version |
| Changes to the supplied model | Scale only. Extra edges across the fingers so they bend; the surface did not move |
| Differences from the drawing | Five spread fingers with palms forward; the drawing has three curled fingers and a thumb. Accepted with the supplied model |
| Height, facing | 400 cm, faces −Y, no weapon |
| Skeleton family | `Ent`, 43 bones: the standard names, two bones in each digit, `bough_r`, `bough_l` and `crown` for the branches |
| Material, color channels and UVs | Meshy's packed textures, and a `Color` attribute sampled from them. The game material reads `Color` only: open question for stage 7 |
| Triangles | LOD0 8,892. The large-creature range is 16,000–30,000, so it is under |
| Required animations | Idle, Walk, Run, Guard, Smash, Hit, Death. `Smash` and the 202 cm/s run follow the Troll and Forge Golem |
| Mesh check, 2027-01-02 | `validate.py`: 0 warnings, 0 failures. No open edges. At most four weights per point, adding up to 1 |
| Bend test, 2027-01-02 | Passed by the agent: [seven poses from three sides](Previews/Bend.png). No collapsed joint. Raised arms brush the leaves |
| Key pose numbers, 2027-01-02 | Standing soles on the floor and every limb in reach in all 21 poses. No arm passes through the trunk or legs. Arms still touch the leaves or boughs in Guard, Smash, Hit and the topple |
| Separate review of the key poses, 2027-01-02 | Ten points, all acted on: smash fists visible from the game camera, run leans more and steps longer than the walk, recovery, settling and sway no longer look alike, one knee gives in the death, fallen arms rest on the ground. The changes were checked by the builder, not by a second reviewer |
| Remaining issues | The exporter expects at least two meshes per level; this unit has one. Settle at stage 7 |
