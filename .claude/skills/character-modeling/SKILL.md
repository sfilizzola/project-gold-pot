---
name: character-modeling
description: Models a stylized low-poly army unit in Blender from its measured specification, covering rough shape, body, face, hands, armor, clothing, weapons, colors and triangle budget. Use when building, rebuilding or correcting a 3D character, creature, weapon or piece of equipment for the game.
---

# Character modeling

This covers stages 2a and 2b, the rough shape and finished model, of [the art guide](../../../SourceArt/Armies/Army_Art_Standard.md#2a-rough-shape). Read the [technical settings](../../../SourceArt/Armies/Army_Art_Technical.md) before opening Blender.

Use it together with [`blender-image-to-3d`](../../../SourceArt/Armies/Toolkit.md#use-the-blender-image-to-3d-skill), which has more techniques for heads, hands, necks, armor and mounts. That section says which of its scripts work here and which of its defaults do not apply.

Paths below say `Rebuild/`. A new unit uses `Draft/` instead.

**Needs:** an approved `Rebuild/Reference/spec.json`. Without it, use [character-reference-analysis](../character-reference-analysis/SKILL.md) first.

## Rules

- Work on the copy in `<Unit>/Rebuild/`. The master in the game is read-only until stage 7.
- Take sizes from `spec.json`, not from memory or from the old model. Its `x` and `forward` start at the boots' midpoint: model X = `origin_cm[0]` + x, and model Y = `origin_cm[1]` − forward, with `origin_cm` in `review.json`.
- Model body and weapon in the bind pose, not the drawn pose. Build a weapon straight along its own shaft, then place it on its bone. The checks pose the arms to match the drawing.
- Rebuild the drawing [facet by facet](../../../SourceArt/Armies/Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet). The methods below give the mass; the drawing decides where the faces and edges go.
- Build all geometry in Blender. No generated or downloaded meshes. The one exception is a unit made with [meshy-units](../meshy-units/SKILL.md).
- Keep every part a separate, named, closed piece with one bone where it is rigid. Use the equipment names from `spec.json`.
- Save the modeling script as `Rebuild/build.py`, so a correction is a changed number and not a new model.
- Change only what a failed check or an owner's note points to. Approved parts stay as they are.

## Choose the method by shape

Boxes and cylinders are only a first block-in. Do not leave them as the final shape of anything the drawing makes distinctive.

| Shape | Method |
|---|---|
| Torso, limbs, head mass, boots | `loft` through rings sized from the specification's widths and depths. Put rings at every landmark and change of direction. Rings alone leave an even grid, so for stage 2b move, merge or replace its faces until the edges follow the drawn planes. |
| Blade, ear, shoulder plate | Trace the outline from the view that shows it flattest, undo the tilt, then `plate`. For a pale cutting edge of uneven width, trace the inner line too and `loft` between the two. |
| Buckle or any open frame | `loft` with `closed=True` and the rings carried around the opening. `plate` cannot leave a hole. |
| Spike, tusk, stud | `loft` ending in a ring about 0.3 cm wide. |
| Belt, strap, trim, band | `strap` on the finished body, with enough path points to follow it. |
| Bow, string, horn, tail | `curve_tube` from the skill, then `adopt`. |
| Round or turned part, such as a pommel or ring | `profile_spin` from the skill, then `adopt`. |
| Cloth, skirt, cape | Panels with Solidify, then fitted with Shrinkwrap and a small offset. Overlap them as drawn. |
| Head, or any part with clear drawn planes | `facets`: read the corners off enlarged views, list each plane by its corners and mirror it. Without planes it makes the convex hull, good for a brow or nose. |
| Face and hands | Edit the mesh directly: brow, eye sockets, nose, lips, then teeth and tusks as separate pieces. Sculpt only to find the form, then rebuild it with clean faces. |
| Shoulder, elbow, hip, knee | At least three rings across the joint, following the bend. |
| Scratches, stitching, small dents | Leave out or use face color. This art style has no baked textures. |

`loft`, `facets`, `oval`, `plate`, `strap` and `adopt` are in `SourceArt/Armies/shapes.py`. They set the bone, color attribute and part name. `oval` rings are level; write the points yourself for slanted chest or stomach edges. `strap` has square edges and can come out narrower than planned on a faceted body, so measure it. The end of that file has a working example of each. Apply modifiers before checking.

## Order

1. **Rough shape, gray.** Body masses first, then large equipment, then the gaps between them. Set the front widths, then the profile depths, then the rear placement.
2. Run [reference-validation](../reference-validation/SKILL.md). It needs the whole body, weapon and armature, so start with the skeleton of the current unit or closest body family. Until then measure single parts against `spec.json`. Fix the largest error first, usually height, then stance, body widths, equipment and small parts. Repeat.
3. Have a fresh agent compare it with the drawing. **Owner gate:** rough shape. Stop.
4. **Detail.** Face, hands and grip, armor layers, clothing, small parts.
5. **Color.** One material. Use the `Color` attribute with pigment in RGB and metal in alpha. Drawn colors contain shading, so match the hue and choose the lighter, cleaner value. Keep materials distinct: skin, leather, cloth and metal must not blend from the game camera.
6. **Clean and count.** Follow [Clean the mesh](../../../SourceArt/Armies/Army_Art_Technical.md#clean-the-mesh). `problems()` in `shapes.py` finds open edges, inside-out pieces and empty triangles. Keep to the [triangle ranges](../../../SourceArt/Armies/Army_Art_Technical.md#build-distance-versions). Spend triangles on outline, face, hands, weapon and joints. Remove them from hidden areas and from inside flat planes, never across a drawn edge.
7. Validate again, complete the [detail review](../../../SourceArt/Armies/Army_Art_Standard.md#required-detail-review), have a fresh agent compare it with the drawing and stop at the **owner gate:** finished model.

## When it goes wrong

| Problem | Do |
|---|---|
| The outline passes but it looks wrong | Trust the eye. Compare enlarged crops side by side and check inner shapes, which an outline cannot see. |
| Drawn edges do not show in gray | The edge is in the wrong place or turns too little. On the Battle Orc's head, half the rear edges turned less than 8° and disappeared. Fix the planes. More triangles or color will not help. |
| A fix in one view breaks another | The two views disagree. Look in the specification's conflicts before moving anything again. |
| The same point fails twice | Stop. Keep the best version, say what cannot be reached and offer choices. |
| Over the triangle range | Reduce hidden and flat areas first. Never drop a must-match feature. Ask before dropping a drawn facet. |

**Later stages:** rig, animation, distance versions and Unreal follow stages 3 to 7 of the guide, with the [toolkit's commands](../../../SourceArt/Armies/Toolkit.md#commands).
