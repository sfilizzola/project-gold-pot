# Project decisions

## Gameplay before theme

The user wants a small tactical skirmish game inspired by tabletop skirmish play and third-person squad games. Establish the movement and command loop before choosing a setting, art style or final name.

## PC first

Target PC initially. Keep future consoles in mind while deferring platform-specific work until the gameplay is clearer.

## C++ foundation with room for Blueprints

Use a native C++ runtime module for the prototype's movement, possession and game rules. Introduce Blueprints when visual tuning or authored presentation becomes useful. The figures now use the Fab Stickman skeletal mesh (replacing the engine-shape figures) and generated walk/idle animation sequences (scripts/create_stickman_anims.py), because the pack ships no animations.

## Shared agent context

AGENTS.md is the shared entry point. CLAUDE.md and the Cursor project rule direct their tools to it. Durable design, architecture and verification details live in this wiki.

## Separate preview level

Keep the runtime sandbox usable in Entry and provide SandboxPreview for viewing geometry in the editor. The preview is currently intended for inspection. Integrating placed actors with runtime spawning remains future work if we want to play that map directly.

## Agent verification tooling

On 2026-12-15 we chose a command-line layer (`scripts/ue`: build, test, run, screenshot, headless Python) plus a live bridge to the open editor. The bridge is our own loopback-only server started by a Content/Python script, with a per-session token. Engine Python remote execution was tried and rejected on 2026-12-15: its multicast discovery only works on macOS when the editor binds 0.0.0.0, exposing code execution to the local network. A third-party Unreal MCP server was rejected: it is a large unvetted dependency, likely behind UE 5.9, and it would hide how Unreal works from a developer who is learning it. A visible game window during `run` and `shot` is acceptable. Design: docs/superpowers/specs/2026-12-15-agent-verification-tooling-design.md.

## Open decisions

- Which tactical order should be implemented first and how should units respond?
- How should points, unit roles and squad composition work?
- What are the match objectives and victory conditions?
- What multiplayer modes and authority model should the game support?
- When should hand-authored animations and an animation Blueprint replace the generated walk and idle sequences?

## Follow mode (2026-12-15)

F toggles a follow mode in the controller. The active dummy leads; the others walk to formation spots behind it using plain movement input from `ASandboxDummy::Tick`, with `bRunPhysicsWithNoController` so unpossessed dummies move. No AI controller or navmesh yet, so followers do not path around obstacles. The arena was enlarged from 20 m to 40 m for longer test walks.
