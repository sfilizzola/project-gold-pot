# Area folders, boundary check and names (phase 2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One folder per area with its tests, a check that keeps the areas' dependency direction, and names where `Skirmish` means the game, `Sandbox` only the unit sandbox, and `Army` only an Army.

**Architecture:** Split mixed test files first, then move everything into `Source/SkirmishSandbox/<Area>/` with `"Area/File.h"` includes. A Python check reads those includes against a baseline of today's violations. Renames come last, with `CoreRedirects` and resaved assets.

**Tech Stack:** Unreal 5.9 C++, `scripts/ue` (build, test, py, run, shot), Python 3 standard library, git with LFS.

**Spec:** `docs/superpowers/specs/2026-12-28-cpp-structure-design.md` (phase 2)

## Global Constraints

- No change in behaviour, controls, look or tuning. No class is split (phase 3).
- 294 tests before and after; no assertion changes. Test names change only as Task 2 and Task 4 say.
- Layers: 1 Army; 2 Map; 3 Movement; 4 Characters; 5 Combat; 6 Sight; 7 Orders; 8 Match; 9 Player, UI, Sandbox. An area may include its own layer and earlier ones. `Tests/` and `TestSupport/` may include anything.
- Module and project stay `SkirmishSandbox`. Launch flags (`-Sandbox*`), the `Sandbox.Dump` command and `SANDBOX_` log lines stay.
- Move files with `git mv`. Each task is its own commit; Task 4's commit holds renames only.
- Each task ends with `scripts/ue build` and the full `scripts/ue test`. Work on `dev`, editor closed, no new features.
- Commit messages end with `Co-Authored-By: Claude Sonnet 5.6 <noreply@anthropic.com>`.

## Review Focus

- A file added at the module root or in an unknown folder: every test runs (Task 2).
- A project include written without its area (`"GeneratedMap.h"`): the check fails rather than ignoring it (Task 3).
- A commented-out include: not counted (Task 3).
- A renamed type with no redirect: a widget or animation blueprint silently loses its parent; every one is loaded and checked (Task 4).
- Files with same-named file-local helpers landing in one unity build: the build fails; move the helper to `TestSupport`, do not rename around it (Tasks 1, 2).

---

### Task 1: One area per test file, shared helpers in one place

**Files:** (all under `Source/SkirmishSandbox/Private/Tests/`)
- Split `MapPlayTests.cpp` into itself (Map), `MapMovementTests.cpp` (Movement), `MapMatchTests.cpp` (Match), `MapCombatTests.cpp` (Combat); its shared helpers go to `MapTestHelpers.h`.
- Split `SandboxPlayTests.cpp` into `SwitchPlayTests.cpp` (Player), `MovementPlayTests.cpp` (Movement), `MatchPlayTests.cpp` (Match), `CharacterPlayTests.cpp` (Characters), `OrderPlayTests.cpp` (Orders).
- Split `RecipientTests.cpp` into itself (Player), `AimOrderTests.cpp` (Orders), `RecipientHudTests.cpp` (UI).
- Split `FieldTests.cpp` into `FieldSpawnTests.cpp` (Match), `FieldDamageTests.cpp` (Orders), `FieldBuilderTests.cpp` (Player).
- Modify: `SandboxOrderTestHelpers.h` and the files that repeat its helpers.

**Interfaces:**
- Produces, in `SandboxOrderTestHelpers.h`:
  - `inline void MoveGroupTo(UGroupCommandComponent* Side, int32 Group, const FVector2D& To)`: shifts every member so the anchor is at `To`; Z unchanged, no order issued.
  - `inline int32 ExpectedGroups(const TCHAR* Codes)`: `TeamFrom(Codes).NumGroups()`, less one when `Codes` has no `C`.
  - `inline int32 CountProjectiles(UWorld* World)`

- [ ] **Step 1: Save the baseline names.** `scripts/ue build && scripts/ue test`; keep the names from `Saved/AgentLogs/listed.log` as `Saved/AgentLogs/names-before.txt`. Expected: 294.
- [ ] **Step 2: Split** the four files. Test bodies move unchanged.
- [ ] **Step 3: Replace** the repeats of the three helpers: `CameraTests::MoveGroup` and `SpawnTeamInto`, the shift in `CommandTests::Place` and its `SpawnFresh` count, `UnitFightTests::Put`, the shift in `SpawnSpread` and `MoveOrderTests::SpawnRow`, and the three projectile counts (CommandTests, MapPlayTests, UnitFightTests). Keep any copy whose behaviour differs, and say which in the commit message.
- [ ] **Step 4: Verify.** `scripts/ue build && scripts/ue test`; the listed names equal `names-before.txt`. Each `*.cpp` here names one area:

```bash
for f in Source/SkirmishSandbox/Private/Tests/*.cpp; do n=$(grep -oE '"(SkirmishSandbox\.)?(Army|Map|Characters|Movement|Combat|Sight|Orders|Match|Player|UI|Sandbox)\.' "$f" | sed -E 's/"(SkirmishSandbox\.)?//' | sort -u | wc -l); [ "$n" -eq 1 ] || echo "$f: $n"; done
```

Expected: no output.
- [ ] **Step 5: Commit** as `test: one area per test file, shared helpers in one place`.

### Task 2: Folders

**Files:**
- Move: every file of `Public/` and `Private/` into `Source/SkirmishSandbox/<Area>/`, tests into `<Area>/Tests/`, `SandboxTestWorld.h`, `SandboxOrderTestHelpers.h` and `MapTestHelpers.h` into `TestSupport/`. `SkirmishSandbox.cpp` and `.Build.cs` stay at the module root.
- Modify: every `#include` of a project header to `"Area/File.h"` (both modules); `SkirmishSandbox.Build.cs` (`PublicIncludePaths.Add(ModuleDirectory);`); `scripts/lib/select_tests.py`, `scripts/tests/test_select_tests.py`, `scripts/tests/selftest.sh` (paths).

| Area | Files (stems; `.h` and `.cpp` together) |
| --- | --- |
| Army | ArmyRules ArmyRulesSettings ArmyTeam |
| Map | GeneratedMap MapGenSettings MapLayers MapMeshComponent MapPath MapPlan MapScatter MapShapes MapTerrain SandboxArena SandboxSky |
| Characters | SandboxDummy SandboxAnimInstance AnimNotify_SandboxStrike SandboxArmyBodies SandboxProjectile |
| Movement | SkirmishFormation SkirmishPlacement ArmyDeploy |
| Combat | ArmyBattleComponent ArmyCombat ArmyEngage ArmyFieldQueries |
| Sight | ArmySight ArmySightComponent ScoutedGround |
| Orders | GroupCommandComponent GroupOrders |
| Match | ArmyMatch SandboxGameMode |
| Player | SandboxController SandboxOrders SandboxArrange SandboxCamera SandboxGamepad SandboxMenu SandboxDebug |
| UI | SandboxHUD and everything in `Public/UI`, `Private/UI` |
| Sandbox | SandboxUnitTest SandboxUnitTestController SandboxCombatLog TestCourse |

`SandboxDebug` goes to Player, not Sandbox as the spec's table said: it is the whole game's state dump and drives the controller, not the unit sandbox. Its test becomes `SkirmishSandbox.Player.DumpStepNames`, in `Player/Tests/DebugTests.cpp`.

**Interfaces:**
- Produces: `select_tests.areas_for(path, read)` picks by folder. `TABLE` is replaced by `EXTRA: dict[stem, areas]`, added to the folder's own.

| Folder | Runs |
| --- | --- |
| `Army/`, `TestSupport/`, module root, unknown folder | everything |
| `Map/` | Map Movement |
| `Characters/` | Characters Movement Combat |
| any other area | itself |
| `<Area>/Tests/*.cpp` | the areas its names give, as now |
| `Source/SkirmishSandboxUIGen/` | UI |

`EXTRA` (today's mixed files; each row goes when phase 3 splits the file): `SandboxDummy` Sight Player; `GroupCommandComponent` Movement Combat Sandbox; `GroupOrders` Movement Combat; `SandboxGameMode` Sandbox; `SandboxController` Match Orders; `SandboxOrders` Orders; `SandboxMenu` UI; `SandboxHudState` Sight Player Orders Sandbox; `SandboxHudWidgets` Sight; `SandboxMenuWidgets` Player Sandbox; `SandboxSetupWidget` Sandbox; `TestCourse` Sight; `ScoutedGround` UI.

- [ ] **Step 1: Write the failing tests** (`M = "Source/SkirmishSandbox/"`), replacing the path-based ones and keeping their intent:

```python
def test_folder_decides(self):
    self.assertEqual(areas([M + "Movement/Anything.cpp"]), {"Movement"})
    self.assertEqual(areas([M + "Map/MapPlan.cpp"]), {"Map", "Movement"})
    self.assertEqual(areas([M + "Characters/SandboxProjectile.h"]), {"Characters", "Movement", "Combat"})
def test_mixed_files_add_their_extras(self):
    self.assertEqual(areas([M + "Characters/SandboxDummy.cpp"]), {"Characters", "Movement", "Combat", "Sight", "Player"})
    self.assertEqual(areas([M + "UI/SandboxSetupWidget.cpp"]), {"UI", "Sandbox"})
def test_shared_and_unknown_run_all(self):
    for p in ("Army/ArmyTeam.cpp", "TestSupport/SandboxTestWorld.h", "Loot/Loot.cpp",
              "Loose.cpp", "SkirmishSandbox.Build.cs"):
        self.assertIsNone(areas([M + p]), p)
def test_area_tests_folder_goes_by_names(self):
    self.assertEqual(areas([M + "Map/Tests/A.cpp"], lambda p: '"SkirmishSandbox.Map.X"'), {"Map"})
```

- [ ] **Step 2: Run** `python3 -m unittest discover -s scripts/tests -p 'test_*.py'`. Expected: FAIL.
- [ ] **Step 3: Move, fix includes, implement** the selection.
- [ ] **Step 4: Verify.** Unittest `OK`; `bash scripts/tests/selftest.sh` fails only on `shot`; `scripts/ue build && scripts/ue test` → 294 passed, names equal `names-before.txt` but for the one Debug test; `scripts/ue run 40` → `RUN PASS`; `test ! -e Source/SkirmishSandbox/Public -a ! -e Source/SkirmishSandbox/Private`.
- [ ] **Step 5: Commit** as `refactor: one folder per area`.

### Task 3: Boundary check

**Files:**
- Create: `scripts/lib/check_boundaries.py`, `scripts/lib/boundary_baseline.txt`, `scripts/tests/test_check_boundaries.py`
- Modify: `scripts/lib/cmd_test.sh` (run the check first, in every mode), `scripts/tests/selftest.sh`

**Interfaces:**
- Produces:
  - `violations(files: dict[str, str]) -> list[str]`: keys are paths under the module (`"Combat/A.cpp"`), values their text. Entries are sorted and unique.
  - `judge(found: list[str], baseline: list[str]) -> tuple[bool, list[str]]`
  - `check_boundaries.py <repo>`: exit 0 or 1; reads `<repo>/scripts/lib/boundary_baseline.txt` (absent: empty); no module folder: passes.

- [ ] **Step 1: Write the failing tests:**

```python
def test_later_layer_is_a_violation(self):
    self.assertEqual(violations({"Combat/A.cpp": '#include "Player/C.h"', "Player/C.h": ""}),
                     ["Combat/A.cpp -> Player/C.h"])
def test_same_and_earlier_layers_pass(self):
    files = {"Combat/A.cpp": '#include "Movement/M.h"\n#include "Army/R.h"\n#include "A.generated.h"\n#include "Components/Button.h"',
             "Movement/M.h": "", "Army/R.h": ""}
    self.assertEqual(violations(files), [])
def test_movement_characters_combat_are_ordered(self):
    files = {"Movement/M.cpp": '#include "Characters/C.h"', "Characters/C.cpp": '#include "Combat/F.h"',
             "Characters/C.h": "", "Combat/F.h": ""}
    self.assertEqual(violations(files), ["Characters/C.cpp -> Combat/F.h", "Movement/M.cpp -> Characters/C.h"])
def test_tests_may_include_anything(self):
    self.assertEqual(violations({"Army/Tests/T.cpp": '#include "UI/W.h"', "TestSupport/H.h": '#include "UI/W.h"', "UI/W.h": ""}), [])
def test_include_without_its_area_is_reported(self):
    self.assertEqual(violations({"Combat/A.cpp": '#include "C.h"', "Player/C.h": ""}),
                     ["Combat/A.cpp -> C.h (write it with its area)"])
def test_commented_include_is_ignored(self):
    self.assertEqual(violations({"Combat/A.cpp": '// #include "Player/C.h"\n/*\n#include "Player/C.h"\n*/', "Player/C.h": ""}), [])
def test_test_named_for_another_folder(self):
    self.assertEqual(violations({"Map/Tests/T.cpp": 'X(A, "SkirmishSandbox.Sight.Y")'}),
                     ["Map/Tests/T.cpp -> test named for Sight"])
def test_only_the_baseline_passes(self):
    self.assertTrue(judge(["a -> b"], ["a -> b"])[0])
    self.assertFalse(judge(["a -> b", "c -> d"], ["a -> b"])[0])   # new
    self.assertFalse(judge([], ["a -> b"])[0])                     # fixed, so the line must go
```

A test file whose macro holds the prefix (`"Army." Name`) is read the same way as `select_tests.NAMED`.
- [ ] **Step 2: Run** the unittests. Expected: FAIL, no module `check_boundaries`.
- [ ] **Step 3: Implement** it, importing `AREAS` from `select_tests`. Add to `selftest.sh`: a temporary repository with a new violation makes `ue_test` exit 1 with no editor started and the record untouched.
- [ ] **Step 4: Write the baseline** from the check's output. Expected, 19 lines: `Combat/ArmyBattleComponent.cpp` → ArmySightComponent, ArmySight, GroupCommandComponent, SandboxController; `Sight/ArmySightComponent.cpp` → GroupCommandComponent, SandboxController; `Sight/ArmySightComponent.h` → ArmyMatch; `Map/GeneratedMap.cpp` → SandboxDummy; `Characters/SandboxDummy.cpp` → ArmySight, ArmyEngage; `Characters/SandboxDummy.h` → GroupOrders; `Match/SandboxGameMode.cpp` → SandboxUnitTest, TestCourse, SandboxController, SandboxHUD, SandboxDebug; `Movement/ArmyDeploy.h` → ArmyMatch; `Army/ArmyRules.h` → SandboxMenu; `Orders/GroupCommandComponent.h` → SandboxUnitTest. A different list is a finding to explain before committing.
- [ ] **Step 5: Verify.** `scripts/ue test` passes and prints the check's result first.
- [ ] **Step 6: Commit** as `feat: check the areas' include direction`.

### Task 4: `Skirmish` for the game, `Sandbox` for the unit sandbox, `Army` for an Army

**Files:**
- Create: `scripts/verify_renames.py`
- Modify: `Source/**`, `Config/DefaultEngine.ini`, `scripts/*.py`, `scripts/lib/{check_run.py,select_tests.py,boundary_baseline.txt}`, `scripts/tests/**`, the assets under `Content/` that name a renamed type, `docs/architecture.md`, `docs/development-workflow.md`

**Renaming rule:** in identifiers and file names `Sandbox` becomes `Skirmish`, except:

- **Unit sandbox, kept:** files `SandboxUnitTest*`, `SandboxCombatLog`, `SandboxSetupWidget`, `SandboxLogWidget`; types `USandboxSetupWidget`, `USandboxLogWidget`, `FSandboxTestSetup`, `FSandboxTestFight`, `FSandboxFoe`, `ESandboxMove`, `ESandboxChoice`, `ESandboxField`; `ESandboxStep::SandboxSetup`'s value name; every function, member and test that is about the unit sandbox (`StartSandboxTest`, `SpawnSandboxTest`, `IsSandboxHeld`, `bSandbox*`, `SandboxSetup`, `SandboxButton`, `WBP_Sandbox`, `WBP_CombatLog` and their like).
- **Kept by the spec:** module, project, `SkirmishSandbox*` names and test prefix, launch flags, `Sandbox.Dump`, `SANDBOX_` lines.
- **`Army` on the field:** `ArmyBattleComponent`, `ArmyCombat`, `ArmyEngage`, `ArmyFieldQueries`, `ArmySight`, `ArmySightComponent`, `ArmyMatch`, `ArmyDeploy` and their tests take `Skirmish` in place of `Army`, and so do the names they declare (`FOnArmyBlow`, `EArmySide`, `ArmyCheckSpot` and their like). Everything declared in `Army/` keeps its name, including `FArmyStats`, `FArmyCombatRules` and `FArmySightRules`, and so do names that mean an Army (`ArmyBodies`, `ESkirmishArmy`).
- **Not mechanical:** `ASandboxDummy` → `ASkirmishCharacter`. "dummy" and "dummies" become "character(s)" in identifiers, comments, the dump's `dummies` key and `check_run.py --dummies`. `APlayerController` already has a member `Character`, so a local or parameter of that name in the controller shadows it and fails the build: use `Member` or `Who` there.
- A `TEXT("Sandbox…")` literal that is neither a flag, a command nor an asset path follows its identifier.

**Redirects** (`[CoreRedirects]` in `Config/DefaultEngine.ini`): 37 `ClassRedirects` (the 37 reflected classes with `Sandbox` in their names, less the two kept widgets, plus `ArmyBattleComponent` and `ArmySightComponent`), 2 `EnumRedirects` (`SandboxArmy`, `SandboxGait`), 2 `StructRedirects` (`SandboxCameraRules`, `SandboxCameraShotRules`). Form, names without the C++ prefix letter:

```ini
+ClassRedirects=(OldName="/Script/SkirmishSandbox.SandboxDummy",NewName="/Script/SkirmishSandbox.SkirmishCharacter")
+ClassRedirects=(OldName="/Script/SkirmishSandboxUIGen.SandboxUIGenLibrary",NewName="/Script/SkirmishSandboxUIGen.SkirmishUIGenLibrary")
```

**Maps and scripts:** `Content/Maps/SandboxArena` → `SkirmishArena`, `SandboxPreview` → `SkirmishPreview` (rename in the editor with `unreal.EditorAssetLibrary.rename_asset`, not `git mv`); update `GameDefaultMap` and `EditorStartupMap`; `create_sandbox_map.py` and `create_sandbox_preview.py` → `create_skirmish_*.py`.

**Interfaces:**
- Produces: `scripts/verify_renames.py`, run by `scripts/ue py`. It prints `RENAMES OK` only if every `WBP_*` and `ABP_*` under `/Game` loads, compiles and has a parent class named without `Sandbox` (except the two kept widgets), and both renamed maps load with their `SkirmishArena` / `SkirmishCharacter` actors.

- [ ] **Step 0: Mark the restore point:** `git tag before-rename` (local, never pushed) on the last commit before this task.
- [ ] **Step 1: Write `verify_renames.py` and run it.** `scripts/ue py scripts/verify_renames.py`. Expected: fails, naming the old parents and missing maps.
- [ ] **Step 2: Rename** code, files and scripts; add the redirects; `scripts/ue build`. Expected: `BUILD PASS`.
- [ ] **Step 3: Rename the maps, then resave** every asset that named an old type, so none depends on a redirect. Keep the redirects.
- [ ] **Step 4: Verify.** `verify_renames.py` prints `RENAMES OK`. Then `for f in $(git ls-files Content); do strings -a "$f" | grep -q '/Script/SkirmishSandbox\w*\.Sandbox' && echo "$f"; done` lists only the assets of the two kept widgets (`WBP_Sandbox`, `WBP_CombatLog`). `grep -rniE 'dummy|dummies' Source scripts Config` prints nothing.
- [ ] **Step 5: Run everything.** `scripts/ue test` → 294 passed (the check's baseline lines take the new file names, 19 still); unittests `OK`; selftest only `shot`; `scripts/ue run 40` → `RUN PASS`; `scripts/ue shot` and look at it.
- [ ] **Step 6: Commit** as `refactor: Skirmish names the game, Sandbox the unit sandbox` (assets go through LFS).

### Task 5: Documents and the owner's check

**Files:**
- Modify: `AGENTS.md`, `docs/architecture.md`, `docs/development-workflow.md`, `docs/current-state.md`, `docs/decisions.md`, the spec (the Debug placement and `EXTRA`)

- [ ] **Step 1:** `AGENTS.md`: a new file goes in its area folder (no table row needed), its tests in `<Area>/Tests/` named for that area, includes as `"Area/File.h"`, and the boundary baseline only shrinks. `architecture.md`: folders, layers, new class names. `current-state.md`: what ran and what it showed. `decisions.md`: the Debug placement.
- [ ] **Step 2:** `scripts/ue build && scripts/ue test`. Expected: 294 passed. Commit as `docs: area folders and names`.
- [ ] **Step 3: Ask the owner** to open the editor and go through this list (about 10 minutes). The phase is not finished until they report it; `before-rename` is there to compare against.
  1. Main menu, then New Game and the team builder.
  2. Arrange the Groups and start a match.
  3. Move, switch Group, give each Order, use the overhead view.
  4. Watch a fight: animations, thrown axes, health bars, minimap.
  5. Finish or leave the match, then open the unit sandbox and its combat log.
  6. Repeat the basics with the gamepad, if they play with one.
