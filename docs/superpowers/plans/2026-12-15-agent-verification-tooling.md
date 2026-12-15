# Agent Verification Tooling Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let an agent build, run, test, screenshot and inspect the SkirmishSandbox Unreal project, headlessly and against a live editor, through one `scripts/ue` command.

**Architecture:** A bash dispatcher `scripts/ue` delegates to small helper scripts in `scripts/lib/`. Approach A launches fresh Unreal processes (`Build.sh`, `UnrealEditor -game`, `UnrealEditor-Cmd`). Approach B talks to a running editor through the engine's bundled `remote_execution.py`. A `Sandbox.Dump` console command in the game module writes game state as JSON so both approaches can assert facts as text.

**Tech Stack:** bash, system Python 3 (stdlib only), UE 5.9 C++ (automation framework, console commands), Xcode 27.3 on macOS.

**Spec:** `docs/superpowers/specs/2026-12-15-agent-verification-tooling-design.md`

## Global Constraints

- Engine root `/Users/Shared/Epic Games/UE_5.9`, overridable through `ENGINE_ROOT`.
- macOS only. No dependencies beyond system Python and the engine's own files.
- Every command prints a short pass/fail summary with only relevant errors and writes full output to `Saved/AgentLogs/`.
- Unknown or ambiguous results are failures. Errors, crashes and non-zero exits fail. Warnings are reported but do not fail. Known engine noise goes in an allowlist file.
- `build` refuses if an editor with this project's `.uproject` in its arguments is running.
- `run` and `shot` launch `UnrealEditor -game` on the Entry map with real rendering (no `-nullrhi`). A visible window is acceptable.
- Remote execution binds to loopback with multicast TTL 0. Settings go under `[/Script/PythonScriptPlugin.PythonScriptPluginSettings]` in `Config/DefaultEngine.ini`.
- Never commit the uncommitted Android File Server block in `Config/DefaultEngine.ini`. Commit only the hunk this plan adds.
- `Sandbox.Dump` exists only in non-shipping builds.
- Live commands never save, close or open levels.
- If the first `build` fails, fixing that comes before the remaining tasks.

## Review Focus

- Editor already open when `build` runs: refuses with a clear message and non-zero exit, does not kill the editor. (Task 1)
- Log with zero error lines but a crash marker or a missing "ready" marker: reported as failure, not pass. (Task 2)
- Two editors open, one on another project: `live` and the editor check only consider this project's. (Task 1, Task 5)
- `live` commands with no editor running: clear "no editor reachable" message and non-zero exit, no hang. (Task 5)
- `shot` when the arena never spawns (timeout): fails and keeps the log, does not write an empty or stale image. (Task 4)

---

### Task 1: Dispatcher, shared helpers, `build`, `log`

**Files:**
- Create: `scripts/ue`, `scripts/lib/common.sh`, `scripts/lib/filter_log.py`, `scripts/lib/noise_allowlist.txt`, `scripts/tests/selftest.sh`, `scripts/tests/fixtures/build_ok.log`, `build_fail.log`, `editor_crash.log`

**Interfaces:**
- Produces: `scripts/lib/common.sh` exports `ENGINE_ROOT`, `PROJECT_DIR`, `UPROJECT`, `LOG_DIR` (`Saved/AgentLogs`, created on demand), and `editor_running()` (returns 0 if a process whose arguments contain `$UPROJECT` is an Unreal editor).
- Produces: `python3 scripts/lib/filter_log.py <logfile> [--allowlist F]` prints `ERRORS: n`, `WARNINGS: n`, `CRASH: yes|no` then the error lines, and exits 0 only when errors are 0 and no crash.
- Produces: `scripts/ue <subcommand> [args]` dispatches to `scripts/lib/cmd_<subcommand>.sh`. Unknown subcommand prints usage and exits 2.

- [ ] **Step 1: Write failing self-tests** in `scripts/tests/selftest.sh`: `filter_log.py` exits 0 on `build_ok.log`, exits 1 with `ERRORS: 1` on `build_fail.log`, exits 1 with `CRASH: yes` on `editor_crash.log` even with zero error lines, and ignores a line listed in the allowlist. Create the three small fixture logs with real UE log line shapes (`LogXxx: Error: ...`, `Fatal error:`).
- [ ] **Step 2: Run** `bash scripts/tests/selftest.sh`. Expected: FAIL, `filter_log.py` missing.
- [ ] **Step 3: Implement `scripts/lib/filter_log.py`** per the interface. Count lines matching `: Error:` and `error:` (compiler) as errors, `: Warning:` as warnings, and `Fatal error`, `Assertion failed`, `Crash` markers as crash.
- [ ] **Step 4: Run self-tests.** Expected: PASS.
- [ ] **Step 5: Implement `scripts/lib/common.sh` and the `scripts/ue` dispatcher**, plus `cmd_build.sh` and `cmd_log.sh`. `cmd_build.sh` calls `editor_running` first and exits 3 with a message if true. Otherwise runs `Build.sh SkirmishSandboxEditor Mac Development -project=$UPROJECT -WaitMutex`, tees output to `$LOG_DIR/build.log`, then runs `filter_log.py` and prints `BUILD PASS` or `BUILD FAIL`. `cmd_log.sh [n]` runs `filter_log.py` against the newest `Saved/Logs/*.log` and shows the last n error lines (default 20).
- [ ] **Step 6: Verify with the real engine.** Run `scripts/ue build`. Expected: `BUILD PASS`. If it fails, fix the cause first (see Global Constraints). Then, with an editor open on this project, run it again. Expected: exit 3 and the refusal message.
- [ ] **Step 7: Commit** `scripts/` as `feat: add ue dispatcher with build and log commands`.

### Task 2: `Sandbox.Dump` and `run`

**Files:**
- Modify: `Source/SkirmishSandbox/SkirmishSandbox.Build.cs` (add `Json`, `JsonUtilities`), `SandboxController.h`, `SandboxGameMode.h`
- Create: `Source/SkirmishSandbox/Private/SandboxDebug.cpp`, `scripts/lib/cmd_run.sh`

**Interfaces:**
- Consumes: Task 1 helpers and `filter_log.py`.
- Produces: console command `Sandbox.Dump`, registered with `FAutoConsoleCommandWithWorldAndArgs` and compiled out when `UE_BUILD_SHIPPING`. It finds the world through `GEngine->GetWorldContexts()` preferring the Game or PIE world, so it works standalone and in editor play. It writes `Saved/AgentLogs/state.json` and logs `SANDBOX_DUMP_BEGIN`, the JSON, then `SANDBOX_DUMP_END` at `Display` verbosity.
- Produces JSON shape: `{"activeSlot": int, "arena": {"sizeMeters": [20,20]}, "dummies": [{"slot": int, "location": [x,y,z], "yaw": float, "speed": float, "possessed": bool}]}`.
- Produces accessors: `ASandboxController::GetSquad() const -> const TArray<TObjectPtr<ASandboxDummy>>&` and `ASandboxGameMode::ArenaSizeMeters` as a public `static constexpr float`. These are the only gameplay-class changes.
- Produces: `scripts/ue run [seconds]` (default 20).

- [ ] **Step 1: Write the failing check.** Add to `selftest.sh` a test that `cmd_run.sh` classifies a fixture log containing `SANDBOX_DUMP_BEGIN`/`END` with four dummies as pass, and a fixture without the markers as fail (missing "ready" marker means fail). Add the two fixtures.
- [ ] **Step 2: Run self-tests.** Expected: FAIL, `cmd_run.sh` missing.
- [ ] **Step 3: Implement the accessors and `SandboxDebug.cpp`** per Interfaces.
- [ ] **Step 4: Implement `cmd_run.sh`.** Launch `UnrealEditor -game $UPROJECT -ExecCmds="Sandbox.Dump" -log -unattended`, kill it after N seconds, filter the log, require the dump markers and a parsable `state.json` with 4 dummies. Print the summary plus the parsed positions.
- [ ] **Step 5: Run self-tests, then `scripts/ue build && scripts/ue run 20` against the real engine.** Expected: `RUN PASS` with four dummies listed, and `Saved/AgentLogs/state.json` present.
- [ ] **Step 6: Commit** as `feat: add Sandbox.Dump state command and ue run`.

### Task 3: Automation tests and `test`

**Files:**
- Create: `Source/SkirmishSandbox/Private/Tests/SandboxPlayTests.cpp`, `scripts/lib/cmd_test.sh`

**Interfaces:**
- Consumes: the accessors from Task 2.
- Produces: automation tests named `SkirmishSandbox.Spawn.FourDummiesInsideArena`, `SkirmishSandbox.Switch.SelectByIndexAndCycle`, `SkirmishSandbox.Move.OnlyPossessedMoves`, all with `EAutomationTestFlags::EditorContext | ProductFilter`.
- Produces: `scripts/ue test [filter]` (default filter `SkirmishSandbox`).

- [ ] **Step 1: Write the three tests** (they fail: no world helper yet). Assertions: exactly 4 dummies and each location inside ±10 m on X and Y; calling the controller's slot selection for slots 0–3 and `SelectNext` leaves `GetActiveSlot()` equal to the slot and the possessed pawn equal to `GetSquad()[slot]`; after applying forward input for a fixed number of ticks, the possessed dummy's location differs from its start and the other three are unchanged.
- [ ] **Step 2: Run** `scripts/ue test`. Expected: FAIL (tests not yet runnable).
- [ ] **Step 3: Implement a test-world helper** that creates a game world with `ASandboxGameMode`, begins play and ticks it. Selection methods are private, so make the tests friends or add a public `SelectSlot`. Choose the smaller change.
- [ ] **Step 4: Implement `cmd_test.sh`:** run `UnrealEditor-Cmd $UPROJECT -ExecCmds="Automation RunTests <filter>; Quit" -unattended -nop4 -log -ReportExportPath=$LOG_DIR/test-report`, parse the report JSON into a pass/fail table, exit non-zero on any failure or if zero tests ran.
- [ ] **Step 5: Run `scripts/ue build && scripts/ue test`.** Expected: three tests pass. Break one assertion temporarily to confirm a failure is reported, then revert.
- [ ] **Step 6: Commit** as `feat: add automation tests and ue test`.

### Task 4: `shot`

**Files:**
- Create: `scripts/lib/cmd_shot.sh`

**Interfaces:**
- Produces: `scripts/ue shot [out.png]` (default `Saved/AgentLogs/shot.png`) prints the output path.

- [ ] **Step 1: Write the failing self-test:** with a fixture log missing the arena-ready marker, `cmd_shot.sh --classify <log>` exits 1 and no image is promised.
- [ ] **Step 2: Run self-tests.** Expected: FAIL.
- [ ] **Step 3: Implement `cmd_shot.sh`.** Launch `-game` with `-ExecCmds="Sandbox.Dump"` to mark readiness, wait for the `SANDBOX_DUMP_END` marker, issue `HighResShot` through a delayed console command, wait for the PNG in `Saved/Screenshots/MacEditor/`, copy it to the output path, quit. Fail and keep the log on timeout. Delete any stale image at the target first.
- [ ] **Step 4: Run `scripts/ue shot` and open the image with the Read tool.** Expected: arena and four dummies visible. Then force a timeout (`scripts/ue shot` with an impossible wait) and confirm it fails without writing an image.
- [ ] **Step 5: Commit** as `feat: add ue shot`.

### Task 5: `py` and the live editor bridge

**Files:**
- Modify: `Config/DefaultEngine.ini` (add the remote execution settings only)
- Create: `scripts/lib/cmd_py.sh`, `scripts/lib/cmd_live.sh`, `scripts/lib/live_client.py`

**Interfaces:**
- Consumes: the engine's `Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python/remote_execution.py` (`RemoteExecution`).
- Produces: `python3 scripts/lib/live_client.py <status|exec|shot|dump> [args]` printing results to stdout and exiting 0 on success, 4 when no editor for this project is reachable.
- Produces: `scripts/ue py <script.py>` (headless `UnrealEditor-Cmd -ExecutePythonScript`), and `scripts/ue live status|py|shot|dump`.

- [ ] **Step 1: Write failing self-tests:** `live_client.py status` with no editor running exits 4 with "no editor reachable" within 10 seconds.
- [ ] **Step 2: Run self-tests.** Expected: FAIL.
- [ ] **Step 3: Add the settings** under `[/Script/PythonScriptPlugin.PythonScriptPluginSettings]`: remote execution enabled, multicast bind address and unicast bind address `127.0.0.1`, TTL 0. Stage only this hunk with `git diff` filtered into a patch and `git apply --cached`, never `git add` of the whole file.
- [ ] **Step 4: Implement `live_client.py`** using `RemoteExecution`: discover nodes, pick the one whose project path matches this project, run the given Python, return its output. `shot` triggers `HighResShot` in the active viewport or play session and copies the PNG. `dump` runs `Sandbox.Dump` through the editor and reads `state.json`.
- [ ] **Step 5: Implement `cmd_py.sh` and `cmd_live.sh`** as thin wrappers.
- [ ] **Step 6: Verify against the real editor.** Ask the user to open the project, then run `scripts/ue live status`, `scripts/ue live py -c "print(unreal.SystemLibrary.get_engine_version())"`, and during Play `scripts/ue live dump`. Expected: reachable, version printed, four dummies reported. Also run `scripts/ue py` with a trivial script.
- [ ] **Step 7: Commit** scripts and the ini hunk as `feat: add py command and live editor bridge`.

### Task 6: Documentation and recorded verification

**Files:**
- Modify: `docs/development-workflow.md`, `docs/decisions.md`, `docs/current-state.md`, `docs/architecture.md`, `AGENTS.md`

- [ ] **Step 1: Document every `scripts/ue` subcommand** in `development-workflow.md` with one example each, the editor-must-be-closed rule for `build`, and that `run`/`shot` open a visible window.
- [ ] **Step 2: Add a decision entry** in `decisions.md`: A + B chosen, third-party MCP rejected, with reasons from the spec.
- [ ] **Step 3: Update `current-state.md`** verification table with the actual commands and outcomes observed in Tasks 1–5, including anything that failed.
- [ ] **Step 4: Add one line to `AGENTS.md`** pointing agents at `scripts/ue` for verification, and mention `Sandbox.Dump` in `architecture.md`.
- [ ] **Step 5: Commit** as `docs: document agent verification tooling`.
