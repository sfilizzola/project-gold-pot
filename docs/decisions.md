# Project decisions

## Gameplay before theme

The user wants a small tactical skirmish game inspired by tabletop skirmish play and third-person squad games. Establish the movement and command loop before choosing a setting, art style or final name.

## PC first

Target PC initially. Keep future consoles in mind while deferring platform-specific work until the gameplay is clearer.

## C++ foundation with room for Blueprints

Use a native C++ runtime module for the prototype's movement, possession and game rules. Introduce Blueprints when visual tuning or authored presentation becomes useful. The present figures use engine primitives and procedural joint movement.

## Shared agent context

AGENTS.md is the shared entry point. CLAUDE.md and the Cursor project rule direct their tools to it. Durable design, architecture and verification details live in this wiki.

## Separate preview level

Keep the runtime sandbox usable in Entry and provide SandboxPreview for viewing geometry in the editor. The preview is currently intended for inspection. Integrating placed actors with runtime spawning remains future work if we want to play that map directly.

## Open decisions

- Which tactical order should be implemented first and how should units respond?
- How should points, unit roles and squad composition work?
- What are the match objectives and victory conditions?
- What multiplayer modes and authority model should the game support?
- When should authored skeletal meshes and animation assets replace the procedural figures?
