# Skeleton Archer 03 · fractured skull and high scarf

## Status
Stage: 2a, rough shape
Waiting on you: approve silhouette and proportions, and decide how to treat the back view
Last approved: drawing review, 2027-01-01
Skipped gates: none

Draft. Built as a trial of the `blender-image-to-3d` skill, inside the [army art standard](../../Army_Art_Standard.md).

## Rough shape

Master: `Draft/Skeleton_Archer_03.blend`, written by `Draft/build_blockout.py`; `Draft/render_blockout.py` makes the gray renders.

| View | IoU | Gate (95%) |
|---|---:|---|
| Front | 95.3% | pass |
| Profile | 96.7% | pass |
| Rear | 71.3% | **fail** |

Method: the skill's `world_gate.py` (camera fixed to the drawing's pixel window, nothing re-centred), run from a copy with its camera moved out for centimetre units. Front axis column 176.5, side 150, rear 243, ground row 754, 0.2384 cm/px. Masks: pixels more than 40 from white (sum of RGB), with the pale contact shadow under the soles dropped. Cross-sections are traced from the front and profile drawings, then snapped to the drawn edge within 6 px (1.4 cm).

Why the rear fails: the front and rear drawings do not mirror each other. At their best alignment they overlap only about 73%; the rear shows the bow about 22 px (5 cm) further out, and the arms and quiver differ too. Moving just the drawn bow side in by 22 px would give 82%.

Evidence: [overlays](Draft/Previews/overlays.png) · [front](Draft/Previews/compare_front.png) · [profile](Draft/Previews/compare_side.png) · [rear](Draft/Previews/compare_back.png) · [angled views](Draft/Previews/turnaround.png) · [formation](Draft/Previews/formation.png) (Ranger 02, Goblin Spearman) · [follow view](Draft/Previews/follow.png)

Known defects, for the finished model: ribcage is a solid mass without gaps between ribs; no toes or fingers; faint ridges from the snapping; 14,268 triangles, over the 6,000–10,000 budget; parts are separate and unwelded.

## References

| File in `ref/` | Source sheet in `docs/images/units/undead/turnarounds/` | Guides |
|---|---|---|
| `turn_front/side/back.png` | `skeleton-archer-03.png` | Proportions, held pose, overlays |
| `det_front/side/back.png` | `skeleton-archer-03-detached.png` | Body with arms out, open hands, bow and arrow shapes |
| `head_sheet.png` | `skeleton-archer-03-head.png` | Skull, crack, eyes, teeth, scarf |

[The roster drawing](../../../../docs/images/units/undead/skeleton-archer.png) shows variant 01 (no crack, looser cowl). Use it only for the faceted style.

## Measurements

Height 175 cm to the top of the skull ([height register](../../../../docs/images/scale/README.md)). On `turn_front.png` the skull top is at y 20 and the soles at y 754 (4.19 px/cm). Landmarks other than those two are read by eye, about ±1 cm.

| Landmark | y px | Height cm |
|---|---:|---:|
| Eye line | 90 | 158 |
| Chin | 148 | 145 |
| Shoulder joints | 205 | 131 |
| Bow grip (left hand) | 292 | 110 |
| Pelvis crest | 318 | 104 |
| Arrow grip (right hand) | 425 | 79 |
| Knees | 525 | 55 |
| Ankles | 690 | 15 |

## Must-match features

1. Forked crack from the crown down to the brow above the right eye.
2. Narrow glowing mint eyes under a heavy angled brow, and one missing front tooth.
3. Close-wrapped, two-fold dark teal scarf with a point at the front. No hood.
4. Open ribcage, bare spine and pelvis, thin limbs with knobbed joints, large bare feet.
5. Brown quiver on the back rising over the right shoulder, four pale-fletched arrows, diagonal chest strap.
6. Studded brown bracer on each forearm, ragged teal cloth behind the hips.
7. Tall dark recurve bow with one string in the left hand, one loose arrow point down in the right.

## Where the views disagree, and the proposed answer

| Disagreement | Proposal |
|---|---|
| The bow shows its full curve in both the front and the side view. | Resolved in the rough shape: one flat bow held at about 45°, deeper than drawn on the detached sheet, matches both. |
| The crack ends high at the back in one head view and lower, near ear height, in others. | Follow the back view: it runs down to the left rear. |
| The missing tooth shows from the front but not in the view from below. | Keep the gap. |
| The turnaround holds the gear with arms down; the detached sheet has arms out. | Model and bind from the detached pose; pose to the turnaround for overlays. |

## Simplifications

Flat facets and solid vertex colors only. Rivets as small raised shapes. Crack as a thin inset strip. Feathers as flat vanes. Fingers in sections, no bone surface texture.

## Decided by the art standard, not by the skill's defaults

Centimeters (scale 0.01), one shared material with a face-corner `Color` attribute, four distance levels, standard infantry budget (6,000–10,000 triangles up close). The skill's texture baking and GLB export do not apply.
