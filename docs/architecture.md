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
| FSkirmishSizeStats | Ranged, Melee, Defense, Speed (cm/s), HP and Cost for one size. |
| FSkirmishRules | Point budget (default 1200) plus the three size presets; derives the maximum per team. Defaults come from its constructor. |
| USkirmishTeamSettings | Project Settings page (UDeveloperSettings, Config/DefaultGame.ini) holding one FSkirmishRules. `GetRules()` is how runtime code reads it. |
| FSkirmishTeam | A list of sizes with `TryAdd`, `Remove`, `SpentPoints`, `RemainingPoints`, `CanAdd` and `Validate`. Every call takes the rules as an argument. No actors, no world. |

Nothing in the sandbox uses these yet. Match setup and UI should call `FSkirmishTeam::Validate` with `USkirmishTeamSettings::GetRules()`. Tests: Private/Tests/SkirmishTeamTests.cpp.

Non-shipping debug support lives in SandboxDebug.cpp: the `Sandbox.Dump` console command, and the `-SandboxDumpAfter` and `-SandboxShotAfter` launch flags handled by ASandboxGameMode. Automation tests are under Source/SkirmishSandbox/Private/Tests. See [development workflow](development-workflow.md#agent-verification-tools).

Input mappings live in Config/DefaultInput.ini. The engine entry map is a minimal starting world. The runtime arena exists only during play. The preview level contains separate editor actors and is not yet integrated with runtime spawning.

## Boundaries

This milestone runs locally. Network replication, opponent logic, squad orders, points and match rules are future work. Before adding multiplayer, decide how authority and ownership will work and test with separate clients.

Use C++ for reusable gameplay behavior. Introduce Blueprints when designer tuning or authored presentation becomes useful. Keep theme-specific assets separate from gameplay logic.

See [current state](current-state.md) for verification status and [decisions](decisions.md) for the rationale behind the preview workflow.
