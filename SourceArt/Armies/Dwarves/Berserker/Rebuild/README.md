# Dwarven Berserker 01 · Stage 2a draft 01

The owner requested a full rebuild of the Dwarf Small Group axe thrower. Match the approved drawing as closely as possible in every view. The [current unit](../README.md) supplies the game contract. Its shape and motion are open to revision.

![Approved front, right side and back](../../../../../docs/images/units/dwarves/turnarounds/berserker-01.png)

## Rough shape · awaiting owner approval

[Blender draft](Berserker.blend) · [Six-camera reel](Previews/Review.mp4) · [Drawing beside model](Previews/Comparison.png) · [Gray views](Previews/Clay.png)

![50% overlays with a dark outline around the model](Previews/Overlay.png)

![Between two Dwarf Warriors](Previews/Formation.png)

![Follow camera](Previews/Follow.png)

Open the draft and press Space to cycle through the static cameras. Front starts at 1, right profile at 31, rear at 61, three-quarter at 91, formation at 121 and follow at 151. The two flanking figures are static copies from frame 1 of the Warrior master. Follow approximates the lone camera at 15° down and 87° horizontal field of view. The center stays clear. The axe is visible but foreshortened below the fist from behind.

Reopened in Blender 5.3.1. The 37 body and equipment pieces span 149 cm from sole to crest. The blade clears the right boot cuff by at least 2.38 cm along X in this pose. All six markers switched cameras. The 180-frame review reel reopened and the follow shot decoded.

The overlays use the same scale of 684 pixels per 149 cm, centered at source x 451, 1048 and 1716. Approximate silhouette intersection over union was 93.6% front, 92.3% profile and 91.9% back. This compares the render alpha above 50% to drawing pixels with any channel below 84% brightness through row 700. Shadows affect the estimate. It measures outlines only.

The approved low carry puts the blade lower and closer to the shin in profile. The crest has a flatter top, the free fingers are grouped and the leather tabs still have solid ends. Shoulder and elbow masses visibly overlap. Eyes, mouth, tattoos, buckle, studs and color are pending Stage 2b. No rig or Unreal changes.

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

Keep −Y forward, the Warrior bind and separate right-hand hatchet on axe_r as targets. Preserve Idle, Walk, Run, Guard, Chop, Throw, Hit and Death. Throw currently releases on Blender frame 16, hides the held axe on 17–30 and restores it on 31. Rig, materials, movement, distance meshes and engine checks remain pending for the rebuild.
