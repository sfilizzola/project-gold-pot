# Meshy Unit Skill Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A project skill that turns named or unapproved units into textured `_meshy.blend` files from their approved drawings.

**Architecture:** One stdlib script picks units, paths and cost; one Blender script imports a downloaded GLB and builds a comparison sheet; `SKILL.md` has the agent call the Meshy MCP between them.

**Tech Stack:** Python 3 `unittest`, Blender 5.3.1 (`/Applications/Blender.app/Contents/MacOS/Blender`), Meshy MCP.

**Spec:** [../specs/2027-01-02-meshy-units-skill-design.md](../specs/2027-01-02-meshy-units-skill-design.md)

## Global Constraints

- Work in `worktrees/meshy-units` on `feature/meshy-units`, made from `dev` as AGENTS.md says. Use `/ponytail:ponytail` for code.
- Meshy call: multi-image, views `front`, `left`, `back`; `ai_model` `meshy-7.1`; `texture_model` `meshy-7`; `texture_resolution` `2k`; `enable_pbr` true; `should_remesh` true; `target_polycount` 9000; `target_formats` `["glb"]`.
- 30 credits per unit. Nothing is spent before the owner says yes, including retries.
- Never overwrite a file. Output is `SourceArt/Armies/<Army>/<Unit>/<Name>_meshy.blend`.
- The triangle table is a reference with no minimum.
- No implementation step calls a paid Meshy tool.

## Review Focus

- A misspelled unit must stop with an error before any spending.
- A unit missing one of its three views must be refused before spending.
- The same unit named twice must be generated and billed once.
- A balance below the total must be reported before the first task.
- An interrupted run must not pay twice: look up the existing Meshy task before submitting again.

---

### Task 1: Unit selection

**Files:**
- Create: `.claude/skills/meshy-units/meshy_units.py`
- Test: `scripts/tests/test_meshy_units.py`

**Interfaces:**
- Produces: `resolve(root: Path, names: list[str], army: str | None, unapproved: bool) -> list[dict]` with keys `army`, `unit` (drawing slug), `status` (`"new"`, `"has_meshy"`, `"in_game"`), `views` (three paths, front, left, back), `out` (path). Raises `ValueError`.
- Produces CLI: `python3 meshy_units.py [names...] [--army SLUG] [--unapproved] [--balance N]`, printing JSON `{units, count, credits, enough}`; `enough` is null without `--balance`; errors exit 2 with the message on stderr.

Rules:
- Drawings are `docs/images/units/meshy/<army>/<slug>/`. Army folders: `dwarves→Dwarves`, `elves→Elves`, `humans→Humans`, `orcs-goblins→Orcs_and_Goblins`, `undead→Undead`.
- `Name` is the slug in title case with underscores (`goblin-spearman-03` → `Goblin_Spearman_03`). `Base` is `Name` without a trailing number. The unit folder is `Name` if it exists, else `Base`.
- `in_game`: the unit folder holds `<folder>.blend`. `has_meshy`: it holds `<Name>_meshy*.blend`, compared without case. `has_meshy` wins.
- A name is `slug` or `army/slug`; case, spaces and underscores are normalized. A name without its number selects every variant. A bare name found in two armies is an error.
- `unapproved` keeps only `new`. Named units are kept whatever their status.
- `out` is `<Name>_meshy.blend`, then `_meshy_2.blend`, `_meshy_3.blend`.

- [ ] **Step 1: Write the failing tests** on a temporary tree (empty files are enough):

```python
def test_named_unit(self):
    [u] = resolve(root, ["Dwarves/Commander"], None, False)
    self.assertEqual((u["unit"], u["status"]), ("commander", "in_game"))
    self.assertEqual([Path(v).name for v in u["views"]], ["front.png", "left.png", "back.png"])
    self.assertTrue(u["out"].endswith("Dwarves/Commander/Commander_meshy.blend"))

def test_unnumbered_name_selects_variants_once(self):
    got = resolve(root, ["warrior", "Warrior 01"], None, False)
    self.assertEqual([u["unit"] for u in got], ["warrior-01", "warrior-02"])

def test_unapproved_skips_in_game_and_has_meshy(self):
    got = resolve(root, [], "elves", True)   # ent has ENT_meshy.blend, oak-sentinel-01 is new
    self.assertEqual([u["unit"] for u in got], ["oak-sentinel-01"])

def test_existing_meshy_file_is_not_reused(self):
    [u] = resolve(root, ["ent"], None, False)
    self.assertTrue(u["out"].endswith("Ent_meshy_2.blend"))

def test_unknown_name(self):
    with self.assertRaisesRegex(ValueError, "comander"):
        resolve(root, ["comander"], None, False)

def test_missing_view(self):             # back.png deleted
    with self.assertRaisesRegex(ValueError, "back.png"):
        resolve(root, ["commander"], None, False)

def test_cli_cost_and_balance(self):     # subprocess, --root <tree>
    self.assertEqual((out["count"], out["credits"], out["enough"]), (2, 60, False))  # --balance 59

def test_cli_nothing_selected(self):
    self.assertEqual((out["count"], out["credits"]), (0, 0))
```

The CLI also takes `--root`, defaulting to the checkout holding the script.

- [ ] **Step 2: Run** `python3 -m unittest scripts/tests/test_meshy_units.py`. Expected: FAIL, module not found.
- [ ] **Step 3: Implement** `meshy_units.py`.
- [ ] **Step 4: Run** the same command. Expected: OK. Then `python3 .claude/skills/meshy-units/meshy_units.py --army dwarves --unapproved` on the real tree prints valid JSON.
- [ ] **Step 5: Commit** `Pick units and cost for Meshy generation`.

### Task 2: Import and comparison sheet

**Files:**
- Create: `.claude/skills/meshy-units/import_unit.py`
- Test: `scripts/tests/test_meshy_import.py`

**Interfaces:**
- Produces: `Blender -b --factory-startup --python-exit-code 1 -P import_unit.py -- <glb> <out.blend> <sheet.png> <front.png> <left.png> <back.png>`. Prints `TRIS <n>`. Non-zero exit if `out.blend` exists.

Behavior:
- Empty scene, import the GLB, pack textures, set every 3D viewport to Material Preview, save to `out.blend` (creating its folder).
- Render front, left and back orthographic views with camera yaw 0, 270 and 180 degrees, Workbench, flat light, texture color, Standard view transform.
- `sheet.png` is the three drawings on the top row and the three renders below, made with `bpy.data.images` and NumPy.

- [ ] **Step 1: Write the failing test.** It makes a cube GLB with Blender, runs the script, and asserts: exit 0; `out.blend` and `sheet.png` exist; stdout has `TRIS 12`; a second run exits non-zero and leaves the file's bytes unchanged. Skip if Blender is not installed.
- [ ] **Step 2: Run** `python3 -m unittest scripts/tests/test_meshy_import.py`. Expected: FAIL, script not found.
- [ ] **Step 3: Implement** `import_unit.py`.
- [ ] **Step 4: Run** the same command. Expected: OK.
- [ ] **Step 5: Check on the trial unit, free:** download task `01a2d754-9a60-77fc-91b7-1b834d3daa59` with `meshy_download_model` to a temporary folder, import it to a temporary `.blend` with the Commander drawings, and open `sheet.png`. Each render faces the same way as the drawing above it.
- [ ] **Step 6: Commit** `Import a Meshy model and compare it with its drawing`.

### Task 3: The skill and the rules

**Files:**
- Create: `.claude/skills/meshy-units/SKILL.md`
- Modify: `AGENTS.md` (skill list in the 3D character paragraph)
- Modify: `SourceArt/Armies/Army_Art_Standard.md:20`, `SourceArt/Armies/Army_Art_Technical.md:21`
- Modify: `.claude/skills/character-modeling/SKILL.md` ("Build all geometry in Blender" rule), `docs/current-state.md`

**Interfaces:**
- Consumes: both commands from Tasks 1 and 2.

- [ ] **Step 1: Write `SKILL.md`.** Front matter `name: meshy-units`; description says to use it to generate unit models and textures with Meshy, for named units or unapproved units of an army. Body, in order:
  1. Run `meshy_units.py`, then `meshy_check_balance`.
  2. Show each unit, its status, the total credits and the balance. Wait for a yes. Stop if the balance is short.
  3. Per unit, check `meshy_list_tasks` for an unfinished or undownloaded task from this request, else call `meshy_multi_image_to_3d` with the Global Constraints values. Note the task id.
  4. `meshy_get_task_status`, `meshy_download_model` (GLB, temporary folder), then `import_unit.py`.
  5. Show the sheet; report triangles, credits spent, balance and visible faults (parts merged, missing or fused gear, softened facets).
  6. Stop for review. No retry, scaling, rigging, part separation or Unreal import.
- [ ] **Step 2: Change the rules.**
  - Standard line 20: agents build models and animations in Blender, except that units made with the `meshy-units` skill may use Meshy models and textures generated from approved drawings. Ready-made animations and motion capture stay banned.
  - Technical line 21: add that a Meshy unit uses one textured material in place of face colors, and that Unreal import of such units is not supported yet.
  - `character-modeling`: the no-generated-meshes rule gets the same exception, with a link.
  - `AGENTS.md`: link the skill. `current-state.md`: dated entry with what was verified.
- [ ] **Step 3: Verify.** Both unit test files pass. Every link added resolves. Give a fresh agent only "generate the unapproved Elves with Meshy, stop before spending" and confirm it finds the skill, lists units and cost, and calls no paid tool.
- [ ] **Step 4: Commit** `Add the meshy-units skill and allow Meshy models`.
- [ ] **Step 5: Ask for approval** as AGENTS.md describes (merge latest `dev`, `scripts/ue test --changed`, report).
