---
name: character-reference-analysis
description: Measures an approved character drawing (turnaround) into a specification of landmarks, widths, depths, equipment and colors before any modeling. Use when starting or rebuilding a 3D army unit, reading a turnaround sheet, or when a unit has no Rebuild/Reference/spec.json.
---

# Character reference analysis

This is stage 1, the drawing, of [the art guide](../../../SourceArt/Armies/Army_Art_Standard.md#1-drawing). The guide decides gates and approvals. This skill says how to do the work.

Paths below say `Rebuild/`. A new unit uses `Draft/` instead.

**Needs:** the approved drawing in `docs/images/units/<army>/turnarounds`, its height in the [height register](../../../docs/images/scale/README.md) and the unit's README. If the height or the drawing is missing or unapproved, stop and ask.

**Example to copy:** [Battle Orc](../../../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md), with its `review.json` and `reference.json`.

## Steps

1. Open all three sheets (full, `-detached` and `-head`) and look at them. Never change the files themselves; make crops in `/tmp`. Measure the full one; the others show what it hides.
2. Write `<Unit>/Rebuild/review.json` with the calibration: `drawing`, `height_cm`, `top_row`, `floor_row` and `center_columns` for front, profile and rear. Take the two rows from Top and Floor in the height register. In profile, the center is the middle of the boots from heel to toe. One scale serves all views. The profile must look from the character's right side.
3. Write `<Unit>/Rebuild/reference.json`. The format is described at the top of `SourceArt/Armies/reference.py`. Read positions in pixels of the original drawing, from enlarged crops made outside the checkout:

   ```sh
   sips -c <height> <width> --cropOffset <top> <left> <drawing>.png --out /tmp/crop.png && sips -Z 1000 /tmp/crop.png
   ```

   The second command enlarges the crop for reading. Convert what you read back to the original: offset + position × crop width ÷ enlarged width. Use offsets of at least 1, because `sips` centers the crop at 0. Python's PIL is not installed.
   - Landmarks: crown, eyes, nose, chin, shoulders, elbows, fists, belt, knees, ankles, toe and heel. Add features of the race, such as ears, tusks or a hump. Do not assume human proportions.
   - Sections: widths and depths at the head, chest, waist, belt, hem, thigh, boot and stance, plus gaps between limbs.
   - Equipment: every separate visible item, with count, bone, material and a color sample taken from an evenly lit area.
   - Tilts: compare the angle of each long item, such as a shaft and its head, in every view. The script checks positions only and will not report an angle conflict.
   - Mark each entry `observed`, `inferred` (hidden but implied) or `ambiguous`. Never give an invented position as observed.
4. Run it from the checkout root:

   ```sh
   /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/reference.py -- <Unit>/Rebuild/review.json <Unit>/Rebuild/reference.json <Unit>/Rebuild/Reference
   ```

5. Open `Reference/annotated.png` and check every mark against the drawing. Fix the positions and run again.
6. For each printed `CONFLICT`, decide whether the views really disagree or one view hides part of the item. Propose an answer and say what it costs. If answers move the outline, estimate the best score still possible in each view.
7. Study the [facets](../../../SourceArt/Armies/Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet) in enlarged crops of every part, in every view. Use the head and detached sheets too. If one is missing, ask for it. Tell edges from shadows and highlights, and add unclear ones to the disagreements.
8. Add the brief of the [`blender-image-to-3d` skill](../../../SourceArt/Armies/Toolkit.md#use-the-blender-image-to-3d-skill) to the unit's README: parts in overlap order, what each is fixed to, where it turns, and everything inferred.
9. Write the five to seven must-match features and any simplifications you propose, with the reason for each.

## Show the owner

The annotated drawing, main sizes, conflicts with proposed answers, must-match features and simplifications. Then stop for approval. Afterwards record each answer as `settled` in `reference.json`, raise `version` and run step 4 again.

## When it goes wrong

| Problem | Do |
|---|---|
| Shadow, label or ruler counted as the body | Describe it in the README and adjust `drawing_mask` in `review.py`. Rerun `review_test.py` and the other units that use it. |
| Views drawn at different sizes | Report it. Do not scale each view to fit. |
| Detail hidden in every view | Mark it ambiguous and ask. |

**Next:** [character-modeling](../character-modeling/SKILL.md) once the owner approves.
