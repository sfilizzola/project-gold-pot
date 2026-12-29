# Character art process: image to 3D to Unreal

Design, 2026-12-29. Approved by the owner. [Implementation plan](../plans/2026-12-29-character-art-process.md). The [army production guide](../../../SourceArt/Armies/Army_Art_Standard.md) has not been rewritten yet.

## Why

The owner reported four problems: models do not look enough like the approved drawings, units take too many correction rounds, agents skip steps or decide things the owner should approve, and animations are bad. Researching references made the Elf animations much better, so research becomes a required step.

## Scope

- Changes the guide and how agents behave. No script or game code.
- Agents still build all models and animations in Blender. No image-to-3D generator and no ready-made or motion-capture animation goes into the project. Other animations are studied as references only.
- Covers new units and rebuilds of existing ones.

## Rules at every stage

- One stage at a time. The next starts only when the current one passes.
- The top of the unit's README shows its stage, what waits on the owner and what was last approved.
- At an owner gate the agent shows the required views, lists the differences and defects it can see, and stops. Only a clear yes counts, and only for what was shown.
- The owner decides silhouette, proportions, colors, equipment, how an action should feel, whether to accept a known defect and whether to skip a stage.
- The agent decides how the mesh is built, bone weights, file layout and fixes that change nothing approved.
- The owner may skip a gate. Record it as skipped; the unit stays unapproved.

Corrections:

- Turn the owner's notes into a numbered list and answer every item with a before and after view.
- Check that approved parts did not change.
- If the same point fails twice, stop. Say what cannot be achieved and offer choices.

## Stages

| Stage | Passes it |
|---|---|
| 1. Drawing | Owner |
| 2a. Rough shape | Owner |
| 2b. Finished model | Owner |
| 3. Rig and bend test | Agent |
| 4. Research and key poses | Owner |
| 5. Full motion | Owner |
| 6. Distance versions | Agent |
| 7. In Unreal | Owner |

An agent gate passes on saved evidence in the unit's folder, linked from its README.

### 1. Drawing

- Front, side and back views at one scale on one ground line, with equipment visible.
- The agent lists where the views disagree and what is hidden, and proposes how to settle each.
- It writes five to seven must-match features. The owner corrects the list.
- It says what the low-poly model will simplify.
- For an already approved drawing, only the two lists are new.

### 2a. Rough shape

- Plain gray, major masses and equipment only.
- Shown half-transparent over the drawing from all three views, with formation and follow-camera views.
- The owner approves silhouette and proportions. They do not change afterwards without asking.

### 2b. Finished model

- Add face, equipment and colors.
- Shown beside the drawing, with front, profile, rear, formation and follow-camera views.
- Each must-match feature is marked matching or not, with a close-up.
- Cameras stay the same between rounds.

### 3. Rig and bend test

- Add the skeleton. Test a deep crouch, an arm overhead, a twisted torso and the full weapon swing.
- Passes when no joint collapses and nothing goes through the body.

### 4. Research and key poses

First write down every animation the unit needs:

- All units: idle, walk, run, guard, hit and death.
- Its close attack, if it has one.
- Ranged units: its throw or shot. Bows also draw, aim and release.

Look for references in this order, cheapest to use first:

1. Animations from video games and Unreal animation libraries.
2. Real-life videos, if those give no usable example.
3. Any other video or reference.

For each action save links, timestamps and notes on windup, hit, recovery, timing, weight and what moves first. Cite only what the agent has actually seen; if it cannot view a video, it says so and finds another or asks. Research is kept by weapon type so later units can reuse it.

The owner approves the key poses, shown beside the reference frames.

### 5. Full motion

- Actions may be made in any order.
- Before showing them, the agent compares frames with the references and checks for sliding feet, missing weight, clipping, unclear hits and jumpy loops.
- The stage is complete only when every listed animation is in the unit's Blender file. The agent checks the file against the list and shows the result.
- The owner sees each action beside its reference, from the side and the game camera, at real and slow speed.

### 6. Distance versions

- Made only after motion approval.
- Three simpler copies. At every level, the close one included, the export needs one mesh per rig plus one for the weapon, with names ending `_LOD0` to `_LOD3`.

### 7. In Unreal

- The agent imports the unit, runs the existing Unreal check and adds it to the hand-kept unit lists: the animation blueprint script, the startup lineup script and `SkirmishArmyBodies`.
- The owner judges it by playing: walk and run against the feet, when the hit lands, transitions, size beside other units and the distance switch.

## Rebuilding a unit

A request such as "rebuild the Dwarf Commander" runs the same stages on an existing unit.

- Start at stage 1 with the existing drawing. Ask what is wrong with the current unit.
- Work on a copy in `<Unit>/Rebuild/<Unit>.blend`. The exporter does not look that deep, so the draft cannot reach the game, and the current unit stays in use.
- After motion and distance versions, replace the master at stage 7. Git keeps the old one. If stage 7 fails, restore it.
- Keep the unit's name, folder and the action names the game already uses (the Dwarf Commander's attack is `Chop`).
- If height or run speed changes, or a new skeleton is needed, say so before stage 7: the game may need a code change.
- A request for part of a unit, such as only its animations, starts at the first affected stage.

## Existing units

Nothing approved is redone unless the owner asks. Unfinished Elves continue from their current stage; Woodland Swordsman 01's motion is the suggested first trial.

## Documents to change

- `SourceArt/Armies/Army_Art_Standard.md` becomes the short stage guide.
- Technical settings (units, axes, mesh cleanup, skeleton, weights, triangle budgets, export) and the extra rules for ranged, large and mounted units move to pages beside it. Existing rules are kept.
- The 3D characters section of `AGENTS.md` points to the guide and its gates.

## How we will know it works

After the first unit goes through the stages, record the correction rounds per gate and the owner's verdict on likeness and animation, then revise the guide. This design cannot promise motion-capture quality.

## Follow-up outside this design

`scripts/export_armies.py` stops at the first Elf master, because the Elf masters have no meshes named for the four levels. Orcs & Goblins are not exported and Elves cannot complete stage 7 until this is fixed.
