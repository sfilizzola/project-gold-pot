# Skirmish Sandbox

A gameplay-first Unreal Engine 5.9 prototype for a small third-person squad skirmish game. The final game name and setting are open.

## First run

Use Unreal Engine 5.9, the platform's C++ toolchain and Git LFS. From the project root in macOS Terminal or Windows Git Bash, run

```sh
git lfs pull
scripts/ue play
```

This builds the editor target locally and starts the game at the main menu. To work in Unreal Editor, run `scripts/ue build` and open `SkirmishSandbox.uproject`. See [the development guide](docs/development-workflow.md) for engine paths and switching computers.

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
