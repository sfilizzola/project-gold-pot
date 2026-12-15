# Architecture

## Current prototype

Unreal Engine 5.9, one runtime C++ module. The project uses engine primitive meshes and creates its arena at runtime. The dummies use the Fab Stickman skeletal mesh (Content/Fab), tinted per slot, playing generated walk and idle animation sequences (single-node, no AnimBP). The pack itself has no animation assets; scripts/create_stickman_anims.py builds them. A separate editor inspection level is present at Content/Maps/SandboxPreview.umap.

| Class | Responsibility |
| --- | --- |
| ASandboxGameMode | Creates the arena and spawns four dummies for the local player. |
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
| FSkirmishRosterEntry | One character a team will field (selection index, type, stats). `BuildRoster` is the only place a selection turns into characters, so future spawning and formations start there. |

The sandbox uses them like this:

- `ASandboxController` holds the player's `FSkirmishTeam` and a builder phase (`EnterTeamBuilder`, `BuilderAdd`, `BuilderRemove`, `BuilderStart`, `ReturnToTeamBuilder`). While the builder is open there is no squad, no pawn and a visible mouse cursor.
- `ASandboxHUD` draws the builder screen and hit-tests clicks on the buttons it drew that frame (`HandleBuilderClick`).
- `ASandboxGameMode::RestartPlayer` opens the builder, or spawns at once when `-SandboxTeam=` is given (or `SetTeamBuilderEnabled(false)`, used by tests, which gives a Commander and a Medium Group: four Mediums). `SpawnTeam` clears every dummy, expands the team with `BuildRoster`, spawns each character in `FormationSpot` positions and calls `ASandboxDummy::ApplySize`. Dummies are still controlled one by one; group control and formations are future work.
- `ASandboxDummy::ApplySize` sets actor scale (S 0.5, M 1, L 1.5), `MaxWalkSpeed` (the stat in cm/s), crouch speed, jump speed and camera arm length, and stores the stats and HP.

Rules are validated in `FSkirmishTeam`; nothing in play re-implements them. Tests: Private/Tests/SkirmishTeamTests.cpp (pure rules) and SandboxPlayTests.cpp (`Team.*` in a test world).

Non-shipping debug support lives in SandboxDebug.cpp: the `Sandbox.Dump` console command, and the `-SandboxDumpAfter` and `-SandboxShotAfter` launch flags handled by ASandboxGameMode. Automation tests are under Source/SkirmishSandbox/Private/Tests. See [development workflow](development-workflow.md#agent-verification-tools).

Input mappings live in Config/DefaultInput.ini. The engine entry map is a minimal starting world. The runtime arena exists only during play. The preview level contains separate editor actors and is not yet integrated with runtime spawning.

## Boundaries

This milestone runs locally. Network replication, opponent logic, squad orders, points and match rules are future work. Before adding multiplayer, decide how authority and ownership will work and test with separate clients.

Use C++ for reusable gameplay behavior. Introduce Blueprints when designer tuning or authored presentation becomes useful. Keep theme-specific assets separate from gameplay logic.

See [current state](current-state.md) for verification status and [decisions](decisions.md) for the rationale behind the preview workflow.
