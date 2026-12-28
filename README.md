# Skirmish Sandbox

A gameplay-first Unreal Engine 5.9 prototype for a small third-person squad skirmish game. The final game name and setting are open.

## First run

1. Build the editor target using the macOS command in [the development guide](docs/development-workflow.md).
2. Open `SkirmishSandbox.uproject` in Unreal Editor.
3. Press Play and click the viewport. Use WASD and the mouse to move and look. Press 1–4 to switch characters or Tab to cycle.

The runtime arena and characters are created during Play. For an editor view, open Content/Maps/SkirmishPreview.umap in the Content Browser. Use Entry for the current Play test to avoid duplicate actors.

## Project guide

Start with the [project wiki](docs/index.md) and [current state](docs/current-state.md).

- [Game design](docs/game-design.md)
- [Architecture](docs/architecture.md)
- [Roadmap](docs/roadmap.md)
- [Development workflow](docs/development-workflow.md)
- [Shared AI instructions](AGENTS.md)

## Layout

- `Source/` contains the runtime module and build targets.
- `Config/` contains project and input settings.
- `Content/` is reserved for Unreal assets.
- `docs/` contains design and development decisions.
- `.cursor/`, `CLAUDE.md` and `AGENTS.md` provide tool instructions.
