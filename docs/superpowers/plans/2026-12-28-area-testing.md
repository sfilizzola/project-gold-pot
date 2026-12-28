# Area-based testing (phase 1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `scripts/ue test --changed` runs only the test groups of the areas that changed.

**Architecture:** Every automation test is renamed to `SkirmishSandbox.<Area>.…`. A small Python module maps changed file paths to areas, compares snapshots of the working tree (git tree objects) to find what changed since the last pass, and hands `Automation RunTests` one filter per area.

**Tech Stack:** Unreal 5.9 C++ automation tests, bash (`scripts/ue`), Python 3 standard library (`unittest`), git.

**Spec:** `docs/superpowers/specs/2026-12-28-cpp-structure-design.md` (phase 1 only)

## Global Constraints

- Areas, exactly: `Army Map Characters Movement Combat Sight Orders Match Player UI Sandbox`.
- No source file moves in this phase. No change in game behaviour except the dump's step name.
- No test is removed or has its assertions changed. 293 tests before, 294 after Task 2.
- `scripts/ue test` with no argument stays the full suite, split across several editors (Task 5).
- A file the table does not know runs everything.
- Work on `dev`, no worktrees, never `main`. Close the editor before building or testing.
- Commit messages end with `Co-Authored-By: Claude Sonnet 5.6 <noreply@anthropic.com>`.

## Review Focus

- A source file added later and missing from the table: everything runs (Task 3).
- A file deleted or renamed: its old path is judged too (Task 3).
- The recorded snapshot is missing (fresh clone, pruned): everything runs (Task 3).
- A failing or interrupted run: the record does not move (Task 4).
- Files edited while tests run: they are selected next time (Task 4).

---

### Task 1: Rename the tests into area groups

**Files:**
- Modify: every `.cpp` in `Source/SkirmishSandbox/Private/Tests/`
- Modify: `scripts/tests/selftest.sh:30` and `scripts/tests/fixtures/test_report_fail.json` only if they stop agreeing (they use their own fixture names; leave them otherwise)
- Modify: `scripts/lib/cmd_test.sh` (timeout, only if Step 1 shows it is needed)

**Interfaces:**
- Produces: names `SkirmishSandbox.<Area>.<OldGroup>.<Leaf>`, or `SkirmishSandbox.<Area>.<Leaf>` when the old group already equals the area. `<OldGroup>.<Leaf>` is kept unchanged, so no two names collide.

- [ ] **Step 1: Record the baseline.** Run `time scripts/ue test`. Expected: `TESTS PASS: 293 passed`. Copy `Saved/AgentLogs/test-report/index.json` to `Saved/AgentLogs/before-rename.json` and note the wall time. If it stops at the 600 s `timeout` in `cmd_test.sh`, raise that to 3600 and run again.
- [ ] **Step 2: Rename.** Assign areas by this table. Change a file's test macro prefix where the whole file goes to one area, and the individual names where it does not.

| Old names | Area |
| --- | --- |
| `Anim.*`, `Field.ArmiesUseTheirModels`, `Team.DwarfSmallGroup` | Characters |
| `Battle.*`, `Combat.*`, `Army.BlowDamage`, `Army.SideOf`, `Army.ResolveBlows`, `Army.EngageFirst`, `Army.EngageContact`, `Army.EngagePick`, `Army.PrefersShooting`, `Field.EachFigureThrows`, `Map.AttackersFindSight` | Combat |
| `MoveOrder.*`, `Placement.*`, `Move.*`, `Follow.*`, `Orders.MoveToPoint`, `Team.FormationShapes`, `Army.DeployDrop`, `Army.DeployLayout`, and from MapPlayTests: `Map.OrderCrossesMap`, `OrderOntoBlockers`, `PinnedUnitGetsOut`, `FollowSpotsStayApart`, `FollowSpotKeptWhenStandable`, `FollowersKeepSpotsOnSlowGround`, `SlowGroundHalvesSpeed`, `PathsSearchedTwiceASecondAtMost`, `OrderPastEnemyBlock`, `OrdersBehindEnemyLine`, `FollowersRoundEnemyBlock`, `DeadBlockIsNoObstacle`, `LargeGoesRoundNarrowLine` | Movement |
| `Army.StartSpot`, `Army.Outcome`, `Army.QuietClock`, `Field.SpawnsNewSquads`, `Field.CommandLineTeams`, `Spawn.*`, `Team.BiggestTeamsFitTheArena`, `Map.LargestTeamsSpawnInZone`, `Map.EnemiesInFarZone`, `Map.RestartLeavesOneMap`, `Map.ParseSeed`, `Map.BuilderHasBackdrop` | Match |
| Other `Army.*` from ArmyRulesTests and ArmyTeamTests | Army |
| `Sight.*`, `Scout.*`, `Army.Spotting`, `Army.Knowledge` | Sight |
| `Arrange.*`, `Camera.*`, `Tactical.*`, `Switch.*`, `Gamepad.*`, `Recipients.*`, `Field.BuilderBuysFromTheArmyList`, `Team.PlayerControlsWholeGroups` | Player |
| `Command.*`, `Stance.*`, `Field.FiguresFallWithHealth`, the `Orders.*` in RecipientTests | Orders |
| `Hud.*`, `Menu.*` | UI |
| `Unit.*` | Sandbox |
| Every other `Map.*` | Map |

- [ ] **Step 3: Build and run.** `scripts/ue build && scripts/ue test`. Expected: `TESTS PASS: 293 passed`.
- [ ] **Step 4: Prove nothing was lost.**

```bash
python3 - <<'EOF'
import json, collections
load = lambda p: [t['fullTestPath'].removeprefix('SkirmishSandbox.') for t in json.load(open(p, encoding='utf-8-sig'))['tests']]
old = load('Saved/AgentLogs/before-rename.json'); new = load('Saved/AgentLogs/test-report/index.json')
assert sorted(n.split('.', 1)[1] if n.count('.') == 2 else n for n in new) == sorted(old), 'names lost or added'
print(sorted(collections.Counter(n.split('.')[0] for n in new).items()))
EOF
```

Expected: `[('Army', 8), ('Characters', 6), ('Combat', 32), ('Map', 31), ('Match', 12), ('Movement', 32), ('Orders', 31), ('Player', 47), ('Sandbox', 30), ('Sight', 31), ('UI', 33)]`
- [ ] **Step 5: Commit** as `test: group automation tests by area`.

### Task 2: Fix the step name in the state dump

**Files:**
- Modify: `Source/SkirmishSandbox/Private/SandboxDebug.h`, `Source/SkirmishSandbox/Private/SandboxDebug.cpp:62-65`
- Test: `Source/SkirmishSandbox/Private/Tests/UnitSandboxTests.cpp`

**Interfaces:**
- Produces: `const TCHAR* SandboxDebug::StepName(ESandboxStep Step);`, declared outside the `UE_BUILD_SHIPPING` guard.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Sandbox.DumpStepNames`, asserting `FString(SandboxDebug::StepName(S))` for every value: `MainMenu` → `mainMenu`, `NewGame` → `newGame`, `Builder` → `builder`, `Arrange` → `arrange`, `Match` → `match`, `Result` → `result`, `SandboxSetup` → `sandboxSetup`.
- [ ] **Step 2: Build.** `scripts/ue build`. Expected: fails, `StepName` is not declared.
- [ ] **Step 3: Implement** with a `switch` that has no `default`, and use it in `DumpState` in place of `Steps[]`.
- [ ] **Step 4: Verify.** `scripts/ue build && scripts/ue test SkirmishSandbox.Sandbox.DumpStepNames`. Expected: `TESTS PASS: 1 passed`.
- [ ] **Step 5: Commit** as `fix: name every step in the state dump`.

### Task 3: Select areas from changed files

**Files:**
- Create: `scripts/lib/select_tests.py`
- Test: `scripts/tests/test_select_tests.py`
- Modify: `scripts/tests/selftest.sh` (run the unittest as one `check`)

**Interfaces:**
- Produces:
  - `select(paths: list[str], read: Callable[[str], str | None]) -> tuple[set[str] | None, list[str]]`: areas (`None` means everything, empty set means nothing) and one reason line per path.
  - `filter_for(areas: set[str]) -> str`: `^SkirmishSandbox.<Area>.` for each area, sorted, joined with `+`.
  - `snapshot(repo: str) -> str`: tree hash of the working tree, tracked and untracked, ignored files left out.
  - `changed(repo: str, since: str, now: str) -> list[str]`
  - `REF = "refs/ue/last-passed"`
  - Command line: `select_tests.py snapshot` prints a tree hash; `select_tests.py changed <tree>` prints reasons to stderr and, to stdout, `ALL`, `NONE` or the filter; `select_tests.py record <tree>` points `REF` at it.

**The table** (first match wins; paths are relative to the repository root; a "stem" is the file name without extension):

| Files | Areas |
| --- | --- |
| `Source/SkirmishSandbox/Private/Tests/*.cpp` | Every area named in a string literal of the file: `"(?:SkirmishSandbox\.)?(<areas>)\.`. A deleted file, or none found: everything |
| Stems `GeneratedMap MapGenSettings MapLayers MapMeshComponent MapPath MapPlan MapScatter MapShapes MapTerrain SandboxArena SandboxSky` | Map Movement |
| Stems `SandboxAnimInstance AnimNotify_SandboxStrike SandboxArmyBodies SandboxProjectile` | Characters Movement Combat |
| Stem `SandboxDummy` | Characters Movement Combat Sight Player |
| Stems `SkirmishFormation SkirmishPlacement ArmyDeploy` | Movement |
| Stems `ArmyBattleComponent ArmyCombat ArmyEngage ArmyFieldQueries` | Combat |
| Stems `ArmySight ArmySightComponent ScoutedGround` | Sight |
| Stem `GroupCommandComponent` | Orders Movement Combat Sandbox |
| Stem `GroupOrders` | Orders Movement Combat |
| Stem `ArmyMatch` | Match |
| Stem `SandboxGameMode` | Match Sandbox |
| Stem `SandboxController` | Player Match Orders |
| Stem `SandboxOrders` | Player Orders |
| Stems `SandboxArrange SandboxCamera SandboxGamepad` | Player |
| Stem `SandboxMenu` | UI Player |
| `Source/SkirmishSandbox/{Public,Private}/UI/`, `Source/SkirmishSandboxUIGen/`, stem `SandboxHUD` | UI |
| Stems `SandboxUnitTest SandboxUnitTestController SandboxCombatLog SandboxDebug` | Sandbox |
| Stem `TestCourse` | Sandbox Sight |
| `docs/`, `scripts/`, `SourceArt/`, `*.md`, `.gitignore`, `.gitattributes`, `.mcp.json` | nothing |
| Anything else (`ArmyRules*`, `ArmyTeam`, test helper headers, `*.cs`, `Config/`, `Content/`, `*.uproject`, unknown files) | everything |

Stem rows apply only to files under `Source/SkirmishSandbox/`.

- [ ] **Step 1: Write the failing tests** in `test_select_tests.py` (`P = "Source/SkirmishSandbox/Private/"`, `read` returns `None` unless stated):

```python
def test_movement_file_runs_movement_only(self):
    self.assertEqual(areas([P + "SkirmishFormation.cpp"]), {"Movement"})
def test_map_file_adds_movement(self):
    self.assertEqual(areas([P + "MapPlan.cpp"]), {"Map", "Movement"})
def test_ui_header(self):
    self.assertEqual(areas(["Source/SkirmishSandbox/Public/UI/SandboxHudState.h"]), {"UI"})
def test_areas_add_up(self):
    self.assertEqual(areas([P + "ArmySight.cpp", P + "ArmyDeploy.cpp"]), {"Sight", "Movement"})
def test_unknown_file_runs_all(self):
    self.assertIsNone(areas([P + "Brandnew.cpp"]))
def test_shared_files_run_all(self):
    for p in (P + "ArmyRules.cpp", P + "Tests/SandboxTestWorld.h", "Config/DefaultGame.ini",
              "Content/Maps/SandboxArena.umap", "Source/SkirmishSandbox/SkirmishSandbox.Build.cs"):
        self.assertIsNone(areas([p]), p)
def test_one_all_wins(self):
    self.assertIsNone(areas([P + "ArmySight.cpp", "Config/DefaultGame.ini"]))
def test_documents_run_nothing(self):
    self.assertEqual(areas(["docs/roadmap.md", "scripts/ue", "SourceArt/UI/a.png"]), set())
def test_test_file_runs_the_areas_it_names(self):
    text = 'ORDER_TEST(FA, "Movement.Map.X")\n#define T(C, N) X(C, "SkirmishSandbox.Combat." N)'
    self.assertEqual(areas([P + "Tests/A.cpp"], lambda p: text), {"Movement", "Combat"})
def test_deleted_test_file_runs_all(self):
    self.assertIsNone(areas([P + "Tests/Gone.cpp"]))
def test_filter(self):
    self.assertEqual(filter_for({"Movement", "Combat"}),
                     "^SkirmishSandbox.Combat.+^SkirmishSandbox.Movement.")
```

And in a temporary git repository with one committed file `a.txt`:
- `test_snapshot_sees_uncommitted_and_untracked`: edit `a.txt`, add `b c.txt`; `changed(repo, before, snapshot(repo))` is `["a.txt", "b c.txt"]`; `git status --porcelain` is the same before and after.
- `test_committing_changes_nothing`: snapshot, commit everything, snapshot: equal hashes.
- `test_rename_lists_both_paths`: `git mv a.txt d.txt` → `["a.txt", "d.txt"]`.
- `test_missing_record_means_all`: the command `changed <40 zeros>` prints `ALL`, and so does `changed ""`.

- [ ] **Step 2: Run** `python3 -m unittest discover -s scripts/tests -p 'test_*.py'`. Expected: FAIL, no module `select_tests`.
- [ ] **Step 3: Implement** `scripts/lib/select_tests.py`. `snapshot` copies `.git/index` to a temporary file, then runs `git add -A` and `git write-tree` with `GIT_INDEX_FILE` pointing at it, so the real index is untouched. `changed` is `git diff --no-renames --name-only -z <since> <now>`.
- [ ] **Step 4: Run** the unittest again, then `bash scripts/tests/selftest.sh`. Expected: unittest `OK`; selftest all `ok` except the already failing `shot: ready log + valid png passes`.
- [ ] **Step 5: Commit** as `feat: choose test areas from changed files`.

### Task 4: `scripts/ue test --changed`

**Files:**
- Modify: `scripts/lib/cmd_test.sh`, `scripts/ue` (usage line: `test [--changed|filter]`)
- Test: `scripts/tests/selftest.sh`

**Interfaces:**
- Consumes: the `select_tests.py` command line and `REF` from Task 3.

Behaviour:

| Call | Runs | Moves the record on pass |
| --- | --- | --- |
| `test` | `SkirmishSandbox` | yes |
| `test --changed` | what `changed $(git rev-parse -q --verify refs/ue/last-passed)` prints; `ALL` → `SkirmishSandbox`; `NONE` → no editor, `TESTS PASS: nothing to run`, exit 0 | yes |
| `test <filter>` | the filter | no |

The snapshot is taken before the editor starts, and that snapshot is what gets recorded. The reasons and the chosen filter print before the run.

- [ ] **Step 1: Write the failing checks** in `selftest.sh`: run `cmd_test.sh` in a temporary git repository with stubbed `editor_running`, `timeout`, `EDITOR_CMD`, `LOG_DIR`, the stub copying `fixtures/test_report_pass.json` or `test_report_fail.json` to the report path. Assert: a passing `test` moves the record; a failing one leaves it; a filtered pass leaves it; a file written by the stub during the run is listed by the next `--changed`; `--changed` with only a new `docs/x.md` prints `nothing to run`.
- [ ] **Step 2: Run** `bash scripts/tests/selftest.sh`. Expected: the new checks `FAIL`.
- [ ] **Step 3: Implement** the three modes in `cmd_test.sh`.
- [ ] **Step 4: Run** the selftest. Expected: only the known shot failure.
- [ ] **Step 5: Check against the real editor.** `scripts/ue test` (294 pass, record created). Then add a blank line to `SkirmishFormation.cpp`, build, run `scripts/ue test --changed`. Expected: filter `^SkirmishSandbox.Movement.`, `TESTS PASS: 32 passed`. Note the wall time. Then `git checkout -- Source/SkirmishSandbox/Private/SkirmishFormation.cpp`, build and run `scripts/ue test --changed` again, so the record matches the restored file.
- [ ] **Step 6: Commit** as `feat: run only the changed areas' tests`.

### Task 5: Run the full suite in several editors

**Files:**
- Create: `scripts/lib/shard_tests.py`
- Modify: `scripts/lib/cmd_test.sh`
- Test: `scripts/tests/test_shard_tests.py`, `scripts/tests/selftest.sh`

**Interfaces:**
- Consumes: `filter_for` and the area names from Task 3; the record handling from Task 4.
- Produces:
  - `listed(log_text: str) -> list[str]`: the `SkirmishSandbox.` names printed by `Automation List` (a `Found %d Automation Tests` line, then one quoted name per line).
  - `shards(names: list[str], n: int) -> list[list[str]]`: whole areas, largest first onto the emptiest shard; no empty shard.
  - `merge(expected: list[str], reports: list[str]) -> tuple[bool, list[str]]`: verdict and lines to print, from each shard's `index.json` path, using `parse_test_report.py`'s rules.

Full runs (no argument, or `--changed` choosing `ALL`) list the tests in one editor, then start one editor per shard, each with its own log and report folder under `Saved/AgentLogs/shard-<i>/`. `UE_TEST_SHARDS` sets the number, default 4. Narrower runs stay in one editor.

- [ ] **Step 1: Write the failing tests** in `test_shard_tests.py`:
  - `shards` of names with areas sized 5, 3, 2, 2 into 2 gives sizes 6 and 6; into 9 gives 4 shards; every name appears exactly once.
  - A name whose area is not in the list of areas is still placed in a shard.
  - `merge` fails, naming it, when an expected test is in no report.
  - `merge` fails when a shard's report file is absent, naming the shard.
  - `merge` fails on a failed test and passes when all expected tests succeeded, printing `TESTS PASS: <n> passed`.
  - `merge` with no expected tests fails.
- [ ] **Step 2: Run** `python3 -m unittest discover -s scripts/tests -p 'test_*.py'`. Expected: FAIL, no module `shard_tests`.
- [ ] **Step 3: Implement** the module and the full-run path. A shard filter is `filter_for` of its areas; a shard holding a name outside every area passes the names themselves.
- [ ] **Step 4: Run** the unittest and `bash scripts/tests/selftest.sh`. Expected: only the known shot failure. Task 4's record checks still pass with the stubs run once per shard.
- [ ] **Step 5: Measure.** `time scripts/ue test` with `UE_TEST_SHARDS` set to 1, 3 and 5. Expected: 294 pass each time. Set the default to the fastest that passed twice in a row. A test that fails only when sharded is reported to the owner, not retried or edited.
- [ ] **Step 6: Commit** as `feat: run the full suite in several editors`.

### Task 6: Make it the rule

**Files:**
- Modify: `AGENTS.md`, `docs/development-workflow.md`, `docs/current-state.md`, `docs/decisions.md`

- [ ] **Step 1:** In `AGENTS.md`, extend the verification bullet: after each step, `scripts/ue build && scripts/ue test --changed`; the full `scripts/ue test` once, as the last step of each feature (a small fix included), before it is reported finished; new tests are named `SkirmishSandbox.<Area>.…`; a new source file gets a row in `scripts/lib/select_tests.py`, else it runs everything.
- [ ] **Step 2:** In `development-workflow.md`, document `--changed`, the record (`refs/ue/last-passed`, per clone) and that a filtered run does not move it. Record in `current-state.md` the commands run and both wall times; in `decisions.md`, area selection and its known gap (undeclared cross-area breakage shows at the full run).
- [ ] **Step 3: Verify** `scripts/ue test --changed`. Expected: `nothing to run`.
- [ ] **Step 4: Commit** as `docs: test by area`.
- [ ] **Step 5: End the feature with the full suite.** `scripts/ue build && scripts/ue test`. Expected: `TESTS PASS: 294 passed`.
