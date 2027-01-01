# Skeleton Archer 03 · fractured skull and high scarf

## Status
Stage: 2b, finished model
Waiting on you: approve the finished likeness, colors and equipment
Last approved: rough shape, 2027-01-01 (silhouette and proportions; front and profile drawings rule)
Skipped gates: the 95% rear overlap, waived by the owner because the rear drawing does not mirror the front

Draft. Built as a trial of the `blender-image-to-3d` skill, inside the [army art standard](../../Army_Art_Standard.md).

## Finished model

Master: `Draft/Skeleton_Archer_03.blend`, written by `Draft/build_model.py`; `Draft/render_model.py` makes the renders. `python3 Draft/review.py` (needs Pillow and numpy) rebuilds, scores and writes every sheet below.

9,776 triangles (budget 6,000–10,000), 175.0 cm, one material with a `Color` attribute, body, bow, string and arrow as separate meshes.

| View | IoU | Gate (95%) |
|---|---:|---|
| Front | 95.02% | pass, barely |
| Profile | 95.12% | pass, barely |
| Rear | 71.5% | waived |

Method: the skill's `world_gate.py` with its camera moved out for centimetre units, camera fixed to the drawing's pixel window. Front axis column 176.5, side 150, rear 243, ground row 754, 0.2384 cm/px. Masks: pixels more than 40 from white (sum of RGB), without the contact shadow under the soles.

Evidence: [overlays](Draft/Previews/overlays.png) · color [front](Draft/Previews/color_front.png), [profile](Draft/Previews/color_side.png), [rear](Draft/Previews/color_back.png) · [angled views](Draft/Previews/turnaround.png) · [formation](Draft/Previews/formation.png) · [follow view](Draft/Previews/follow.png)

| Detail | Drawing beside model | Differences |
|---|---|---|
| Face (must-match 1, 2) | [front](Draft/Previews/detail_head.png), [three-quarter](Draft/Previews/detail_angles.png) | Skull is smoother: no cheekbones or separate jaw line. Eyes are flat, less recessed. |
| Scarf (3) | [front](Draft/Previews/detail_head.png) | Folds read as strips laid on, not wrapped cloth. |
| Ribs, feet (4) | [chest](Draft/Previews/detail_chest.png), [feet](Draft/Previews/detail_feet.png) | Ribs are simple bars; gaps are narrower than drawn from behind. |
| Quiver, strap (5) | [quiver](Draft/Previews/detail_quiver.png), [rear](Draft/Previews/color_back.png) | Quiver tapers, the drawing's is a straight tube. Fletching is four rounded blobs, not flat vanes. |
| Bracers, hands (6) | [arrow hand](Draft/Previews/detail_hand_arrow.png), [bow hand](Draft/Previews/detail_hand_bow.png) | Fewer studs visible on the bow arm; fingers are straighter than drawn. |
| Weapons (7) | [two angles](Draft/Previews/detail_angles.png) | Arrow in hand has one vane shape only. |

Also: parts are separate shells inside each mesh, and faint horizontal bands show on the skull and limbs.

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
