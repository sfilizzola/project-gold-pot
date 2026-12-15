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
- How do combat numbers (Attack, Defense, HP) turn into outcomes? Points, sizes and squad composition are decided (see below).
- What are the match objectives and victory conditions?
- What multiplayer modes and authority model should the game support?
- When should hand-authored animations and an animation Blueprint replace the generated walk and idle sequences?

## Follow mode (2026-12-15)

F toggles a follow mode in the controller. The active dummy leads; the others walk to formation spots behind it using plain movement input from `ASandboxDummy::Tick`, with `bRunPhysicsWithNoController` so unpossessed dummies move. No AI controller or navmesh yet, so followers do not path around obstacles. The arena was enlarged from 20 m to 40 m for longer test walks.

## Controls, stances and move orders (2026-12-15)

Chosen after a HUD/controls discussion; all implemented in source.

- Jump is Space (gamepad A); crouch is hold Left Ctrl (gamepad B). The Stickman has no crouch animation, so crouching shrinks the capsule (96 to 60 cm half height) and squashes the mesh to 65% height. Replace with a real animation later.
- Dummies the player is not controlling have one of four stances: Idle, Defend (holds position, crouched), Attack, Follow. Hotkeys Z, X, C and F (F toggles Follow). Attack has no behaviour beyond standing yet because no enemies exist; the stance and HUD are in place for when they do.
- Orders reach the "command group": everyone but the controlled dummy by default. Shift + 1-4 toggles a slot in or out, so two dummies can be given different jobs.
- G sends the command group to the point under the crosshair (floor only, normal.Z >= 0.7), spread on a 120 cm ring. A move order overrides the stance until arrival, then the stance resumes. A new stance order cancels a walk in progress. Dummies walk straight toward the goal; there is no navmesh, so they do not path around obstacles.
- Taking control of a dummy pauses its stance; it keeps the stance and resumes it when released. The Follow stance replaced the old separate follow flag.
- HUD: squad strip bottom-left (colour, slot, stance, YOU, "not commanded"), stance tag over each AI dummy, flags with lines for move goals, a crosshair and key hints.
- Not built: the Q radial order wheel from the proposal (hotkeys cover it for now) and a ground ring preview while aiming.

## Team creation rules (2026-12-15)

Both players get 1,200 points; sizes Small/Medium/Large cost 50/100/200 and have fixed stats (see game-design.md). Maximum per size is derived from budget and cost. Characters of a size are identical, so a team is a list of sizes with no per-character data.

- The presets and the budget live in a `UDeveloperSettings` class (Project Settings, saved as text in Config/DefaultGame.ini) rather than a Data Asset. Reason: no binary asset to merge or track in LFS, and it is the budget's natural home. Switch to a Data Asset if different rulesets per match are needed.
- Rules are passed into each `FSkirmishTeam` call instead of read from a global, so tests and future match code can use any budget.
- Speed is stored in cm/s (Unreal's unit); `GetSpeedMetersPerSecond()` converts.
- Stat values are first guesses from the design brief and need playtesting. Stat meanings for combat are undecided.

## Team builder screen and sized spawning (2026-12-15)

- The builder is a HUD-drawn screen (canvas rectangles and text, mouse hit boxes stored per frame, plus keyboard shortcuts), matching the existing HUD. No UMG widgets: simpler to read and test, can be replaced when a designed UI is wanted.
- Size scale is S 0.5, M 1.0, L 1.5, from the request. A Medium is the old dummy (450 cm/s, 96 cm half-height), so the old sandbox is "four Mediums".
- A stat is the real speed: `MaxWalkSpeed` equals the stat in cm/s, and the old follower speed bonus (520 vs 450) was removed. A Large leader will outrun nobody and a Small follower can outrun a Large leader.
- Jump velocity scales with the square root of body scale so jump height follows size; camera arm length scales linearly. These are presentation calls, easy to change in `ApplySize`.
- Characters are numbered by team order (slot = index); colours cycle through eight. Placed-in-level dummies are removed at match start so the team is the whole squad.
- Not built: a live 3D preview while building, a second team, saving teams.
