# Ent from a Meshy model

## Status
Stage: 4, research and key poses
Waiting on you: nothing yet; draft key poses are being compared with the film references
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
| `keys.py`, `keys.json` | The draft key poses |

From `Elves/Ent`, with `$blender` as in the [toolkit](../../../Toolkit.md):

```sh
$blender -b Draft/Meshy.blend --python-exit-code 1 -P Draft/build.py
$blender -b Draft/Ent.blend --python-exit-code 1 -P Draft/pose.py -- Draft/bend.json /tmp/Ent/bend
python3 Draft/keys.py
$blender -b Draft/Ent.blend --python-exit-code 1 -P Draft/pose.py -- Draft/keys.json /tmp/Ent/keys
```

The shared `bend.py` and `motion.py` need a weapon in the right hand and a model built with `shapes.py`, so this unit has its own script.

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
| Remaining issues | The exporter expects at least two meshes per level; this unit has one. Settle at stage 7 |
