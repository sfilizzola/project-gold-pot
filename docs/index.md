# Project wiki

Start here when joining the project. This wiki is the shared source of project context for people, Codex, Claude Code and Cursor.

## Read first

1. [Current state](current-state.md) — what exists, what has been verified and what remains.
2. [Game design](game-design.md) — intended experience and open design questions.
3. [Code map](code-map.md) — which file does what and where to make a change. Read it instead of reading the module.
   [Architecture](architecture.md) — how the parts work together, configuration and editor preview.
4. [Development workflow](development-workflow.md) — build, open, play and inspect on macOS.
5. [Roadmap](roadmap.md) — milestone order and next work.
6. [Decisions](decisions.md) — choices made so far and their rationale.
7. [Blender masters and unit reviews](../SourceArt/Armies/README.md) · [Art direction](art-direction.md) — original concept and visual guidance for units, environments, camera and HUD.
8. [Ruined gate map handoff](maps/gate/README.md) — environment study, measured plan, placement data and modeling briefs.
9. [HUD assets](hud-assets.md) — art the match HUD still needs, with a description of each and where to add it.
10. [Commander-first controls](superpowers/specs/2026-12-25-command-controls-design.md) — inputs, orders, feedback, match menu and test enemies. [Controls and camera](controls-and-camera.md) is the earlier design, still standing for camera and visibility.
11. [Controls and camera implementation plan](controls-and-camera-plan.md) — phased agent handoff, checks and progress.
12. [Fantasy battle UI](menu-style.md) — menu typography, controls, popup layouts and interactive reference.

13. [Game rules](game-rules.md) — draft of the first match rules, with the owner's decisions so far.
14. [Army Builder implementation plan](superpowers/plans/2026-12-28-army-builder.md) — proposed Inspect, Compare and optional Matchup views. Built through [the merged HUD and Army Builder plan](superpowers/plans/2026-12-28-hud-and-builder.md).

## Keeping the wiki current

- Update the relevant page when behavior, architecture or workflow changes.
- Update current-state.md after meaningful implementation or verification work. Record the command or test and its actual outcome.
- Record consequential decisions and unresolved alternatives in decisions.md.
- Keep plans distinct from implemented behavior. Do not mark a build or play test as passed without evidence.
- Keep AGENTS.md as the short entry point and link to this wiki for detail.
