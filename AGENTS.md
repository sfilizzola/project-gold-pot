# Project instructions

Start with [the project wiki](docs/index.md) and [current state](docs/current-state.md). To find code, read [the code map](docs/code-map.md) first and open only what it points to; do not read the whole module. Read [game design](docs/game-design.md), [architecture](docs/architecture.md) and [development workflow](docs/development-workflow.md) before changing gameplay. Consult [the roadmap](docs/roadmap.md) and [decisions](docs/decisions.md) for scope.

## Scope

- Build the smallest playable increment. The current milestone is local movement and switching among four characters.
- Keep gameplay independent of setting, visual theme and final game name.
- Target PC first. Keep future console support in mind without implementing platform-specific systems prematurely.
- Preserve the user's changes. Inspect the working tree before editing and coordinate ownership of shared files.
- Keep generated Unreal folders out of source control. Use Unreal Editor for binary assets and Git LFS for tracked Unreal assets.
- Explain editor actions in small steps suitable for an experienced software developer learning Unreal.
- Verify changes with an editor build and the manual play check in docs/development-workflow.md when possible. Report checks that could not run.
- A normal build compiles uncommitted files on their own, so a name clash can show up only after committing. Before saying a change builds, run the engine's Build.sh with `-DisableAdaptiveUnity` (the command is in docs/development-workflow.md).
- Do not claim a build or play test passed without observing it. Use `scripts/ue` to observe (see docs/development-workflow.md#agent-verification-tools).

## New features and other new code

- Use the `/ponytail:ponytail` skill for every code change, new code and rewrites alike: the smallest change that fully does the job. A tool without the skill follows that same aim.
- While working, run `scripts/ue build && scripts/ue test --changed` after each step. Run the full `scripts/ue test` once, as the last step of each feature (a small fix included), before reporting it finished.
- Try to keep each source file under 600 lines (tests aside). When a file you touched is over, tell the owner in your report that it probably needs a refactor. It is a warning, not a failure: do not split a file only to get under.
- Follow the area layout. Put code in the area [the code map](docs/code-map.md) gives its job, its tests in `<Area>/Tests/` named `SkirmishSandbox.<Area>.…`, and include project headers as `"Area/File.h"`.
- One class, one job. A new job gets its own component or class; do not add it to the controller, the character or another class because it is handy.
- An area may include only its own layer and earlier ones (see [architecture](docs/architecture.md#where-code-lives)). `scripts/lib/boundary_baseline.txt` is empty: fix an include that breaks the order, never list it there.
- `Source/SkirmishSandbox/Game` assembles the game (controller, game mode, launch flags). It holds setup and input binding, never game logic.
- `Skirmish` names the game, `Sandbox` only the unit sandbox, and `Army` only an Army.
- Look in the code map and the area for something that already does the job before writing it again.
- When you add, rename or remove a source file, update its row in the code map; `scripts/ue test` fails until you do.

## Running the game

- "Run the game" means launch it with no launch flags at all (no `-SandboxTeam=`, `-SandboxAttack` or other `-Sandbox*` options), so the player sees the normal flow, starting at the main menu. Do not add resolution or log flags beyond what is needed to open a window.
- Use the flags only when the user says "run sandbox with X, Y and Z": pass exactly the parameters they list and nothing else.

## Git

- Always commit finished work and merge it into `dev` without asking, so the user can see it in the editor. Never push to or merge into `main`.

## Git workflow

- Never use git worktrees: no `EnterWorktree`, no `isolation: "worktree"` on agents, no `superpowers:using-git-worktrees`.
- Work directly in the main checkout, either on `dev` or on a branch created from it (`git switch -c <name> dev`). Merge back into `dev`.


## Handoff

Update the relevant wiki page and docs/current-state.md when implementation or verification status changes. Record consequential decisions in docs/decisions.md. Keep tool-specific instructions short and point them here.

## 3D characters

Always follow the [army production guide](SourceArt/Armies/Army_Art_Standard.md) in order for every 3D character. Check [art direction](docs/art-direction.md) and the closest [existing master](SourceArt/Armies/README.md) first. Show front, profile, rear and formation views for owner approval of silhouette, proportions and colors before rigging. Keep unapproved work marked as draft. Follow the guide through mesh cleanup, rigging, motion and contact checks, distance versions and handoff. Include the marked Blender review timeline, preview reel and saved measurements. Report engine validation separately.

## HUD art

Before creating a screen, menu, text field or popup, follow [the UI style guide](docs/menu-style.md) and compare with its interactive reference.

Before making or adding HUD art, read [docs/hud-assets.md](docs/hud-assets.md): what is needed, how it should look and where the files go.
