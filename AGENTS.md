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
- While working, run `scripts/ue build && scripts/ue test --changed` after each step. It runs only the areas the branch touched, and that is enough to report a feature finished. Never run the full `scripts/ue test` on a feature branch or on `dev`; it belongs to a release, on `staging` and again on `main`. Name in your report any file it left for the full run.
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

- Permanent branches: `main` (released), `staging` (the release under test) and `dev` (approved features and plans). Never build a feature or a fix in any of them.
- Designs, plans and documents that belong to no feature in progress are committed directly to `dev`. Everything else, small fixes included, gets a branch from the latest `dev`: `feature/<name>`, `fix/<name>` or `art/<name>`.
- Each such branch is built in its own folder: `git worktree add worktrees/<name> -b <type>/<name> dev`, then `git -C worktrees/<name> lfs pull`. Never create a worktree anywhere else; do not use `EnterWorktree`, `isolation: "worktree"` or `superpowers:using-git-worktrees`, which hide them.
- Run every command for a branch, `scripts/ue` included, inside its worktree. Commit finished work there without asking.
- One agent per folder, at most two worktrees, and never the same Unreal asset edited in two of them.
- To ask for approval: commit everything, merge the latest `dev` into the branch, run `scripts/ue test --changed`, and give the owner the full path of the `.uproject` to open.
- Merge into `dev` only after the owner clearly approves, following [the workflow](docs/development-workflow.md#branches-and-worktrees). A rejected branch and its folder stay until the owner says to delete them.
- `staging` and `main` change only when the owner asks for a release. Never commit on them directly.
- Push only `main`, `staging` and `dev`. Never force: if a cleanup command refuses, stop and tell the owner. `git branch -D` is only for a rejected branch the owner asked to delete. Never run `git clean -ffdx` in the main folder.

## Handoff

Update the relevant wiki page and docs/current-state.md when implementation or verification status changes. Record consequential decisions in docs/decisions.md. Keep tool-specific instructions short and point them here.

## 3D characters

Make or rebuild every 3D character with the [army art standard](SourceArt/Armies/Army_Art_Standard.md), one stage at a time. Read the unit's README status first, then [art direction](docs/art-direction.md) and the closest [existing master](SourceArt/Armies/README.md). Stop at every owner gate (drawing, rough shape, finished model, key poses, full motion, in Unreal) and wait for a clear yes. Research animation references before posing. "Rebuild the <unit>" runs the same stages on a draft; the current unit stays in the game until the last stage. Report engine validation separately. The [toolkit](SourceArt/Armies/Toolkit.md) has every command and how to start, resume or diagnose a unit. Skills in `.claude/skills/`: [read the drawing](.claude/skills/character-reference-analysis/SKILL.md), [model](.claude/skills/character-modeling/SKILL.md), [check against the drawing](.claude/skills/reference-validation/SKILL.md), and [blender-image-to-3d](.claude/skills/blender-image-to-3d/SKILL.md) for techniques at every stage, used [as the toolkit says](SourceArt/Armies/Toolkit.md#use-the-blender-image-to-3d-skill). Where they differ, the art standard decides. To have Meshy model and texture units instead, use [meshy-units](.claude/skills/meshy-units/SKILL.md).

## HUD art

Before creating a screen, menu, text field or popup, follow [the UI style guide](docs/menu-style.md) and compare with its interactive reference.

Before making or adding HUD art, read [docs/hud-assets.md](docs/hud-assets.md): what is needed, how it should look and where the files go.
