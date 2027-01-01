# Skeleton Archer 03 · fractured skull and high scarf

## Status
Stage: 1, drawing
Waiting on you: approve the must-match features and the answers to the disagreements
Last approved: drawing (turnaround sheet), 2026-12-28
Skipped gates: none

Draft. No model yet. Built as a trial of the `blender-image-to-3d` skill, inside the [army art standard](../../Army_Art_Standard.md).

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
| The bow shows its full curve in both the front and the side view, which one straight bow cannot do. | Take its shape from the detached sheet and turn it about 45° in the hand, so both views read. Front and side overlays will each be slightly narrower than the drawn curve. |
| The crack ends high at the back in one head view and lower, near ear height, in others. | Follow the back view: it runs down to the left rear. |
| The missing tooth shows from the front but not in the view from below. | Keep the gap. |
| The turnaround holds the gear with arms down; the detached sheet has arms out. | Model and bind from the detached pose; pose to the turnaround for overlays. |

## Simplifications

Flat facets and solid vertex colors only. Rivets as small raised shapes. Crack as a thin inset strip. Feathers as flat vanes. Fingers in sections, no bone surface texture.

## Decided by the art standard, not by the skill's defaults

Centimeters (scale 0.01), one shared material with a face-corner `Color` attribute, four distance levels, standard infantry budget (6,000–10,000 triangles up close). The skill's texture baking and GLB export do not apply.
