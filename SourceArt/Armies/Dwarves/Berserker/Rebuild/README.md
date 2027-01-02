# Dwarven Berserker 01 · rebuild

## Status
Stage: 1, recheck against the new turnaround images
Waiting on you: say when to start. The three new sheets are in `docs/images/units/dwarves/turnarounds`.
Last approved: none under the current standard. The approval of 2b on 2026-12-29 was withdrawn on 2027-01-01.
Skipped gates: none

The owner requested a full rebuild of the Dwarf Small Group axe thrower. Match the approved drawing as closely as possible in every view. The [current unit](../README.md) supplies the game contract. The owner approved the finished model at commit `43c4242` on 2026-12-29. That approval was later withdrawn. Keep revision 04 and its renders: the recheck starts from them.

![Approved front, right side and back](../../../../../docs/images/units/dwarves/turnarounds/berserker-01.png)

## Stage 2b · correction round 3 approved

1. Straighten the hatchet handle. The [isolated hatchet](Previews/Finish04/HatchetReview.png) and [underside of the grip](Previews/Finish04/GripReview.png) show draft 03 above draft 04. The [front and profile](Previews/Finish04/HandsReview.png) show the reference, draft 03 and draft 04 from left to right.

![Straight handle in the hand](Previews/Finish04/Hands.png)

[Blender draft](Berserker.blend) · [Reel](Previews/Finish04/Review.mp4) · [Turnaround](Previews/Finish04/Color.png) · [Overlays](Previews/Finish04/Overlay.png) · [Formation](Previews/Finish04/Formation.png) · [Follow](Previews/Finish04/Follow.png)

Compared the reopened Blender files. Only the shaft, gold cap and steel socket changed. The hand, blade and all six cameras stayed fixed. The cap moved out to clear the palm. Maximum distance from the centers of the cross sections to the straight line through the cap and socket fell from 3.04 cm to less than 0.001 mm. The shaft contacts the palm, thumb and all four fingers. No other body part intersects the weapon in this pose. The low carry still angles the shaft down more than the profile drawing.

| View | Draft 03 | Draft 04 intersection / union | Draft 04 |
|---|---:|---:|---:|
| Front | 95.51% | 193808 / 202989 | 95.48% |
| Profile | 95.63% | 111832 / 117154 | 95.46% |
| Rear | 95.08% | 191712 / 201686 | 95.05% |

## Stage 2b · correction round 2 superseded

[Reel](Previews/Finish03/Review.mp4) · [Drawing beside model](Previews/Finish03/Comparison.png) · [Before and after](Previews/Finish03/FullReview.png) · [Plain shading](Previews/Finish03/Plain.png) · [Overlays](Previews/Finish03/Overlay.png)

The owner accepted the face, beard and markings from draft 02 and flagged two problems. The close-ups show the drawing, draft 02 and draft 03 from left to right.

1. The hatchet was hard to recognize. The [new head](Previews/Finish03/Hatchet.png) has a distinct steel socket, narrow neck, flared blade and a beveled cutting edge. The approved low carry puts the blade lower in profile than drawn. The edge looks darker in side lighting.
2. The shaft appeared outside the hand. The right palm now arches over the shaft. The fingers curl under the wood and the opposing thumb closes against it. [Views from below](Previews/Finish03/Grip.png) show the grip from both ends.

![Hatchet and grip comparison](Previews/Finish03/HandsReview.png)

[Full figure](Previews/Finish03/Color.png) · [Formation](Previews/Finish03/Formation.png) · [Follow camera](Previews/Finish03/Follow.png)

Compared the saved Blender drafts. All six camera transforms match and only the right hand and weapon geometry changed. The 149 cm draft has 9,248 body triangles and 588 weapon triangles. Blender checks found closed, consistently wound shells, positive triangle areas and volumes, no disconnected pieces or self-intersections within individual meshes. The wood overlaps the right palm, thumb and all four fingers. No other body part intersects the weapon. The blade clears the boot cuff by 5.24 cm along X. These checks cover only the static grip. The throw, release and rearm remain untested.

| View | Draft 02 | Draft 03 intersection / union | Draft 03 |
|---|---:|---:|---:|
| Front | 95.16% | 193836 / 202953 | 95.51% |
| Profile | 95.98% | 111939 / 117049 | 95.63% |
| Rear | 95.09% | 191739 / 201651 | 95.08% |

## Stage 2b · correction round 1 superseded

[Reel](Previews/Finish02/Review.mp4) · [Full comparison](Previews/Finish02/Comparison.png) · [Before and after](Previews/Finish02/FullReview.png) · [Plain shading](Previews/Finish02/Plain.png) · [Overlays](Previews/Finish02/Overlay.png)

The owner requested a closer likeness after draft 01. Each close-up below shows the drawing, draft 01 and draft 02 from left to right.

1. [Eyes and brows](Previews/Finish02/FacesReview.png). Recessed the sockets, reduced eye projection and kept the iris visible from the side. The lids are still more angular than drawn.
2. [Nose and ears](Previews/Finish02/FacesReview.png). Rounded the bridge and tip and shaped the rim around a recessed ear bowl. The ear opening remains rounder in profile.
3. [Beard and crest](Previews/Finish02/FacesReview.png). Gave the beard a central ridge, narrowed the mouth and cut grooves into the crest. The [three-quarter view](Previews/Finish02/ThreeQuarter.png) shows a sharper chin point and a flatter moustache than the drawing.
4. [Shoulder bands](Previews/Finish02/ShouldersReview.png). Extended the blue corners onto the front and back. The top strip is thinner and the side has an extra turn.
5. [Hatchet](Previews/Finish02/HandsReview.png). Reshaped the haft so the gold cap clears the fist in profile. The approved low carry puts the blade below the drawing in profile.

![Revised turnaround](Previews/Finish02/Color.png)

[Formation](Previews/Finish02/Formation.png) · [Follow camera](Previews/Finish02/Follow.png). Camera transforms and framing match draft 01. The torso, hands, cuffs, studs, waist, buckle, tabs, legs, boots and blade retained their vertex positions. The beard, crest, face, shoulders and handle changed locally. The model remains 149 cm tall.

| View | Draft 01 | Draft 02 intersection / union | Draft 02 |
|---|---:|---:|---:|
| Front | 95.15% | 192976 / 202792 | 95.16% |
| Profile | 95.61% | 111744 / 116421 | 95.98% |
| Rear | 95.14% | 191248 / 201125 | 95.09% |

Reopened the draft in Blender 5.3.1 and rendered all three masks again. The same 95% threshold and alignment apply. IoU measures outlines only. The body has 8,824 triangles and the weapon has 252. All 81 pieces had Color data, closed shells, consistent winding and positive triangle areas and volumes. No loose pieces or self-intersections within individual meshes were found. Separate shells overlap at attachments. The weapon touches only the right hand and clears the boot cuff by 5.31 cm along X in this pose. Rig, animation and Unreal checks remain pending.

## Stage 2b · draft 01 superseded

[Reel](Previews/Finish01/Review.mp4) · [Drawing beside model](Previews/Finish01/Comparison.png) · [Plain shading](Previews/Finish01/Plain.png) · [Overlays](Previews/Finish01/Overlay.png)

![Color views](Previews/Finish01/Color.png)

| Stage 1 feature | Visual review |
|---|---|
| Bare torso and wide stance | Proportions match. The [chest and shoulders](Previews/Finish01/Shoulders.png) have sharper planes. |
| Upright orange crest | Fan and height match. The [front and profile](Previews/Finish01/Faces.png) show a flatter rim and fewer segments. |
| Angry expression | Partial match. Eyes are more exposed in profile. The nose and ears are more angular and the mouth is wider. |
| Moustache and solid beard | Split and chin point match. The [three-quarter view](Previews/Finish01/ThreeQuarter.png) shows a more pronounced central lock. |
| Blue markings, studs and diamond buckle | Colors and placement match. The upper turns of the blue bands differ from the drawing. |
| Leather, boots and hatchet | The [grip and blade](Previews/Finish01/Hands.png) show the approved low carry with a forward and downward edge. The gold heel is hidden by the fist. The free fingers read as a group. |

[Formation](Previews/Finish01/Formation.png) · [Follow camera](Previews/Finish01/Follow.png). The crest and shoulder bands stand out from the Warriors. The blade is small against the floor.

Reopened in Blender 5.3.1 and rendered with the same scale, camera alignment and mask rules as revision 02. Studs, crest taper, individual fingers and weapon details change the outline slightly. Height remains 149 cm. All three raw ratios clear 95%.

| View | Approved rough | Intersection / union | Finished draft |
|---|---:|---:|---:|
| Front | 95.72% | 192959 / 202805 | 95.15% |
| Profile | 96.10% | 111415 / 116536 | 95.61% |
| Rear | 95.16% | 191308 / 201078 | 95.14% |

The body has 7,716 triangles and the hatchet has 68. All 83 pieces use one material with Color RGB for pigment and alpha for metal. No texture UVs. Blender checks found closed, consistently wound shells, positive triangle areas and volumes, no isolated pieces and no self-intersections within individual pieces. Separate pieces overlap at joints and attachments. Only the gripping hand intersects the weapon. The blade clears the boot cuff by 5.31 cm along X. The weapon pivot is at the right grip. No rig, movement or engine checks yet.

## Stage 2a · revision 02 approved 2026-12-29

The owner approved the rough silhouette and proportions at commit ed93b45. The following views and measurements preserve that baseline.

[Six-camera reel](Previews/Review.mp4) · [Drawing beside model](Previews/Comparison.png) · [Gray views](Previews/Clay.png)

![50% overlays with a dark outline around the model](Previews/Overlay.png)

![Between two Dwarf Warriors](Previews/Formation.png)

![Follow camera](Previews/Follow.png)

Open the draft and press Space to cycle through the static cameras. Front starts at 1, right profile at 31, rear at 61, three-quarter at 91, formation at 121 and follow at 151. The two flanking figures are static copies from frame 1 of the Warrior master. Follow approximates the lone camera at 15° down and 87° horizontal field of view. The center stays clear. The axe is visible but foreshortened below the fist from behind.

Reopened in Blender 5.3.1. The 42 body and equipment pieces span 149 cm from sole to crest. The blade clears the right boot cuff by at least 4.46 cm along X in this pose. All six markers switched cameras. The review reel rendered through frame 180.

The overlays use the same scale of 684 pixels per 149 cm, centered at source x 451, 1048 and 1716. Each view must reach 95% silhouette intersection over union (IoU). This compares the render alpha above 50% to drawing pixels with any channel below 84% brightness through row 700. Shadows affect the estimate. It measures outlines only.

### Correction 1 · at least 95% in every view

The owner rejected [draft 01](Previews/Overlay01.png). In [draft 02](Previews/Overlay.png) the arms, waist, hands, thighs and boots follow the drawn contours more closely. The split tabs and buckle now have rough geometry. The hatchet keeps the approved low carry. Height, scale, camera alignment and reference masks stayed fixed. Reopening the saved draft and rendering again gave these results.

| View | Draft 01 | Draft 02 intersection / union in pixels | Draft 02 |
|---|---:|---:|---:|
| Front | 93.56% | 194055 / 202730 | 95.72% |
| Profile | 92.27% | 112244 / 116797 | 96.10% |
| Rear | 91.94% | 191827 / 201574 | 95.16% |

The approved low carry puts the blade lower and closer to the shin in profile. The crest has a flatter top, the free fingers are grouped and the leather tabs have visible seams. Shoulder and elbow masses visibly overlap. This baseline predates the eyes, mouth, tattoos, buckle relief, studs and color. No rig or Unreal changes.

## Stage 1 · approved 2026-12-29

The owner approved all six features, interpretations and simplifications below. No gates skipped.

## Six features to match

1. Broad bare back and chest, warm peach skin, massive rounded deltoids, narrow waist and short legs planted wide.
2. Shaved scalp with a vivid orange upright mohawk, narrow head-on and fanning back to the nape in profile.
3. Low angled orange brows, small deep-set eyes, broad projecting nose, exposed ears and a tense, slightly open mouth with visible teeth.
4. Split sweeping moustache framing the mouth and one solid orange beard with a crisp central ridge and short point over the chest.
5. Wide blue angular bands wrapping both shoulders, brown leather cuffs with round gold studs and a broad belt with a hollow gold diamond around a smaller diamond.
6. Layered brown trousers, split central leather tabs front and rear, wide cuffed boots and a single short wooden hatchet with a gold butt and flared silver edge in the right fist. Left hand loosely curled.

## Drawing measurements

Approximate pixels on the original 2172 × 724 sheet, with y measured down from the top. All three views share a sole line near y 700 and crest top near y 16. Align the soles and keep one scale. Use 149 cm including hair provisionally to preserve the current overall height. The drawing supplies no physical dimensions.

| Landmark | Guide |
|---|---|
| Skull and crest | Scalp near y 69 in profile, about 631 px of body plus 53 px of crest above the skull. Roughly 137 cm plus 12 cm. |
| Eyes and chin | Eyes y 130. Chin hidden under beard, estimate y 205–215 from lower lip at 190. Visible beard tip y 275. |
| Shoulders | Outer deltoids x 270–630 near y 260 in front, about 360 px across. |
| Belt | y 350–394, buckle center near (451, 380). |
| Knees | Hidden by trousers, estimate y 520 between the lower fold and boot tops at 540. |
| Hands | Right grip near (235, 470) front, (1020, 470) side and (1915, 465) rear. Free palm near (660, 450) front. |

## Where the views disagree

- The front and rear show a steeply dropped axe. The profile shows an almost horizontal handle. Use the front and rear for the low carry and the profile for shaft length, gold end cap and blade shape. Keep the edge forward and the axe clear of the boot. A single rigid axe will miss the profile tilt.
- The blue zigzags turn at different points in each view. Match the front corners and rear endpoints, then connect them around each shoulder using the profile for band width. Mirror the hidden left side.
- The beard conceals the chin and the profile hides the far limbs. Use the profile for beard projection and crest sweep, the front for beard width and stance, and the back for the taper at the nape and the rear tabs. Keep both feet on the same plane.

## Low-poly treatment

Keep the silhouette, brow planes, mouth opening, moustache gap, thumb around the grip, buckle relief and blade bevel in geometry. Group teeth into short rows, reduce finger creases and muscle transitions to broad planes, and use face colors for the blue markings. Preserve the visible spacing of the studs.

## Compatibility to check later

Keep −Y forward, the Warrior bind and separate right-hand hatchet on axe_r as targets. Preserve Idle, Walk, Run, Guard, Chop, Throw, Hit and Death. Throw currently releases on Blender frame 16, hides the held axe on 17–30 and restores it on 31. Rigging, movement, distance meshes and engine checks remain pending for the rebuild.
