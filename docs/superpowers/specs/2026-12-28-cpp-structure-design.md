# C++ structure and area-based testing

Status: draft, awaiting the owner's approval. Nothing here is built.

## Intent

The owner is afraid that the code will get out of control as the game grows, and every feature already loses time to running all the tests. The aim is code split by area, with shared classes reused, so that a change runs the tests of its area. A movement change runs movement tests; map tests wait until a build is made.

## Goals

- A change to one area runs that area's tests. The full suite runs before a build.
- Folders say what code is for, and tests sit with the code they check.
- The large classes are split so that an area's code is in that area's files.
- Repeated code has one home.
- Rules in `AGENTS.md` keep new work in this shape.

## Non-goals

- More than one Unreal runtime module. It stays possible later.
- Changes in gameplay, controls, look or tuning.
- Rewriting tests or cutting their coverage.
- Splitting every part of `ASandboxController` (camera, gestures, arranging, menus, builder). These are follow-ups.

## Anti-goals

- A selection that says "pass" while skipping tests the change could break, because of a file it did not recognise.
- One large move-and-rewrite commit that cannot be checked.

## Constraints

- Unreal 5.9, one runtime module plus the editor module `SkirmishSandboxUIGen`, which includes the runtime module's UI headers.
- Work on `dev`, without worktrees. Never `main`.
- Moving a `UCLASS`, `USTRUCT` or `UENUM` between folders is safe for assets while its name and module stay the same. Renaming one needs a core redirect, so nothing is renamed here.
- Tests need the editor closed, and starting a headless editor takes about 20 seconds.

## Approaches

| Approach | Gain | Cost |
| --- | --- | --- |
| 1. Map files to test groups, no restructuring | Quick | A change in the large classes still runs almost everything |
| **2. Domain folders, tests to match, one module** (chosen) | The folder decides the tests, and each split sharpens it | Boundaries rest on rules and review |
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
| Units | The figure, its animation, bodies, projectiles |
| Movement | Formations, placement, deploy areas, and movement split out of the figure |
| Combat | Battle, blows, target choice, and attacking split out of the figure |
| Sight | Who sees whom, scouted ground |
| Orders | Group orders |
| Match | Game mode and the match loop |
| Player | Controller, camera, gamepad |
| UI | HUD and menus |
| Sandbox | Unit sandbox, test course, combat log, debug dump |
| TestSupport | The test world and shared test helpers |

Dependencies point from later to earlier in this order: Army, Map, Units with Movement and Combat, Sight, Orders, Match, Player, UI. Sandbox may use anything. Gameplay areas do not include Player or UI headers. Where today's code breaks this and a step below does not fix it, it is recorded in `docs/architecture.md`.

### Choosing tests

`scripts/ue test --changed` takes the files that differ from the last commit whose tests passed, including uncommitted and untracked files. A passing run moves that record forward when the tree is clean, whether it was a full or a selected run, so one feature's files do not widen the next one's selection (builder's-check call). With no record it runs everything; `main` is far behind `dev` and is not used as a fallback. A table in `scripts/lib/` maps each folder to test groups:

- A folder runs its own group.
- `Map` also runs `Movement`, which depends on the pathfinder.
- `Units` also runs `Movement` and `Combat`.
- `Army`, `TestSupport`, `*.Build.cs`, `Config/`, `Content/` and **any file the table does not know** run everything.
- Documents and `SourceArt/` run nothing.

The table lists only these dependents, on purpose (builder's-check call). Other direct dependencies exist: a change in Sight or Orders can break Combat, and most areas can break Match. Those show at the full run before a build. A pair that breaks this way more than once gets added to the table.

It prints the groups it chose and why before running them. `scripts/ue test` with no argument stays the full suite. The selection logic is a small Python file with its own tests in `scripts/tests/`.

### When each runs

- Each step of a task: build, then `scripts/ue test --changed`.
- Before merging `dev` into `main`, or making a packaged build: the full suite.

`AGENTS.md` and `docs/development-workflow.md` say so, and new plans follow them.

### Phases

Each phase gets its own implementation plan, is merged into `dev` in small commits, and ends with the full suite passing with the same number of tests or more.

1. **Faster testing.** Rename tests into the area groups, using today's files; add `--changed` and its table (mapping current file paths to areas until phase 2); change the rules. Fix `SandboxDebug.cpp`, whose step-name list has four entries for seven steps.
2. **Folders.** Move files with `git mv`, fix includes, split test files that mix areas, gather repeated test helpers into `TestSupport`. No behaviour change. The table becomes the plain folder mapping.
3. **Splits.** In this order, each its own commit series:
   - The match loop moves from the controller to a match component with one `Advance()`; battle and sight stop casting to the controller, and the test world calls the same loop.
   - Movement leaves `ASandboxDummy` for a component in `Movement`.
   - Attacking and thrown weapons leave it for components in `Combat`.
   - Repeated production code gets one home: nearest seen foe, open-ground check, surface gap, group footprint, Army display names, unit portrait by role.

## Verification

- Phase 1: the full suite's test count matches before and after renaming; changing one file in each area picks the expected groups; an unknown file picks everything.
- Phases 2 and 3: build, full suite, `scripts/ue run`, and a screenshot of a match. Phase 3 also gets a play check by the owner.

## Left to the builder

File-by-file placement, component and method names, the table's format, how include paths are set up.

## Risks

- A change in one area can break another, including direct dependents left out of the table, and show only at the full run before a build.
- Until phase 3, a change to the figure still runs several groups.
