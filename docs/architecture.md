# Architecture

## Current prototype

Unreal Engine 5.9, one runtime C++ module. The project uses engine primitive meshes and creates its arena at runtime. The dummies use the Fab Stickman skeletal mesh (Content/Fab), tinted per slot, playing generated walk and idle animation sequences (single-node, no AnimBP). The pack itself has no animation assets; scripts/create_stickman_anims.py builds them. A separate editor inspection level is present at Content/Maps/SandboxPreview.umap.

| Class | Responsibility |
| --- | --- |
| ASandboxGameMode | Sets up each match: generated map (or flat arena), team, enemy blocks. |
| AGeneratedMap | Builds the planned map (`PlanMap`) in the world and owns its pathfinder. |
| FMapPathfinder | Paths round the planned blockers: pure data, no actors. |
| ASandboxController | Handles input, camera rotation and possession of the selected dummy. |
| ASandboxDummy | Character movement, collision, Stickman skeletal mesh and follow camera. |
| ASandboxHUD | Displays the active slot and input hints. |

### Team creation (independent of the sandbox)

| Type | Responsibility |
| --- | --- |
| ESkirmishSize | Small, Medium, Large. |
| ESkirmishSelectionType | SmallGroup, MediumGroup, LargeUnit, Commander. |
| FSkirmishCharacterStats | Size, Ranged, Melee, Defense, Speed (cm/s) and HP of one character. |
| FSkirmishSelectionDefinition | Character count, cost, command slots and the character stats of one selection type. |
| FSkirmishRules | Point budget (1200), max command slots (8) and one definition per selection type (the Commander's is its own preset). `GetDefinition`, `Validate` (configuration check). Defaults come from its constructor. |
| USkirmishTeamSettings | Project Settings page (UDeveloperSettings, Config/DefaultGame.ini) holding one FSkirmishRules. `GetRules()` reads it; editing an invalid value logs a warning. |
| FSkirmishTeam | A list of selection types. `TryAdd`/`CheckAdd` (reasons: invalid selection, second Commander, no free slot, over budget), `Remove`, `SpentPoints`, `RemainingPoints`, `TotalCharacters`, `OccupiedSlots`, `AvailableSlots`, `HasExactlyOneCommander`, `Validate` (editing validity), `IsReadyForCompetitivePlay`, `BuildRoster`. Every call takes the rules as an argument. No actors, no world. |
| SkirmishFormationOffsets | Pure function: where each member of a group stands relative to its anchor for a member count (square, triangle, pair, grid). Used by the spawner and by the controller, so survivors re-form by calling it with the new count. |
| FSkirmishRosterEntry | One character a team will field (selection index, type, stats). `BuildRoster` is the only place a selection turns into characters, so future spawning and formations start there. |

The sandbox uses them like this:

- Group control: each `ASandboxDummy` has a group id (the selection index; a dummy without one is a group of its own, which keeps the four-dummy sandbox working). `ASandboxController` derives groups from the squad (`GetGroupCount`, `GetGroupMembers`, `GetGroupAnchor`, `SelectGroup`). The player possesses a group's anchor (its first living member); `UpdateFollow` makes every other member follow the anchor at its formation offset. Stances, Follow and move orders go to the anchors of the commanded groups other than the active one, and members follow them. `SelectSlot` on any member selects its group.
- `ASandboxController` holds the player's `FSkirmishTeam` and a builder phase (`EnterTeamBuilder`, `BuilderAdd`, `BuilderRemove`, `BuilderStart`, `ReturnToTeamBuilder`). While the builder is open there is no squad, no pawn and a visible mouse cursor.
- `ASandboxHUD` draws the builder screen and hit-tests clicks on the buttons it drew that frame (`HandleBuilderClick`).
- `ASandboxGameMode::RestartPlayer` opens the builder, or spawns at once when `-SandboxTeam=` is given (or `SetTeamBuilderEnabled(false)`, used by tests, which gives the original four independent Medium dummies). `SpawnTeam` clears every dummy, expands the team with `BuildRoster`, generates a new map (see below) and spawns each character in the first start zone (on the flat arena: `FormationSpot` positions) and calls `ASandboxDummy::ApplySize`. Each selection becomes a group spawned in its formation.
- `ASandboxDummy::ApplySize` sets actor scale (S 0.5, M 1, L 1.5), `MaxWalkSpeed` (the stat in cm/s), crouch speed, jump speed and camera arm length, and stores the stats and HP.

Rules are validated in `FSkirmishTeam`; nothing in play re-implements them. Tests: Private/Tests/SkirmishTeamTests.cpp (pure rules) and SandboxPlayTests.cpp (`Team.*` in a test world).

A player can join before the game mode's `BeginPlay`, so the map actor is created by whoever needs it first (`EnsureMap`), which also removes a placed `ASandboxArena`. The seed is `-SandboxSeed=`, else `SetNextSeed`, else random.

Pathfinding (generated map only; the flat arena walks in straight lines as before): `AGeneratedMap::Generate` rebuilds an `FMapPathfinder` from the plan. It keeps a clearance (capsule radius + 30 cm) from the blockers' true footprints, searches the 1 m cells (8 neighbours, no corner cutting, slow and water cells cost 1 / `SlowSpeedFactor`) and string-pulls the result. If the clearance closes the only way it tries less, down to the planner's blocked cells, for the same goal; a goal moves only when no level reaches it. `ASandboxDummy::SteerPoint` serves move orders, follow spots and the attack approach; `OrderMoveTo` moves each goal to an open spot away from the others, a follow spot stays put unless a unit cannot stand on it (moved spots keep apart), and a move order that gets nowhere for 3 s is dropped.

Line of sight: `ASandboxDummy::CanSee` sweeps a projectile-sized sphere on the Visibility channel from the upper body to the enemy block's centre, ignoring every enemy (dummies and projectiles ignore the channel). `FireAt` launches along the same segment. `TickAttack` takes the closest visible enemy within reach, tracing only those in reach, else the closest. A leader without sight walks toward it; if that gets it nowhere it looks for a spot it can get to that does see (`FindVantage`, preferring room past the corner), and it stops where it first sees. It keeps a hidden target unless another is 2 m closer. With no such spot it stands, and looks again when it or the target moves, or after 10 s. Group members hold fire in formation.

Slow ground: `AGeneratedMap::SpeedFactorAt` gives the `SlowSpeedFactor` rule in water and slow patches, else 1 (always 1 on the flat arena). Each dummy reads it in `Tick` and walks and crouches at stat x factor, then the group cap, then the follow catch-up boost. `UpdateFollow` sets the cap from the slowest member's stat x factor each frame. A goal under 2 m away with no blocker between is walked to directly, slow ground or not.

Non-shipping debug support lives in SandboxDebug.cpp: the `Sandbox.Dump` console command, and the `-SandboxDumpAfter` and `-SandboxShotAfter` launch flags handled by ASandboxGameMode. Automation tests are under Source/SkirmishSandbox/Private/Tests. See [development workflow](development-workflow.md#agent-verification-tools).

Input mappings live in Config/DefaultInput.ini. The engine entry map is a minimal starting world. The runtime arena exists only during play. The preview level contains separate editor actors and is not yet integrated with runtime spawning.

## Boundaries

This milestone runs locally. Network replication, opponent logic, squad orders, points and match rules are future work. Before adding multiplayer, decide how authority and ownership will work and test with separate clients.

Use C++ for reusable gameplay behavior. Introduce Blueprints when designer tuning or authored presentation becomes useful. Keep theme-specific assets separate from gameplay logic.

See [current state](current-state.md) for verification status and [decisions](decisions.md) for the rationale behind the preview workflow.
