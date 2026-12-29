# Character Art Process Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the army production guide with a short guide of gated stages that agents follow from drawing to Unreal, for new units and rebuilds.

**Architecture:** `Army_Art_Standard.md` keeps its name and holds only the rules, stages and unit status. Technical settings and special-unit rules move, mostly word for word, to two pages beside it. `AGENTS.md` points every agent tool at the gates.

**Tech Stack:** Markdown only.

**Spec:** [2026-12-29-character-art-process-design.md](../specs/2026-12-29-character-art-process-design.md). Read it first; this plan does not repeat its stage contents.

## Global Constraints

- No script or game code changes. No Blender or Unreal assets change.
- Agents build all models and animations in Blender. Other animations are references only.
- Owner gates: 1, 2a, 2b, 4, 5, 7. Agent gates: 3, 6.
- Every rule in the current guide survives somewhere, unless the spec changes it. Where they differ, the spec wins.
- Plain language. The owner should not need to remember stage numbers: name each stage wherever its number appears.
- Work on `dev`, commit after each task, never touch `main`.

## Review Focus

- A reply such as "better" or "carry on" at a gate: the guide says it is not a yes, and the agent asks.
- A late request that changes something already approved (new shoulders during full motion): reopen that stage, say what later work must be redone, and ask before redoing it.
- A unit with no status block, or a new session midway: read the unit README, state the stage it appears to be at and confirm before working.
- Stage 7 while the export still fails on Elf masters: stop and tell the owner. Do not edit the script or move masters aside unasked.
- A ranged unit with no close attack at stage 7: the game loads a close action and a shooting action; one action may serve both.

Task 1 owns the last two, Task 2 the first three.

---

### Task 1: Technical and special-unit pages

**Files:**
- Create: `SourceArt/Armies/Army_Art_Technical.md`
- Create: `SourceArt/Armies/Army_Art_Special_Units.md`
- Read: `SourceArt/Armies/Army_Art_Standard.md`, `scripts/export_armies.py`, `Source/SkirmishSandbox/Characters/SkirmishArmyBodies.cpp`

**Interfaces:**
- Produces: the two filenames above, and the heading `## Build distance versions` (anchor `#build-distance-versions`).

- [ ] **Step 1: Write `Army_Art_Technical.md`**

Sections, in order: `Files and names`, `Clean the mesh`, `Skeleton`, `Actions`, `Build distance versions`, `Export and Unreal`. Move the current guide's sections 2, 3, 5 and 6, its Epic links, the technical sentences of section 4 and the master-file rule from section 1, keeping the wording.

Add these facts, each read from the scripts:

- Actions are `A_<Unit>_<Action>`; a mounted unit uses the rig name in place of `<Unit>`. The action name itself has no underscore.
- At every level, close one included, there is one mesh more than there are rigs (normally the weapon), with names ending `_LOD0` to `_LOD3`.
- The colour attribute is named `Color`; 30 fps; scale 0.01.
- The game loads `Idle`, `Walk`, `Run`, `Guard`, one close action and one shooting action. The last two may be the same action.
- A rebuild draft lives in `<Unit>/Rebuild/<Unit>.blend`, which the exporter does not search.
- A new unit is added by hand to `scripts/create_army_animbps.py`, `scripts/create_skirmish_map.py` and `SkirmishArmyBodies.h/.cpp`.
- Commands: link to "Rebuilding the library" in `README.md`; do not copy them.
- Known limit: the export stops at the first Elf master. Stop and tell the owner.

- [ ] **Step 2: Write `Army_Art_Special_Units.md`**

Sections `Ranged`, `Large` and `Mounted`. Move "Ranged attacks" and "Large infantry review" word for word. Under `Mounted`, gather the mount rig with seat and hand anchors, counting rider and mount together, the mounted budget row for a mounted commander, and the rig-name action rule.

- [ ] **Step 3: Commit**

```bash
rtk git add SourceArt/Armies/Army_Art_Technical.md SourceArt/Armies/Army_Art_Special_Units.md
rtk git commit -m "docs: split technical and special-unit art rules into their own pages"
```

### Task 2: The stage guide

**Files:**
- Rewrite: `SourceArt/Armies/Army_Art_Standard.md`
- Create: `SourceArt/Armies/Research/README.md`

**Interfaces:**
- Consumes: the two pages from Task 1.
- Produces: the guide's stage names, used by `AGENTS.md` in Task 3.

- [ ] **Step 1: Rewrite the guide**

Order: a table of the stages (name, what the owner sees, who passes); rules at every stage; one section per stage with `Needs`, `Do`, `Show`, `Passes when`; rebuilding a unit; existing units; unit status and record. Stage contents come from the spec.

Fold in from the current guide:

| Current passage | New home |
|---|---|
| Section 1 and detail pass 1 | Drawing |
| Detail pass 2 | Rough shape |
| Detail passes 3 and 4, profile render of the weapon edge | Finished model |
| Detail pass 5 | Rules at every stage |
| Section 3, neutral pose and weights | Rig and bend test (link to Technical for bones) |
| Section 4 and "Motion review additions" | Full motion, word for word where possible |
| "Copy for each unit" table | Unit status and record |

The word "Proposed" goes. Add the first three Review Focus lines to the rules.

The status block goes at the top of each unit README:

```markdown
## Status
Stage: 4, research and key poses
Waiting on you: approve the key poses
Last approved: finished model, 2026-12-29
Skipped gates: none
```

- [ ] **Step 2: Write `Research/README.md`**

One file per weapon type, `Research/<Type>.md`, holding links and notes only, never video files. For each action: source link, timestamp, what the agent saw, windup, hit, recovery, timing in frames at 30 fps, weight, what moves first. State the search order from the spec.

- [ ] **Step 3: Check that no rule was lost**

```bash
python3 - <<'EOF'
import pathlib
text = "".join(p.read_text() for p in pathlib.Path("SourceArt/Armies").glob("Army_Art_*.md"))
for s in ["metric scale 0.01", "Weld only within a continuous surface", "face-corner Color attribute",
          "root → pelvis → spine_01", "maximum of four influences", "match first and last poses",
          "6,000–10,000", "28,000", "Choose switching thresholds", "Confirm facing and height",
          "planted foot travel", "two grip points", "both soles clear the ground", "idle and guard side by side",
          "remove preview-only flight", "closest approach to the floor", "review timeline",
          "Match the folder and file names", "sharpened edge pointing forward", "mounted commander",
          "popping in motion", "Record unresolved defects", "seat and hand anchors",
          "over-shoulder camera height", "aiming area clear"]:
    if s not in text: print("MISSING:", s)
EOF
```

Expected: no output.

- [ ] **Step 4: Commit**

```bash
rtk git add SourceArt/Armies/Army_Art_Standard.md SourceArt/Armies/Research/README.md
rtk git commit -m "docs: rewrite the army art guide as gated stages"
```

### Task 3: Point everything at it

**Files:**
- Modify: `AGENTS.md` (section `## 3D characters`)
- Modify: `SourceArt/Armies/README.md:5`, `docs/art-direction.md:58`, `docs/decisions.md`, `docs/current-state.md`

- [ ] **Step 1: Replace the `AGENTS.md` section body with**

```markdown
Make or rebuild every 3D character with the [army art standard](SourceArt/Armies/Army_Art_Standard.md), one stage at a time. Read the unit's README status first, then [art direction](docs/art-direction.md) and the closest [existing master](SourceArt/Armies/README.md). Stop at every owner gate (drawing, rough shape, finished model, key poses, full motion, in Unreal) and wait for a clear yes. Research animation references before posing. "Rebuild the <unit>" runs the same stages on a draft; the current unit stays in the game until the last stage. Report engine validation separately.
```

- [ ] **Step 2: Update the wiki**

- `README.md` and `art-direction.md`: the guide covers new units and rebuilds.
- `decisions.md`: replace "The production guide is not rewritten yet." with a link to the guide. Point the budget entry's `#5-build-distance-versions` link to `Army_Art_Technical.md#build-distance-versions`.
- `current-state.md`: repoint the same link, and add a dated entry: guide rewritten, not yet tried on a unit, export still fails on Elf masters.

- [ ] **Step 3: Check links**

```bash
python3 - <<'EOF'
import pathlib, re
files = ["AGENTS.md", "docs/decisions.md", "docs/current-state.md", "docs/art-direction.md",
         "SourceArt/Armies/README.md", "SourceArt/Armies/Research/README.md",
         *map(str, pathlib.Path("SourceArt/Armies").glob("Army_Art_*.md"))]
slug = lambda h: re.sub(r"[^\w\- ]", "", h.strip().lower()).replace(" ", "-")
for f in map(pathlib.Path, files):
    for target in re.findall(r"\]\(([^)\s]+)\)", f.read_text()):
        if target.startswith("http"): continue
        path, _, anchor = target.partition("#")
        dest = (f.parent / path).resolve() if path else f
        if not dest.exists(): print(f, "missing", target)
        elif anchor and anchor not in [slug(h) for h in re.findall(r"^#+ (.+)$", dest.read_text(), re.M)]:
            print(f, "bad anchor", target)
EOF
```

Expected: no output for the links this plan adds or changes. Report older broken links without fixing them.

- [ ] **Step 4: Run the full tests, as `AGENTS.md` asks**

Run: `scripts/ue test`
Expected: `TESTS PASS`

- [ ] **Step 5: Commit**

```bash
rtk git add AGENTS.md SourceArt/Armies/README.md docs/art-direction.md docs/decisions.md docs/current-state.md
rtk git commit -m "docs: point agents and the wiki at the gated art process"
```

## After the plan

Try the guide on Woodland Swordsman 01's motion, then record correction rounds and the owner's verdict, and revise. Fixing the Elf export is separate work.
