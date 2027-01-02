# Settings in review.json

Start from the [Battle Orc file](../../../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/review.json). Stage 1 needs only `drawing`, `height_cm`, `top_row`, `floor_row` and `center_columns`. Distances are in cm, Z up, the character facing -Y, `_r` on its own right (negative X).

| Setting | Meaning |
|---|---|
| `drawing`, `fbx`, `unreal` | Paths from the checkout root. The files are only fingerprinted and never changed. |
| `height_cm`, `top_row`, `floor_row` | Approved height and the drawing rows of its top and floor. They set the only scale. |
| `center_columns` | Drawing column of the midpoint between the boots, per view. In profile, the middle of the boots from heel to toe. |
| `origin_cm` | Where that midpoint sits in the model, as X and Y. It is fixed, so a wrong boot cannot shift the comparison. |
| `weapon` | Start of the weapon mesh's name. The other `_LOD0` mesh is the body. |
| `pose` | Arm and weapon targets that match the drawing. Read them from the drawing, not from the score. |
| `pose_by_view` | Changes to the pose for one view, only for a difference the owner settled |
| `limits` | `iou`, `position_cm`, `size_cm`, `hue_degrees` |
| `figure`, `attacks` | Row in the triangle table, and the attack actions the unit needs |
| `detail_points` | Landmarks the gray rough shape does not have yet |
| `accepted` | Differences the owner accepted, with the date. See [the gates](../../../SourceArt/Armies/Quality_Gates.md#accept-a-difference). |
| `parts` | How to find each equipment item. Names match `spec.json`. |
| `points` | How to find each landmark |
| `slices` | Faces to cut for widths marked `read`, which the outline does not show |
| `keep_until`, `importance` | Stage 6 only: pieces that may not vanish in distance versions, and the ones that matter most |

## Finding parts

On a model built with `shapes.py`, use the name: `{"pieces": ["buckle"]}`. On older joined models combine `bones`, `colors` and ranges `x`, `y`, `z` measured in the rest pose. A face belongs to the first rule that matches it, so put small items before large ones. At most 26 parts. Add `"with": ["other part"]` when the drawn box of a part also covers a neighbor, such as an axe head and its separately colored edge.

A face that no rule matches is reported as an unexpected part. Either it does not belong on the model or a rule is missing.

A landmark is a joint, `{"joint": "calf_r"}`, or a place on some faces: add `"at"` with `top`, `bottom`, `left`, `right`, `front`, `back` or `center`. `left` is the character's left.

## Current limits of the script

It expects one armature, one body mesh and one weapon mesh at `_LOD0`, two-bone arms with the standard bone names and a weapon in the right hand. Mounts, bows and two-handed weapons need more work first. Report that instead of forcing the settings.
