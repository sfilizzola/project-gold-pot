# C++ structure and area-based testing

Status: draft, awaiting the owner's approval. Nothing here is built.

## Intent

The owner is afraid that the code will get out of control as the game grows, and every feature already loses time to running all the tests. The aim is code split by area, with shared classes reused, so that a change runs the tests of its area. A movement change runs movement tests; map tests wait until the feature is finished.

## Goals

- A change to one area runs that area's tests. The full suite runs once, as the last step of each feature.
- Folders say what code is for, and tests sit with the code they check.
- All the code is separated by area, and each class has a single responsibility.
- Repeated code has one home.
- Rules in `AGENTS.md` keep new work in this shape.

## Non-goals

- More than one Unreal runtime module. It stays possible later.
- Changes in gameplay, controls, look or tuning.
- Rewriting what tests check or cutting their coverage. Their calls change where a class is split.

## Anti-goals

- A selection that says "pass" while skipping tests the change could break, because of a file it did not recognise.
- One large move-and-rewrite commit that cannot be checked.

## Constraints

- Unreal 5.9, one runtime module plus the editor module `SkirmishSandboxUIGen`, which includes the runtime module's UI headers.
- Work on `dev`, without worktrees. Never `main`.
- No new features until all three phases are done (owner's decision, 2026-12-28): organising the code comes first. Bug fixes are still made.
- Moving a `UCLASS`, `USTRUCT` or `UENUM` between folders is safe for assets while its name and module stay the same. Renaming one needs a core redirect.
- Tests need the editor closed, and starting a headless editor takes about 20 seconds.

## Approaches

| Approach | Gain | Cost |
| --- | --- | --- |
| 1. Map files to test groups, no restructuring | Quick | A change in the large classes still runs almost everything |
| **2. Domain folders, tests to match, one module** (chosen) | The folder decides the tests, and each split sharpens it | Boundaries rest on rules, review and an include check |
| 3. One module per domain | The build rejects a forbidden dependency | The controller and the components that call back into it must be untangled first |

The owner chose 2.

## Today

- About 330 tests. Test names do not follow areas: movement is under `Move`, `MoveOrder`, `Follow`, `Stance` and unprefixed command tests. Plans ask for the whole suite at each step.
- `scripts/ue test [filter]` passes the filter to `Automation RunTests`, which accepts several joined by `+`; `^` anchors the start of a name.
- `ASandboxController` owns and ticks orders, sight, battle and outcome. `ArmyBattleComponent` and `ArmySightComponent` cast their owner back to it. `Private/Tests/SandboxTestWorld.h` repeats the tick loop.
- `ASandboxDummy` (about 1150 lines) holds art loading, movement, attack choice, thrown weapons, visibility and the camera rig.
- `Public/` and `Private/` are flat apart from `UI` and `Tests`.

## Design

### Folders

One folder per area under `Source/SkirmishSandbox/`, holding headers and sources together with a `Tests/` folder inside. `Public/` and `Private/` go away. The test group is the folder name: `SkirmishSandbox.<Area>.<Test>`.

| Area | Holds |
| --- | --- |
| Army | Rules, teams, settings, match arithmetic |
| Map | Plan, terrain, scatter, shapes, pathfinder, generated map, arena, sky |
| Characters | The character: its body, animation and projectiles |
| Movement | Formations, placement, deploy areas, and movement split out of the figure |
| Combat | Battle, blows, target choice, and attacking split out of the figure |
| Sight | Who sees whom, scouted ground |
| Orders | Group orders |
| Match | Game mode and the match loop |
| Player | Controller, camera, gamepad, debug dump |
| UI | HUD and menus |
| Sandbox | Unit sandbox, test course, combat log |
| TestSupport | The test world and shared test helpers |

Dependencies point from later to earlier in this order:

1. Army
2. Map
3. Movement
4. Characters
5. Combat
6. Sight
7. Orders
8. Match
9. Player, UI, Sandbox

An area may use its own layer and the layers before it. Tests and TestSupport may use anything.

### Boundary check

Added in phase 2, once the folders exist (owner's decision, 2026-12-28). A script reads each file's `#include` lines and fails when one names a later layer. It runs with every `scripts/ue test`, without the editor. Today's violations are on an explicit list: a new one fails, and so does a listed one that no longer exists, so the list only gets shorter. Phase 3 is done when it is empty. The check sees includes only; whether a class has one job is still judged in review, against the table under Phases.

### Choosing tests

`scripts/ue test --changed` takes the files that differ from the last tested state that passed. The record is a snapshot of the working tree (a git tree kept under `refs/ue/last-passed`), not a commit, because tests run before committing. A passing full or selected run moves it, so one feature's files do not widen the next one's selection; a failing one drops it, and both build first. With no record it runs everything; `main` is far behind `dev` and is not used as a fallback. A table in `scripts/lib/` maps each folder to test groups:

- A folder runs its own group.
- `Map` also runs `Movement`, which depends on the pathfinder.
- `Characters` also runs `Movement` and `Combat`.
- `Army`, `TestSupport`, `*.Build.cs`, `Config/`, `Content/` and **any file the table does not know** run everything.
- Documents, `scripts/` (which have their own tests) and `SourceArt/` run nothing.
- Until phases 2 and 3, a file that mixes areas runs each of them. `SandboxDummy` also runs `Sight` and `Player`.

The table lists only these dependents, on purpose (builder's-check call). Other direct dependencies exist: a change in Sight or Orders can break Combat, and most areas can break Match. Those show at the full run that ends the feature. A pair that breaks this way more than once gets added to the table.

It prints the groups it chose and why before running them. `scripts/ue test` with no argument stays the full suite.

The full suite runs split by area across several headless editors at once (owner's decision, 2026-12-28; the Mac has 12 cores and 48 GB). The run fails if any test the engine lists is missing from the merged reports, names the shard that failed, and never retries on its own, so a test that only fails under load stays visible. The selection logic is a small Python file with its own tests in `scripts/tests/`.

### When each runs

- Each step of a task: build, then `scripts/ue test --changed`.
- As the last step of each feature, a small fix included, before it is reported finished: the full suite. Owner's decision, 2026-12-28. It replaces "before a build", which never happens today: `main` is at the initial baseline and there is no packaging step.

`AGENTS.md` and `docs/development-workflow.md` say so, and new plans follow them.

### Phases

Each phase gets its own implementation plan, is merged into `dev` in small commits, and ends with the full suite passing with the same number of tests or more. So does each step of phase 3.

1. **Faster testing.** Rename tests into the area groups, using today's files; add `--changed` and its table (mapping current file paths to areas until phase 2); change the rules. Fix `SandboxDebug.cpp`, whose step-name list has four entries for seven steps.
2. **Folders.** Move files with `git mv`, fix includes, split test files that mix areas, gather repeated test helpers into `TestSupport`. No behaviour change. The table becomes the plain folder mapping.
The last step of phase 2 is the rename (owner's decisions, 2026-12-28), after the files have moved and before anything is split:

- `Skirmish` means the game and `Sandbox` means only the unit sandbox. Every type and file named `Sandbox*` that is not part of the unit sandbox becomes `Skirmish*`.
- `ASandboxDummy` becomes `ASkirmishCharacter`, and "dummy" goes from variables and methods. It dates from the four test dummies.
- The module and project stay `SkirmishSandbox`; launch flags and `SANDBOX_` log lines stay.
- Each renamed reflected type gets a `CoreRedirects` entry. Scripts and living documents follow. The commit holds renames only.
- Checked with a build, the full suite, `scripts/ue run`, loading both maps, opening every widget and animation blueprint, and the owner clicking through the menus and playing a match.

3. **Splits.** Every class ends with one job. In this order, each its own commit series:

| Step | Today | Becomes |
| --- | --- | --- |
| 3.1 Match loop | The controller owns and ticks orders, sight, battle and outcome; battle and sight cast back to it | A match component in `Match` with one `Advance()`, used by the game and the test world |
| 3.2 Groups | `UGroupCommandComponent` also holds group membership, the health pool, damage and formations | Membership and health in `Characters`, formations in `Movement`, sandbox posts and patrols in `Sandbox`; the component keeps orders. Combat damages groups without depending on Orders |
| 3.3 Character | `ASandboxDummy` holds art, movement, attacking, throwing, visibility and camera | The actor keeps identity and body. Movement, attack, thrown weapon and camera rig become components |
| 3.4 Controller | One class across six files | The controller binds input and passes it on. Camera and tactical view, selection and order gestures, gamepad, arranging, menu flow, team builder and unit sandbox each become a component in their area, with the current step owned by menu flow |
| 3.5 Game mode | Match setup, map lifetime, spawning, menu cameras, launch flags and debug timers | It keeps match setup; spawning, launch flags and debug capture get their own classes |
| 3.6 HUD | Widgets also walk actors and query enemy orders | Widgets read only `FSandboxHudState` |
| 3.7 Reuse | Repeated code | One home each: nearest seen foe, open-ground check, surface gap, group footprint, Army display names, unit portrait by role |

Callers, tests included, use the new class directly; the old class keeps no forwarding methods. Pure functions that already have one job stay as they are.

## Verification

- Phase 1: the full suite's test count matches before and after renaming; changing one file in each area picks the expected groups; an unknown file picks everything.
- Phases 2 and 3: build, full suite, `scripts/ue run`, and a screenshot of a match. In phase 3 the owner does a play check after 3.3 and after 3.4, because input, camera and movement feel are not fully covered by tests.

## Left to the builder

File-by-file placement, component and method names, the table's format, how include paths are set up.

## Risks

- A change in one area can break another, including direct dependents left out of the table, and show only at the full run that ends the feature.
- Until phase 3, a change to the figure still runs several groups.
- Phase 3 touches most of the code and many tests, and nothing new is playable until it is done.

## Added after approval

- The rename step also replaces `Army` with `Skirmish` where it means the match on the field, not an **Army** (battle, combat, sight, match and deployment code). Code in the `Army` area keeps its names.
- `Movement`, `Characters` and `Combat` are no longer one layer: each may use the ones before it, in that order. `Player`, `UI` and `Sandbox` stay one layer until the phase 3 plan splits the controller.
- Folders: Epic's [modules page](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-modules) says a game's primary module, at the end of the dependency chain, does not need `Public`/`Private`, so one folder per area fits it. It gives no rule for organising by feature inside a module.
- Phase 3 (owner's decision, 2026-12-28): a character's own attack behaviour lives in `Characters`, not `Combat`. The character creates it, and `Characters` may not include `Combat`, which keeps the Group-against-Group battle.
- Phase 3 (owner's decision, 2026-12-28): a new top area, `Game`, holds the controller and the game mode, which assemble everything. No game logic goes there.
- Phase 3 (owner's decision, 2026-12-28): a source file over 600 lines (tests aside) is a warning to the owner that it probably needs a refactor, never a failure. `AGENTS.md` asks new code to stay under it.
