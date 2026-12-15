# Agent verification tooling — design

Status: approved by the user on 2026-12-15, including that a visible game window on their desktop is acceptable for `run` and `shot`. Date: 2026-12-15.

## Intent

Give the AI agent (Claude Code, Codex, Cursor) first-hand ways to observe what happens inside Unreal, so it can build, run, inspect and check the game itself instead of trusting that a change works. AGENTS.md forbids claiming a build or play test passed without observing it, and today nothing in the repo lets an agent observe anything. Every verification row in docs/current-state.md is unconfirmed for that reason.

The user wants the whole toolbox in one piece, not a phased rollout, so the agent can help throughout development.

## Goals

- One entry point, `scripts/ue`, with subcommands the agent can call and trust.
- Fail loud and small: each command prints a short pass/fail summary with only the relevant errors, and writes the full output to a log file under `Saved/AgentLogs/`.
- Work unattended (Approach A) and against the editor the user has open (Approach B).
- Let the agent assert game facts as text (dummy count, positions, possessed slot) through a state dump, with screenshots as a second source.
- Document usage in docs/development-workflow.md and record the decision in docs/decisions.md.

## Non-goals

- No third-party Unreal MCP server.
- No gameplay features. The state dump is the only new game code.
- No CI or remote build setup.
- No console or Windows support. macOS only for now.
- No exposure beyond localhost.

## Anti-goals

- Scripts that claim success on an ambiguous result. Unknown means fail.
- Anything that touches the user's open editor session destructively (saving, closing, overwriting levels) without being asked.
- Committing the Android File Server token in Config/DefaultEngine.ini.

## Constraints

- UE 5.9 at `/Users/Shared/Epic Games/UE_5.9`, Xcode 27.3, macOS.
- C++ rebuilds on Mac require the editor to be closed, so Approach B cannot build.
- Python plugin is enabled for the Editor target only. Remote execution ships with the engine (`remote_execution.py`) but needs enabling in project settings.
- Headless runs must still render for screenshots, so no `-nullrhi` in that mode.
- Each command-line Unreal start costs tens of seconds. Commands should do a lot per start.

## Approaches

- **A. Command-line scripts.** Fresh process per call. Reliable and unattended. Slow per call. Chosen as the foundation.
- **B. Live editor bridge.** Python remote execution to the running editor. Fast, shows what the user sees, needs the editor open and cannot build. Chosen for interactive work.
- **C. Third-party Unreal MCP.** Rejected: large unvetted dependency, likely behind UE 5.9, hides how Unreal works from a developer who is learning it.

The user chose A + B.

## Design

### Command surface

| Command | Approach | What it does |
| --- | --- | --- |
| `scripts/ue build` | A | Builds SkirmishSandboxEditor Mac Development. Prints errors and warnings only, plus result. Refuses if the editor is running. |
| `scripts/ue test [filter]` | A | Runs automation tests under the project prefix headlessly and prints a pass/fail table. |
| `scripts/ue run [seconds]` | A | Launches the game on the Entry map for N seconds, then quits. Reports crashes, errors and warnings, and runs the state dump. |
| `scripts/ue shot [out.png]` | A | Launches, waits for the arena to spawn, saves a screenshot, quits. |
| `scripts/ue py <script.py>` | A | Runs a Python script in a headless editor commandlet. |
| `scripts/ue log [n]` | A+B | Shows the last errors and warnings from the latest project log. |
| `scripts/ue live status` | B | Reports whether an editor is reachable. |
| `scripts/ue live py <script.py or -c code>` | B | Runs Python in the open editor through remote execution and returns its output. |
| `scripts/ue live shot [out.png]` | B | Screenshot of the editor viewport or active play session. |
| `scripts/ue live dump` | B | Runs the state dump in the active play session. |

### State dump (the one piece of game code)

A console command, `Sandbox.Dump`, in the game module writes a JSON object listing each dummy (slot, world location, rotation, speed, whether possessed), the controller's active slot, and the arena bounds. Output goes to the log between marker lines and to `Saved/AgentLogs/state.json`, so every command above can parse it. Registered only in non-shipping builds.

### Automation tests

A small set under the `SkirmishSandbox.` prefix that start a play world and assert: four dummies spawn inside the arena, slot switching by index and by cycling possesses the right dummy, and movement input changes the possessed dummy's location while others stay still. These automate the manual play check in docs/development-workflow.md.

### Files

- `scripts/ue`: dispatcher.
- `scripts/lib/`: shell and Python helpers for the engine path, log filtering and remote execution client.
- `Source/SkirmishSandbox/...`: the dump command and automation tests.
- `Config/DefaultEngine.ini`: enable Python remote execution on loopback only (see calls made during review). The existing uncommitted Android File Server block stays out of git.
- Docs updated as above.

### Safety

- `build` checks for a running editor and refuses to proceed.
- Live commands never save, close or open levels. They run what they are given.
- Remote execution is bound to localhost.

## Calls made during review (mine, for you to check)

- **Where the dump lives:** in the existing game module. The dummies, controller slots and arena already exist (ASandboxDummy, ASandboxController, ASandboxGameMode). Small read-only accessors may be added. The command finds its world from the engine's world contexts so it works in both standalone `-game` and editor play.
- **Entry map:** the default map is `Entry` and the game mode is set in DefaultEngine.ini. The arena and dummies spawn on Play with no input or menu needed. The build and play path is unverified today. If `scripts/ue build` fails on the first run, fixing that comes before the rest.
- **Remote execution settings:** they live under `[/Script/PythonScriptPlugin.PythonScriptPluginSettings]` in DefaultEngine.ini, not as a standalone feature. Bind to loopback with multicast TTL 0 so it stays local. Edit the file and commit only my hunk, leaving the uncommitted Android File Server block alone.
- **Pass/fail:** Error lines, crashes and non-zero exits fail. Warnings are reported but do not fail. A small allowlist file holds known engine noise.
- **Editor detection:** match processes whose arguments contain this project's `.uproject` path, so other open editors are ignored.
- **Game launch:** `run` and `shot` use `UnrealEditor -game` on the Editor build, so there is no separate Game target.
- **Approval:** nothing is built until you approve this doc.

## Left to the builder

- Exact Unreal command-line flags and automation framework hooks for UE 5.9.
- How to detect "arena has spawned" before taking a screenshot.
- Log filtering patterns.
- Whether screenshots use `HighResShot` or a Python-driven capture.
- Shell vs Python for the dispatcher. Keep dependencies at zero beyond system Python and the engine's own.

## Success

The agent can, with no human present, build the project, run the automation tests, launch the game, read the state dump and look at a screenshot. With the editor open it can inspect and screenshot the live session. Every verification row in docs/current-state.md can then be filled with real command output.
