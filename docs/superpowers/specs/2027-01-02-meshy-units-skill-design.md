# Meshy unit skill

Status: approved by the owner on 2027-01-02.

## Intent

Meshy models and textures units much faster than our agents. A project skill hands that part to Meshy; agents take over from the Blender file.

Requests name units or a set: "Dwarf Commander and Warrior 01", "unapproved Elves".

## Approaches

| Approach | Credits | Trade-off |
|---|---:|---|
| Owner generates in the web editor | 40 | Known result, manual for every unit |
| **Chosen:** skill generates from several views | 30 | Hands-off |
| Skill generates from the front view | 15 | Meshy guesses the back |

Trial, 2027-01-02: the Dwarf Commander from front, left and back cost 30 credits, took about a minute and came out at 5,000 triangles. Likeness was good. The loose great axe stayed clear of the body but is part of the same mesh. Surfaces are smoother than the drawing.

## What the skill does

1. Resolves the request to unit folders in `docs/images/units/meshy/`.
2. Lists the units and the total cost, checks the balance and waits for a yes before spending.
3. Per unit, calls Meshy multi-image with `front`, `left`, `back`: `meshy-7.1`, texture `meshy-7` at 2K with PBR, remesh to 9,000 triangles.
4. Imports the result into a new `SourceArt/Armies/<Army>/<Unit>/<Unit>_Meshy.blend` with textures packed. Never overwrites a file.
5. Renders front, side and back beside the drawings and reports triangles, credits and visible faults.
6. Stops for the owner's review. A failed or rejected unit is not retried without a yes.

"Unapproved" means a drawn unit with no `_Meshy.blend` and no model in the game. The list in step 2 lets the owner correct it.

## Triangles

The table in `SourceArt/Armies/Army_Art_Technical.md` stays as a reference. Any count below a figure's close-view range is acceptable: a 5,000-triangle Commander passes and is not regenerated or subdivided to reach 16,000. The skill asks Meshy for 9,000, under the owner's 10,000 for web models.

## Rule changes

- `Army_Art_Standard.md`: allow Meshy models and textures made from approved drawings. Ready-made animations and motion capture stay banned.
- `Army_Art_Technical.md`: a Meshy unit uses one textured material in place of face colors.

## Not included

- Separating weapons, scaling, rigging, animation, distance versions.
- Unreal import of textured units. Today's import expects face colors, so this needs its own change.
- Replacing models already in the game.

## Left to the builder

Render setup, script layout and how several units are queued.
