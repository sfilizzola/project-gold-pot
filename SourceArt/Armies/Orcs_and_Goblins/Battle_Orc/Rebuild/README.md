# Battle Orc 01 · rebuild

## Status
Stage: 1, drawing, passed. The rough shape waits for the V2 validation checks.
Waiting on you: nothing
Last approved: drawing, must-match features, conflicts and simplifications, 2026-12-31
Skipped gates: none

The owner chose the Battle Orc as the Army Production V2 pilot in place of Woodland Swordsman 01. The rebuild follows [drawing 01](../../../../../docs/images/units/orcs-goblins/turnarounds/battle-orc-01.png), keeps the 95% IoU minimum per view and may change anything in the current model to get closer to the drawing. The [current unit](../README.md) stays in the game, unchanged.

## Drawing specification

![Landmarks in pink, sections in blue, equipment in green](Reference/annotated.png)

[Measured specification](Reference/spec.json), version 1: 22 landmarks, 16 widths and depths, 21 equipment and surface entries with sizes, bones, materials and drawn colors. The positions were read by hand into [reference.json](reference.json). Each entry is observed, inferred (hidden but implied) or ambiguous. Drawn colors include the painting's shading, so use them as a guide to hue.

| Main size | cm |
|---|---:|
| Crown / eyes / chin above the floor | 202 / 182.5 / 145 |
| Belt top / skirt hem / boot top | 110 / 77 / 51 |
| Shoulders with pauldron | 113 wide |
| Chest | 61 wide, 55 deep |
| Belt | 62 wide, 52.5 deep |
| Boot foot | 44 wide, 56 long |
| Outside of the boots / gap between them | 119 / 31 |

### Must-match features (approved 2026-12-31)

1. Massive hunched upper body on short legs, with the head thrust forward and no visible neck.
2. Roaring face: open mouth, two large lower tusks, small bright yellow eyes under a heavy brow, long yellow-lined ears.
3. Dark iron pauldron on the left shoulder with a pale angled rim and three large spikes.
4. Oversized crescent axe in the right hand with a pale beveled edge, studded dark socket, plain brown handle and faceted pommel.
5. Bare chest and neck, with one brown studded strap crossing the back only.
6. One red band by each elbow above a stepped brown bracer.
7. Wide belt with a square pale buckle, flared leather skirt, long jagged red cloth front and rear, and heavy cuffed boots.

### Conflicts in the drawing

| Conflict | Size | Approved answer |
|---|---|---|
| Head and chin sit higher in profile | 4 cm / 3 cm | Follow the front and rear. **Owner decided 2026-12-31.** |
| Right fist and pommel sit higher in profile, while the axe head stays level | 6 cm / 10 cm | Treat the fist height as pose and raise the arm to the drawn height only when scoring the profile. Use the profile's shorter handle. |
| The rear view has a red cloth. The profile shows none behind the legs. | whole piece | Keep it, hanging close to the legs. |
| The strap is visible only from behind | hidden ends | Start it under the pauldron and tuck it into the belt at the right hip. Keep the front bare. |

The tool also reports the left fist and front cloth. Those are not real conflicts: the bracer and buckle hide the top of each in one view.

These choices limit the best possible profile score. Applying them to the drawing's own outline and comparing with the original gave these estimates:

| Choice | Best possible profile IoU |
|---|---:|
| Everything from the front and rear, rear cloth standing out | 92.6% |
| Proposed answers, but with the longer handle from the front | 95.8% |
| Proposed answers | 96.9% |

The shorter handle costs the front and rear about 1 point each. The profile still has only about 2 points to spare above the 95% minimum.

### Low-poly simplifications (approved 2026-12-31)

- Group the small teeth into short rows. Keep the tusks and fangs separate.
- Show muscles as broad planes, as drawn.
- Close the left fist as one block with finger creases.
- Color the belt holes instead of cutting them.

## Baseline

![Rows: drawing, unlit color, outline difference, wireframe](Baseline/sheet.png)

Rows from top: drawing, model color without lighting, outline difference, wireframe. In the third row gray is shared, red is only in the drawing and blue is only in the model.

| View | Intersection / union (px) | IoU | Minimum |
|---|---:|---:|---:|
| Front | 822,900 / 1,013,271 | 81.21% | 95% |
| Profile | 507,708 / 631,951 | 80.34% | 95% |
| Rear | 818,679 / 1,014,600 | 80.69% | 95% |

[Manifest](Baseline/manifest.json): camera positions, bones, clips, triangles, all 110 separate pieces, and SHA-256 of the master, drawing, FBX and Unreal files.

| | Current unit |
|---|---|
| Height | 202 cm at rest, the approved height |
| Triangles, LOD0 to LOD3 | 2,984 / 1,322 / 674 / 300. The standard infantry range for LOD0 is 6,000–10,000. |
| Skeleton | 21 bones, at most 2 influences per vertex, axe on `axe_r` under `hand_r` |
| Actions | Idle, Walk, Run, Guard, Chop, Hit, Death |
| Export | `scripts/export_armies.py`: bind pose, 30 fps, FBX unit scale, face smoothing, linear vertex colors |
| Game contract | `ASkirmishBattleOrc`: `Battle_Orc`, run speed 189 cm/s, attack `Chop` |

### Differences seen by eye

1. The model has a red collar with a tail at the back. The drawing has a bare neck and chest.
2. The drawing has a brown strap across the back. The model has none.
3. The axe handle is red instead of brown, and the blade is smaller.
4. Each bracer has two red bands and several spikes. The drawing has one wide red band at the elbow and a plain cuff with a single stud in profile.
5. The belt has side studs that are not drawn.
6. In profile the drawn head is taller and fuller at the brow and the back of the neck. The drawn boots are longer at both toe and heel.
7. The legs and boots stand further apart than drawn.
8. The skirt is a row of short points instead of broad overlapping panels, and the cloth stands away from the body in profile.

## How it was measured

- Scale is 202 cm over drawing rows 44 to 706, or 0.30514 cm per pixel, from the [height register](../../../../../docs/images/scale/README.md). It is never refitted per view.
- The floor is row 706. The midpoint between the boots is the shared horizontal origin: columns 446.5, 1038.5 and 1723.
- The master has no pose matching the drawing. The script starts from the rest pose and moves only the arms and axe, in memory. The targets in [review.json](review.json) were read off the drawing by hand. The axe grip was then moved 3.8 cm forward, because the first reading left the handle behind the drawn one. Legs, torso and head keep their rest pose, so part of the difference there may be stance.
- The mask keeps drawing pixels with any channel below 84%. In the last 20 rows a pixel must also be colored, which drops the gray floor shadow. Pale highlights leave gaps of up to 226 pixels, about 0.1% of the outline.
- The three-quarter view has no drawing, so it has no score.

Run from the checkout root. It never saves the master.

```sh
unit=SourceArt/Armies/Orcs_and_Goblins/Battle_Orc
/Applications/Blender.app/Contents/MacOS/Blender -b $unit/Battle_Orc.blend --python-exit-code 1 -P SourceArt/Armies/review.py -- $unit/Rebuild/review.json $unit/Rebuild/Baseline
```

Blender 5.3.1 ran this twice on 2026-12-31 and every output file was identical. The existing `verify_orc.py` passed on a temporary copy and reproduced the checked-in measurements exactly. Unreal was not opened.

The specification comes from a second script, which needs no model:

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/reference.py -- $unit/Rebuild/review.json $unit/Rebuild/reference.json $unit/Rebuild/Reference
```
