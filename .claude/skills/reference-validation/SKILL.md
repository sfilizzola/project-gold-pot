---
name: reference-validation
description: Checks a 3D unit against its approved drawing with fixed cameras, reporting outline match (IoU), landmarks, widths, equipment, color and unexpected parts, plus overlays and heatmaps. Use after any change to a unit's shape, before an owner gate, or when asked how closely a model matches its drawing.
---

# Reference validation

**Needs:** the unit's `.blend`, `Rebuild/review.json` and `Rebuild/Reference/spec.json`. If the specification is missing, use [character-reference-analysis](../character-reference-analysis/SKILL.md).

## Run

From the checkout root, with full paths for the unit. It never saves the `.blend`.

```sh
blender=/Applications/Blender.app/Contents/MacOS/Blender
unit=SourceArt/Armies/Orcs_and_Goblins/Battle_Orc
$blender -b $unit/Rebuild/Battle_Orc.blend --python-exit-code 1 -P SourceArt/Armies/review.py -- $unit/Rebuild/review.json /tmp/orc-review
```

It writes `report.json`, `sheet.png`, `follow.png` (the view from behind in play), and per view an overlay, a heatmap, and material, clay, wireframe and silhouette images. A finished run is not a pass: read the report. Save the results shown to the owner in `Rebuild/Checks/`. Never overwrite `Rebuild/Baseline/`.

After changing `review.py`, or `parts`, `points` or `limits` in `review.json`, prove that the checks still notice mistakes. The damage list in the script is written for the Battle Orc:

```sh
$blender -b --python-exit-code 1 -P SourceArt/Armies/review_test.py -- $unit/Rebuild/Original.blend $unit/Rebuild/review_current.json
```

Setting up a new unit: [settings.md](settings.md). After changing `reference.json`, run `reference.py` again first. Use this script for outline scores, not `world_gate.py` or `compose_review.py` from `blender-image-to-3d`, which do not work on our files. Its `review_render.py` adds angled views and a turntable ([commands](../../../SourceArt/Armies/Toolkit.md#commands)).

Before an owner gate, run [the stage's gate](../../../SourceArt/Armies/Quality_Gates.md) instead. It includes this review and adds the mesh, weight, triangle and action checks.

## Read the result

| Answer | Meaning |
|---|---|
| pass | Within the limit |
| fail | Fix the model, or ask the owner to accept the difference |
| not_applicable | The owner settled it, or that view cannot show it |
| blocked | The settings do not say how to find it. Fix the settings. Never report it as a pass. |

1. Every view must reach 95% on its own. Never average views or quote only the best one. `iou_if_rescaled` is information only.
2. Look at `sheet.png` and each heatmap. Red is missing from the model, blue is extra, darker is further off.
3. List the failures from largest to smallest in centimeters and name the part to change. An outline width can include a neighbor that touches it, or a different part at that height. Look at the heatmap before trusting a large one, and prefer the equipment size for the same item.
4. Compare every part with the drawing in enlarged crops, using the clay and wireframe images for the [facets](../../../SourceArt/Armies/Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet). The checks cannot judge expression, facets or appeal, or see an extra detail inside a listed part, such as pupils in the eyes.
5. Before an owner gate, ask a fresh agent that did not build the model to compare the drawing with the current renders. Ask whether both could be renders of the same model, and where the facets differ. Give it the images and must-match features, not your own opinion.

## Report

Give the three outline scores, the count of each answer, the largest failures, the blocked items, what you saw by eye and the sheet image. Say which checks did not run. The owner decides likeness; a passing report does not.

## Never

- Change the drawing, mask, camera, scale, pose targets or limits to raise a score.
- Mark a difference as `settled` without the owner's answer.
- Widen a part rule so that a missing item is found.

If a setting is really wrong, say so, show the scores before and after the fix, and rerun the test above.
