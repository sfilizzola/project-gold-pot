# Army toolkit

How to run the [art guide](Army_Art_Standard.md): commands, starting, resuming, finding faults, and where the `blender-image-to-3d` skill fits. The guide decides the stages and owner gates.

Checked on 2027-01-01 with Blender 5.3.1 and Unreal 5.9 on macOS, using the [Battle Orc](Orcs_and_Goblins/Battle_Orc/Rebuild/README.md).

## Commands

Run from the checkout root, inside the unit's worktree. Set these first:

```sh
blender=/Applications/Blender.app/Contents/MacOS/Blender
tools=SourceArt/Armies
skill=.claude/skills/blender-image-to-3d/scripts
name=Battle_Orc
unit=$tools/Orcs_and_Goblins/$name
draft=$unit/Rebuild        # Draft for a new unit
out=/tmp/$name
pixels=141                 # figure height on screen at the second distance switch; 141 for a 202 cm figure, in proportion for others
triangles=10000            # top of the unit's close range
```

| Stage | Purpose | Command |
|---|---|---|
| 1 | Measure the drawing | `$blender -b --factory-startup --python-exit-code 1 -P $tools/reference.py -- $draft/review.json $draft/reference.json $draft/Reference` |
| 2a, 2b | Build the model | `$blender -b $draft/Original.blend --python-exit-code 1 -P $draft/build.py` (each unit's own script; its README says what it starts from) |
| 2a onward | Compare with the drawing | `$blender -b $draft/$name.blend --python-exit-code 1 -P $tools/review.py -- $draft/review.json $out/review` |
| 2a onward | See it from eight sides, in gray | `$blender -b --python-exit-code 1 -P $skill/review_render.py -- --blend $draft/$name.blend --out $out/turn --collections LOD0 --views front,side,threequarter,threequarter_back --turntable 8 --gameplay-px $pixels` |
| 2a, 2b, 3, 5, 6 | Gate | `$blender -b $draft/$name.blend --python-exit-code 1 -P $tools/gate.py -- 2b $draft/review.json $out/gate` |
| 2b, 3 | Second opinion on mesh and weights | `$blender -b --python-exit-code 1 -P $skill/validate.py -- --blend $draft/$name.blend --collections LOD0 --out $out/validate.json --budget-tris $triangles --doubles-dist 0.01` |
| 3 | Bend test | `$blender -b $draft/$name.blend --python-exit-code 1 -P $tools/bend.py -- $draft/review.json $out/bend` |
| 4 | Key poses | `$blender -b $draft/$name.blend --python-exit-code 1 -P $tools/motion.py -- $draft/keys.json $draft/review.json $out/motion` |
| 5 | Full motion | `$blender -b $draft/$name.blend --python-exit-code 1 -P $tools/animate.py -- $draft/keys.json $draft/review.json $out/animate` |
| 5 | One frame of an action, in gray | `$blender -b --python-exit-code 1 -P $skill/review_render.py -- --blend $draft/$name.blend --out $out/pose --collections LOD0 --views threequarter --action A_${name}_Chop --frame 20` |
| 6 | Distance versions | `$blender -b $draft/$name.blend --python-exit-code 1 -P $tools/distance.py -- $draft/review.json $out/distance` |
| 7 | Former and new side by side | `$blender -b --factory-startup --python-exit-code 1 -P $tools/compare.py -- $draft/Original.blend $draft/review_current.json $draft/$name.blend $draft/review.json $out/compare` |
| 7 | Into Unreal | [Rebuilding the library](README.md#rebuilding-the-library), with `ARMY_UNITS=$name` in front of the first three commands |

`animate.py` and `distance.py` write a preview unless you add `--save` at the end, which changes the draft. None of the others change the `.blend`, except `build.py`. After a rebuild run `build.py`, `animate.py --save` and `distance.py --save` in that order, because each step replaces what the later ones made.

After changing a shared script, run its tests:

```sh
$blender -b --factory-startup --python-exit-code 1 -P $tools/shapes.py
$blender -b --python-exit-code 1 -P $tools/review_test.py -- $draft/Original.blend $draft/review_current.json
$blender -b --factory-startup --python-exit-code 1 -P $tools/gate_test.py -- $draft/Original.blend $draft/review_current.json
```

Open every image a command makes. A command that ends without an error is not a pass. Before each owner gate, a fresh agent also [compares the work with the drawing](Army_Art_Standard.md#rules-at-every-stage).

There is no shared script for the formation view or the preview reel. `review.py` writes the follow view as `follow.png`.

## Start a character

1. Make a branch `art/<name>` in the folder `worktrees/<name>` ([workflow](../../docs/development-workflow.md#branches-and-worktrees)).
2. Check that the unit has an approved height and three sheets in `docs/images/units/<army>/turnarounds`: `<unit>-01.png`, `-01-detached.png` and `-01-head.png`. Ask for what is missing.
3. Check the [limits](#limits) for its weapon and body. If a tool does not cover it, tell the owner at stage 1 what has to be extended.
4. New unit: create `<Unit>/Draft/`. Rebuild: follow [Rebuilding a unit](Army_Art_Standard.md#rebuilding-a-unit).
5. Put the [status block](Army_Art_Standard.md#unit-status-and-record) in the README and start stage 1.

## Resume interrupted work

1. Find the unit's worktree with `git worktree list`. If another agent is working there, stop.
2. Read the status block, the last entries below it and `git log -5 -- <unit folder>`. Run `git status`: uncommitted files may be unfinished work, so never discard them.
3. Check the last stage marked as passed. For 2a, 2b, 3, 5 and 6 run its gate. Stages 1 and 4 have none, so run `reference.py` or `motion.py` into a temporary folder and compare with the saved results. If the result is worse than recorded, the files changed after approval. Find out what changed before going on.
4. If the block says "waiting on you", show the owner that evidence again and ask. A question without an answer is not an approval.
5. Continue from the first stage that is not approved.

## When a check fails

Start with the [quality gate steps](Quality_Gates.md#when-a-check-fails). Then:

| What you see | Likely cause | Do |
|---|---|---|
| Outline low in one view only | The views disagree | Look for a conflict in `Reference/spec.json` before moving anything |
| All checks pass but it looks wrong | Facets, expression and grip are not measured | Compare enlarged crops with the full, detached and head sheets, and with the previous version |
| `blocked` | A part or landmark has no rule in `review.json` | Fix the [settings](../../.claude/skills/reference-validation/settings.md) |
| `no piece follows <bone>` | `pose.weapon_bone` is wrong, or the weapon was not built with `shapes.py` | Fix the setting or rebuild the weapon as named pieces |
| A joint collapses | Joint position, then mesh, then weights | Fix in that order |
| Foot slides or sinks | Key poses too far apart, or a leg out of reach | Look at the frame named in the report, then change the key pose |
| A level counts the wrong triangles | Its collection is hidden, so Blender does not update it | Show the collection before measuring |
| Metal looks black in Unreal | Large flat faces with full metal reflect the dark ground | Lower the metal value and compare ([Unreal findings](Army_Art_Technical.md#what-the-pilot-found-in-unreal)) |
| The distance switch never happens in a capture | Editor captures always use the close level | Use a game session |
| `scripts/ue` refuses to build or test | Another Unreal is open on this folder | Run one Unreal command at a time |

## Make comparison images

- **Model against drawing:** `review.py` writes `sheet.png`, overlays and heatmaps.
- **Former against new:** `compare.py` writes whole views, facets, details and actions.
- **A correction:** put the drawing, previous version and new version in one image, at one scale. Render the previous version from git: `git show <commit>:<path>.blend | git lfs smudge > /tmp/before.blend`.
- **An enlarged crop:** `sips -c <height> <width> --cropOffset <top> <left> in.png --out /tmp/crop.png`, with offsets of at least 1.
- Save what the owner was shown in `Previews/` or `Checks/`. Keep other people's reference frames in a temporary folder.

## Use the blender-image-to-3d skill

The owner added [this skill](../../.claude/skills/blender-image-to-3d/SKILL.md) for its techniques. **Use it at every stage below, inside our stages, not in place of them.** Read its [character section](../../.claude/skills/blender-image-to-3d/references/categories.md), or the creature section for mounts and large creatures, before stage 1.

| Stage | Take from the skill |
|---|---|
| 1 | Its brief: parts in overlap order, what each part is fixed to, where it turns, and a list of everything inferred. Record it in the unit's README. The must-match list already covers the features that read at game size, so do not write a second one. |
| 2a | Start with 15 to 60 simple masses. Keep hands, feet, jaw and horns as separate pieces from the start. Place joint centers now. Test reach and clearance in the most extreme pose before adding detail. Compare with other units at real scale in gray. |
| 2b, head | Set up the front and profile of the head sheet as measured views, mark the landmarks and fit the head to them. The sheet has its own scale: take it from the crown-to-chin height on the full turnaround. No script does this yet. Angled views show likeness only; do not measure them. |
| 2b, hands and neck | Build a hand in its own frame (palm, thumb side, length) and mirror that frame, so the thumb stays on the right side. Run the neck up inside the head, so no step shows. |
| 2b, equipment | Place plates and straps by measuring outward from the surface below. Build in overlap order, with visible edge thickness, and test for overlaps. |
| 2b, color | Compare the median color of the same area in the drawing and the render. Check that the parts still read in grayscale at game size. |
| 3 | Its list of extreme poses, and its order for fixing joints: position, mesh, weights. |
| 4, 5 | For each attack: windup, the moment it can hit, recovery. Keep a clear change of outline for the windup. |
| 6 | Keep the head, shoulder and weapon outline longest. Check switches in motion. |
| 7 | Read the exported file back and compare it, which `verify_armies.py` does for our format. |

**Our rules stay where the two differ.** They come from the owner's decisions or from tests in the game.

| Subject | The skill says | Army units use |
|---|---|---|
| Scale | 1 unit = 1 m | 1 unit = 1 cm, metric scale 0.01 |
| Outline | 85–90%, or aligned by bounding box | 95% in each view with fixed cameras (`review.py`) |
| Drawn facets | not covered | [Rebuilt facet by facet](Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet). Voxel remeshing and smoothing may help find a form, but not remain in the result. |
| Color | UVs and baked maps | One material with the `Color` attribute, no textures |
| Names and bones | `CH_…`, `DEF-upper_arm.L` | [Our names](Army_Art_Technical.md#files-and-names) |
| Triangles and levels | 20,000–35,000 and three levels | [Our ranges](Army_Art_Technical.md#build-distance-versions) and four levels |
| Approval | May continue if told not to ask | Every owner gate needs a clear yes |
| Export | GLB or FBX with a manifest | `scripts/export_armies.py` |

Its shape helpers work in centimeters. `adopt` turns the result into one of our pieces:

```python
import sys
sys.path[:0] = ['SourceArt/Armies', '.claude/skills/blender-image-to-3d/assets']
import build_template as kit
from shapes import adopt

horn = adopt('horn left', 'head', '#d8cfa8', kit.curve_tube('source', [(0, 0, 0), (0, 3, 6), (0, 2, 12)], 2, resolution=3, taper_to=.2, bevel_res=1))
```

Useful ones: `curve_tube` for horns, tusks, tails and bows; `profile_spin` for round parts; `profile_extrude` for beams; `skin_chain` for mounts. Set sizes yourself: defaults such as a 0.01 bevel are in meters.

Of its scripts, use `review_render.py` and `validate.py`. Warnings about UVs and `LOD0` in names do not apply to us. Do not use the rest on army units:

- `world_gate.py` puts its camera 20 units away, which in our files is inside the model. The Orc scored 3%. `review.py` makes the same measurement.
- `compose_review.py` needs Pillow, which is not installed.
- `init_master.py`, `bake_maps.py`, `export_delivery.py` and `roundtrip.py` create files in the skill's own format.

The skill is an outside copy recorded in `skills-lock.json`. Do not edit it; put our rules here.

## Limits

- `bend.py`, `motion.py` and `animate.py` handle one figure with the 20 standard bones and one weapon in the **right** hand. In `keys.json`, `axe` means the held weapon, whatever it is.
- A weapon that leaves the hand, as in a throw, is not covered: the scripts do not hide it after the release.
- Bones beyond those, such as skirt or tabard bones, are not moved. Two-handed grips, shields, weapons in the left hand, bows and mounts need new work in the scripts first.
- `distance.py` needs a model built with `shapes.py`.
- The damage list of `review_test.py` is written for the former Battle Orc.
- `motion.py` checks the weapon against the body. Nothing checks armor or the free hand against the body, loop speed at the seam, or facets. Look at those.
- Only the Battle Orc has been through every stage with these tools.

## Rollout

Proposed order, one unit at a time, each started only when the owner asks. Current units stay in the game until their replacement is approved. Nothing is regenerated automatically.

| Step | Units | What the tools need first |
|---|---|---|
| Now | Skeleton Archer 03, on its own branch | Finish stage 7 there |
| 1 | **Berserker 01** | Hiding the hatchet after a throw, at stage 4. Otherwise ready: right-hand hatchet and the same bones as the Orc. Its draft reached 95% in every view before approval was withdrawn, so check that draft against the three sheets before rebuilding anything. |
| 2 | Goblin Spearman 01, Woodland Swordsman 01, Troll | The Berserker's throw, for the spear; movement for the Swordsman's skirt and tabard bones; a hunched stance and its own limits for the Troll |
| 3 | Dwarf Warrior 01, Dwarf Commander | A second hand on the weapon. The Warrior is drawn holding his axe in one hand but attacks with two, so ask which to keep. |
| 4 | Ranger 02, High Archer | Bow support, starting from what Skeleton Archer 03 built |
| 5 | Gate Warden 01, Tuskwall Orc 01 | A shield, and a weapon in the left hand as drawn |
| 6 | Boar Rider, Goblin Wolf Rider, Worg Commander, Forge Golem | Mounts and large bodies |
| Later | Roles with no model yet: other Elves, Undead, Humans | The Humans have detached and head sheets but no approved full turnaround |

Extend a tool only when its first unit starts, and add a test for it. After each unit, note its correction rounds in its README and add lessons here or in the guide only if they would help the next unit.
