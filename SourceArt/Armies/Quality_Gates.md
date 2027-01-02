# Quality gates

All commands are in the [toolkit](Toolkit.md#commands). Automatic checks for the stages of the [art guide](Army_Art_Standard.md). The guide decides the order, the owner gates and the evidence to show. This page says what the computer checks at each stage, with which limits, and what to do when a check fails.

## Run a gate

From the checkout root, with the unit's own `.blend` and `review.json`. It never saves the `.blend`.

```sh
unit=SourceArt/Armies/Orcs_and_Goblins/Battle_Orc
/Applications/Blender.app/Contents/MacOS/Blender -b $unit/Rebuild/Battle_Orc.blend --python-exit-code 1 -P SourceArt/Armies/gate.py -- 2b $unit/Rebuild/review.json /tmp/orc-gate
```

The stage is `2a`, `2b`, `3`, `5` or `6`. The result is `READY` or `NOT READY`, with every open check, in `gate_<stage>.json`. **READY is not an approval.** It means the automatic part is done and the unit can be shown. Each run also lists what a person must still judge.

## Gates

| Gate in the V2 plan | Stage in the guide | Automatic checks | Who passes it |
|---|---|---|---|
| A. Reference | 1 | `reference.py` runs, no unanswered conflict | **Owner** |
| B. Body, C. main shape | 2a | outline, landmarks, widths and depths | **Owner** |
| D. Equipment, E. materials and likeness | 2b | the above, equipment, hue, unexpected parts, mesh surface, one material, LOD0 triangles | **Owner** |
| F. Mesh and distance versions | 2b and 6 | surface and material at every level, triangles per level | Agent |
| G. Rig and animation | 3, 4 and 5 | bone weights, action list, the poses of `bend.py` at 3, `motion.py` at 4, `animate.py` at 5 and `distance.py` at 6 | Agent at 3, **owner** at 4 and 5 |
| H. Unreal | 7 | `scripts/ue py scripts/verify_armies.py` after the import | **Owner**, in the game |

Later gates repeat the earlier checks, so a rig or distance version cannot quietly change an approved shape. Stages 1, 4 and 7 have no `gate.py` command.

## Limits

| Check | Limit | Why |
|---|---|---|
| Outline IoU | at least 95% in front, profile and rear, each on its own | Owner's rule. The [Berserker rebuild](Dwarves/Berserker/Rebuild/README.md) reached 95.1–96.1% in every view, measured with its own script, so it can be reached. |
| Position and size | 4 cm | The Orc drawing disagrees with itself between front and rear by 0.4 cm in the middle case, 1.4 cm in nine of ten and 3.2 cm at most, over 53 measurements. A limit below about 3 cm would fail a perfect model. For a unit under 150 cm or over 250 cm, propose 2% of its height to the owner at stage 1, but not less than that unit's own disagreement. |
| Hue | 12 degrees | Provisional. Only the Orc was measured, and drawn colors contain shading. |
| Mesh surface | no open or shared edges, mixed winding, empty or duplicate faces, loose points or inside-out pieces | The Orc passes at all four levels. |
| Bone weights | add up to 1, at most four bones | [Technical settings](Army_Art_Technical.md#skeleton) |
| Triangles | not above the range for the figure | [Technical settings](Army_Art_Technical.md#build-distance-versions). Below the range passes with a note. |
| Actions | exactly the listed ones, at 30 fps | [Technical settings](Army_Art_Technical.md#actions) |

The 95% and 4 cm limits replace the 85% and 90% suggested in the V2 plan. A failed view or part is never averaged away.

## When a check fails

1. Read the largest error and look at the heatmap. Name the part and the direction.
2. Change only that part, run the gate again and confirm that nothing approved moved.
3. `blocked` means the settings do not say how to find something. Fix the settings. It can never be accepted or reported as a pass.
4. If the same point fails twice, stop. Keep the best version, explain what blocks it and offer the owner choices.

## Accept a difference

Only the owner can. Record the answer with its date in `review.json`, using the name printed by the gate:

```json
"accepted": {"color: axe handle": "Owner, 2027-01-05: darker on purpose"}
```

The gate then lists it as accepted, not as passed. It refuses an entry without a date, an outline score, or a check that could not run. An outline minimum changes only when the drawing disagrees with itself and the owner picks a view: set `limits.iou` per view and record the answer in the unit's README, as for the [Battle Orc](Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#rough-shape). When the drawing disagrees with itself, settle that in `reference.json` instead. Never change the drawing, mask, camera or limits to pass.

`detail_points` in `review.json` names landmarks that the gray rough shape does not have yet, such as the eyes. Stage 2a leaves them for later and stage 2b checks them.

## Not checked automatically

Facets: a model can be READY with the wrong ones, so compare them by eye as the guide's [detail review](Army_Art_Standard.md#required-detail-review) asks. The 4 cm limit is for landmarks and sizes, not permission to misplace an edge. Expression and appeal. Grip. Pieces that pass through each other. Deformation in extreme poses. Motion quality. The game camera in Unreal. These stay in the guide's review tables.

## Tests

`review_test.py` covers the comparison with the drawing. `gate_test.py` breaks copies in 11 technical ways and checks the decision rules. Run both after changing a script or limit:

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/gate_test.py -- $unit/Rebuild/Original.blend $unit/Rebuild/review_current.json
```
