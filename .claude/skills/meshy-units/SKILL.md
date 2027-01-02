---
name: meshy-units
description: Generates army unit models and textures with Meshy from the approved drawings and saves each as a new _Meshy.blend. Use when asked to generate, model or texture units with Meshy, whether named units or the unapproved units of an army. Not for modeling by hand in Blender.
---

# Meshy units

Meshy models and textures; this skill stops at a Blender file the owner has seen. Run from the checkout root.

## Where the images are

Every unit that needs a model has its own folder, `docs/images/units/meshy/<army>/<unit>/`, with `front`, `left`, `back`, `right`, `top` and `bottom` PNGs. **Always look for Meshy's input images there**, and nowhere else. If a unit's folder or a view is missing, say so and stop.

## 1. Pick and price

```sh
python3 .claude/skills/meshy-units/meshy_units.py Dwarves/Commander "Warrior 01"
python3 .claude/skills/meshy-units/meshy_units.py --army elves --unapproved
```

Armies: `dwarves`, `elves`, `humans`, `orcs-goblins`, `undead`. A name without its number means every variant. `status` is `new`, `has_meshy` or `in_game`; `--unapproved` keeps only `new`.

Get the balance with `meshy_check_balance` (add `monthly_credits` and `permanent_credits`; `balance` can lag) and pass it as `--balance`.

## 2. Ask

Show each unit, its status, the total credits (30 each) and the balance. **Wait for a clear yes before any paid call.** If `enough` is false, say so and stop. Point out any `has_meshy` or `in_game` unit: the owner may not mean to pay for it.

## 3. Generate, one unit at a time

First read [the task log](../../../SourceArt/Armies/meshy_tasks.md) and `meshy_list_tasks`. If the unit already has a paid task, use it instead of paying again. Meshy lists tasks as "Untitled": for one missing from the log, compare its thumbnail or ask the owner, and never submit while it may be this unit's. Otherwise call `meshy_multi_image_to_3d` with:

| Setting | Value |
|---|---|
| `file_paths` | the unit's `views`, in the order given |
| `ai_model` | `meshy-7.1` |
| `texture_model` | `meshy-7` |
| `texture_resolution` | `2k` |
| `enable_pbr` | `true` |
| `should_remesh` | `true` |
| `target_polycount` | `9000` |
| `target_formats` | `["glb"]` |

**Add the unit and task id to the task log before doing anything else**, and add the saved file once imported. Then `meshy_get_task_status`, and `meshy_download_model` (`format` `glb`, `save_to` a temporary folder).

## 4. Import

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 \
  -P .claude/skills/meshy-units/import_unit.py -- \
  <glb> <out> <temporary>/sheet.png <front.png> <left.png> <back.png>
```

Use the unit's `out` and `views`. It never overwrites a file.

## 5. Report and stop

Look at `sheet.png` (drawings above, model below) and show it. Report triangles, credits spent, balance and visible faults: missing or fused gear, merged parts, lost details. The drawings move loose gear to the right in every view, while the model keeps it in one place; that is not a fault.

Any triangle count under the [table](../../../SourceArt/Armies/Army_Art_Technical.md#build-distance-versions) is fine.

**After the last unit of the approved request, stop for the owner's review.** Do not retry, scale, rig, separate parts or import into Unreal. A retry costs 30 credits and needs a new yes.
