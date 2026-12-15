# Project instructions

Start with [the project wiki](docs/index.md) and [current state](docs/current-state.md). Read [game design](docs/game-design.md), [architecture](docs/architecture.md) and [development workflow](docs/development-workflow.md) before changing gameplay. Consult [the roadmap](docs/roadmap.md) and [decisions](docs/decisions.md) for scope.

## Scope

- Build the smallest playable increment. The current milestone is local movement and switching among four dummies.
- Keep gameplay independent of setting, visual theme and final game name.
- Target PC first. Keep future console support in mind without implementing platform-specific systems prematurely.
- Preserve the user's changes. Inspect the working tree before editing and coordinate ownership of shared files.
- Keep generated Unreal folders out of source control. Use Unreal Editor for binary assets and Git LFS for tracked Unreal assets.
- Explain editor actions in small steps suitable for an experienced software developer learning Unreal.
- Verify changes with an editor build and the manual play check in docs/development-workflow.md when possible. Report checks that could not run.
- Do not claim a build or play test passed without observing it. Use `scripts/ue` to observe (see docs/development-workflow.md#agent-verification-tools).

## Git

- Always commit finished work and merge it into `dev` without asking, so the user can see it in the editor. Never push to or merge into `main`.

## Handoff

Update the relevant wiki page and docs/current-state.md when implementation or verification status changes. Record consequential decisions in docs/decisions.md. Keep tool-specific instructions short and point them here.
