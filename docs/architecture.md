# Architecture

## Current prototype

Unreal Engine 5.9, one runtime C++ module (plus the engine's ProceduralMeshComponent plugin). The battlefield is built at runtime: a generated map by default, the flat arena behind `-SandboxFlatArena`. Dwarf Small Groups use the [Berserker](art-direction.md#rigged-berserker). Other dummies use the Fab Stickman skeletal mesh (Content/Fab), tinted per slot, playing generated walk, jog, idle and combat animations through `ABP_Stickman`. The pack itself has no animation assets; scripts/create_stickman_anims.py builds them. A separate editor inspection level is present at Content/Maps/SandboxPreview.umap.

| Class | Responsibility |
| --- | --- |
| ASandboxGameMode | Sets up each match: generated map (or flat arena), team, enemy blocks. |
| AGeneratedMap | Builds the planned map (`PlanMap`) in the world and owns its pathfinder. |
| FMapPathfinder | Paths round the planned blockers and the living enemy blocks: pure data, no actors. |
| ASandboxController | Handles input, the camera (action framing, tactical view and cursor, zoom, recentre, switch transition, walls) and possession of the selected dummy, handing control on after losses. |
| UGroupCommandComponent | The one order each group has (`FGroupOrder`): issues it, carries it out through the group's anchor and fire rules, ends it in Defend, and keeps formations. Knows nothing of input or players. |
| SandboxOrders.cpp | The rest of ASandboxController: recipients, selection gestures, aim resolution and placed orders (press, drag, release). |
| SandboxGamepad.cpp | The rest of ASandboxController for a controller: device in use, the trigger order, the selection wheel and the hint text. |
| SandboxMenu.cpp | The rest of ASandboxController before a match: the step (`ESandboxStep`: main menu, new game, builder, match), the chosen `ESandboxArmy`, map preview and going back. |
| SkirmishPlacement | Pure planning of where ordered groups stand: facing, line abreast, adjustment, routes. Used by both the preview and the order. |
| SandboxCamera | Camera tunables (USandboxCameraSettings, Project Settings > Game > Skirmish Camera) and the pure framing and focus maths. |
| ASandboxDummy, ASandboxBerserker | Character movement, collision, skeletal mesh and follow camera. The Berserker keeps its native scale and uses a 75 cm capsule half-height. |
| USandboxAnimInstance, UAnimNotify_SandboxStrike | Feed `ABP_Stickman` the gait and play rate; land a melee blow at the swing's strike frame. |
| ASandboxHUD | Creates the UMG match HUD and feeds it; draws routes, order previews, crosshair, hint and map seed on the canvas. |
| ASandboxEnemy | A red block with HP, the placeholder opponent. Its `EEnemyState` decides whether it patrols, hunts and shoots. |
| ASandboxProjectile | A ranged shot flying in a straight line. |
| ASandboxArena | The flat 40 m arena. |

### Match HUD (UMG)

`BuildHudState` (UI/SandboxHudState.h) reads the controller into plain data each frame: a view per group (order, hold fire, under fire, distance, destination and route), the state of the seven order buttons and the scout sightings of the last 5 s. The classes in UI/SandboxHudWidgets.h fill widgets from it; layout, fonts, brushes and the colour properties belong to the assets.

| Asset (Content/UI) | C++ base | Shows |
| --- | --- | --- |
| WBP_Hud | USandboxHudWidget | Roster, active group, order buttons, minimap, overhead layer. |
| WBP_UnitCard | USandboxCardWidget | Number, portrait, order and icon, count, bars, HP, distance; "Under fire" and "Hold fire" plates beside it. Used by the roster and the active group. |
| WBP_UnitBars | USandboxBarsWidget | Health and defense. |
| WBP_OrderButton | USandboxOrderWidget | Key, name, icon; lit when current, dimmed when it cannot be given. |
| WBP_Overhead | USandboxOverheadWidget | Tag, alerts and bars over a group or an enemy block. |
| WBP_Marker | USandboxMarkerWidget | A plate on the world: a destination, a scout sighting, or an arrow to a group off the screen. |
| WBP_Minimap | USandboxMinimapWidget | Picture of the map plan (+X up) with group and enemy dots, routes, destinations (hollow blue) and sightings (hollow yellow, pale if the enemy was not seen). |

Widgets bound with `BindWidget` must keep their names, or the blueprint will not compile. Textures are looked up by name and may be missing: `/Game/UI/Portraits/T_Portrait_{Small,Medium,Large,Commander}`, `/Game/UI/Icons/T_Order_{Defend,Attack,Scout,Follow,Move,Stop,HoldFire}` and `/Game/UI/Emblems/T_Emblem_{Dwarves,Orcs}`. The frames and font are set on the assets by the generator.

`scripts/ue py scripts/create_hud_assets.py` imports the PNGs in SourceArt/UI and generates any missing `WBP_*` through the editor-only module SkirmishSandboxUIGen. It never overwrites an asset. The defense bar is the Defense rating over the highest configured one; it does not affect combat. Enemy bars show within `EnemyBarRangeCm` (60 m) of the camera. Tests: Private/Tests/HudTests.cpp.

### Menus (UMG)

The classes in UI/SandboxMenuWidgets.h hold behaviour; the generated `WBP_MainMenu`, `WBP_NewGame`, `WBP_Builder`, `WBP_BuilderRow`, `WBP_MatchMenu`, `WBP_MenuButton` and `WBP_MenuPopup` hold the look. Shared type sizes, colours and the game's title are in UI/SandboxMenuStyle.h. Its sizes are the style guide's reference px x 1.5, because Unreal's DPI curve scales by 2/3 at 720p.

The controller shows one screen per step and holds only that step's input; match input is ignored outside a match. A screen takes focus back if it loses it, and Esc or controller B calls `MenuBack`. If a screen's asset, or one nested in it, is missing, the game logs `SANDBOX_MENU missing <asset>` and opens the team builder instead; a missing builder screen leaves its keys working and draws a one-line notice. The match menu is not a step: `OpenMatchMenu` puts `USandboxMatchMenuWidget` over a running match and drops whatever is held, `IsPlaying()` then turns the match's input away, and `CloseMatchMenu` restores the input mode the view needs. A screen ignores key repeats of Esc and B, and the controller those of a key that closed a menu. The builder screen (UI/SandboxBuilderWidget.h) sets its own controller navigation so switched-off buttons are skipped. `-SandboxMenu=Main|NewGame|Builder|Settings|Quit` opens a screen directly (non-shipping). Tests: Private/Tests/MenuTests.cpp.

### Map generator

| Type | Responsibility |
| --- | --- |
| FMapRules, UMapGenSettings | Every number the planner works from, in Project Settings > Game > Map Generator Rules, with optional model overrides per object kind. Invalid rules are replaced by the defaults; slopes over 44 degrees are invalid, because units cannot walk up them. |
| FMapPlan, PlanMap | The map as plain data: heights, 1 m cell flags, objects, route, start zones. Same seed, rules and build give the same plan. No actors, no world. |
| MapLayers (private) | The planner's layers: terrain (MapTerrain.cpp), then objects (MapScatter.cpp). |
| MapShapes (private) | Turns a plan into flat-shaded triangles. |
| UMapMeshComponent (private) | A procedural mesh whose cached collision is told apart by its triangles. |
| AGeneratedMap | Builds ground, water, objects, edge walls and light; times planning and building (`SANDBOX_MAP` log line). |
| FMapPathfinder | A* over the plan's cells. |
| CreateSandboxSky (private) | The light rig shared by the arena and the generated map. |

Layers, in order: start zones and the route between them, hills and an optional road, ponds and an optional river, big objects (boulders, pines, ruin walls and arches, fences), slow patches (brush, rubble), decoration without collision. `PlanMap` checks that every open cell can be reached; a plan that fails is planned again from a seed derived from the first, and after 20 retries blockers are removed until it passes.

A fence is drawn as posts and rails with an unseen panel up to its 120 cm height, so sight and shots cannot pass under or between the rails; higher sight lines pass over it. A ruin arch blocks with its two pillars only: the lintel has no collision.

UE 5.9 editor builds gave large procedural meshes each other's cached collision. Use `UMapMeshComponent`, not `UProceduralMeshComponent`, for generated geometry with collision.

Tests: Private/Tests/MapPlanTests.cpp (the plan alone, including 500 seeds) and MapPlayTests.cpp (`Map.*` in a test world).

### Team creation (independent of the sandbox)

| Type | Responsibility |
| --- | --- |
| ESkirmishSize | Small, Medium, Large. |
| ESkirmishSelectionType | SmallGroup, MediumGroup, LargeUnit, Commander. |
| FSkirmishCharacterStats | Size, Ranged, Melee, Defense, Speed (cm/s) and HP of one character. |
| FSkirmishSelectionDefinition | Character count, cost, command slots and the character stats of one selection type. |
| FSkirmishRules | Point budget (1200), max command slots (8) and one definition per selection type (the Commander's is its own preset). `GetDefinition`, `Validate` (configuration check). Defaults come from its constructor. |
| USkirmishTeamSettings | Project Settings page (UDeveloperSettings, Config/DefaultGame.ini) holding one FSkirmishRules. `GetRules()` reads it; editing an invalid value logs a warning. |
| FArmyRules | The new army rules as data: each Army's Unit types, its Commander, points and Group limit. **The game does not use it yet**; FSkirmishRules still runs matches. |
| FArmyTeam | One Team under the new rules: what was bought, points left, the Groups to field and team text such as `Elves:Marksmen,Guards`. Pure data, not used by the game yet. |
| ArmyCombat | Fights under the new rules as pure functions: a Group's full health, the side a blow comes from, one blow's damage, and all blows of a moment landing together. Its numbers are `FArmyRules::Combat`. Not used by the game yet. |
| ArmySight | Sight under the new rules: how far a Group shoots and spots, and what a Team knows about an enemy Group over time (visible, revealed, last-seen marker). Its numbers are `FArmyRules::Sight`. Not used by the game yet. |
| ArmyMatch | The match under the new rules: whether a Group's footprint fits its start area, the outcome from the Groups left on each side, and the clock that reveals everyone after a quiet spell (`FArmyRules::Match`). Not used by the game yet. |
| UArmyRulesSettings | Project Settings > Game > Army Rules, holding one FArmyRules. |
| FSkirmishTeam | A list of selection types. `TryAdd`/`CheckAdd` (reasons: invalid selection, second Commander, no free slot, over budget), `Remove`, `SpentPoints`, `RemainingPoints`, `TotalCharacters`, `OccupiedSlots`, `AvailableSlots`, `HasExactlyOneCommander`, `Validate` (editing validity), `IsReadyForCompetitivePlay`, `BuildRoster`. Every call takes the rules as an argument. No actors, no world. |
| SkirmishFormationOffsets | Pure function: where each member of a group stands relative to its anchor for a member count (square, triangle, pair, grid). Used by the spawner and by the controller, so survivors re-form by calling it with the new count. |
| FSkirmishRosterEntry | One character a team will field (selection index, type, stats). `BuildRoster` is the only place a selection turns into characters, so future spawning and formations start there. |

The sandbox uses them like this:

- Group control: each `ASandboxDummy` has a group id (the selection index; a dummy without one is a group of its own, which keeps the four-dummy sandbox working). Number keys and Tab are key bindings, not mapped actions: `TapNumber` selects or, on a double tap, takes control, and `GroupForNumber` / `NumberForGroup` translate between the player's numbers (the Commander has none) and group indices. `ASandboxController` derives groups from the squad (`GetGroupCount`, `GetGroupMembers`, `GetGroupAnchor`, `SelectGroup`). The player possesses a group's anchor (its first living member); `UGroupCommandComponent::UpdateFormations` makes every other member follow the anchor at its formation offset, and lines following groups up in two columns behind their leader (the side comes from the group index, the depth from the footprints ahead). Orders go through `Issue` to the commanded groups other than the active one; anchors walk them and members follow. `SetCharacters` puts every group but the Commander's on Follow. A Scout keeps the order held when it was issued and reissues it on contact, adding an `FScoutSighting` and broadcasting `OnSighting`, which the controller turns into a notice. The controlled group's anchor has no fire rule: it attacks through `ASandboxDummy::AttackToward`, which the controller calls from `TickFire` while the left button is held. Each unit remembers the last enemy it attacked (`GetAttackedEnemy`); from the Commander's the component picks the target its followers join (`TickBodyguard`), and from a released anchor's last attack by hand (`GetHandAttackedEnemy`, kept apart from what it shot on its own) the fight its group goes on with. While a unit is turned to shoot, its formation stays laid along `GetFormationYaw`, so the others keep their spots. `SelectSlot` on any member selects its group.
- `ASandboxController` holds the player's `FSkirmishTeam` and the current step (`EnterTeamBuilder`, `BuilderAdd`, `BuilderRemove`, `BuilderStart`, `ReturnToTeamBuilder`). While the builder is open there is no squad, no pawn and a visible mouse cursor.
- `USandboxBuilderWidget` shows the builder and turns its buttons and keys into `BuilderAdd`, `BuilderRemove`, `BuilderSetEnemyMix` and `BuilderStart`.
- The game mode holds the enemy pick (`GetEnemyMix`, `SetEnemyMix`). `BuilderStart` calls `ResetFlatArenaEnemies`, because the flat arena outlives a match; a generated map replaces its enemies with each match.
- `ASandboxGameMode::RestartPlayer` opens the main menu, or spawns at once when `-SandboxTeam=` is given (or `SetTeamBuilderEnabled(false)`, used by tests, which gives the original four independent Medium dummies). `SpawnTeam` clears every dummy, expands the team with `BuildRoster`, generates a map from `TakeSeed` (the last match's enemies and projectiles are removed) and spawns each character in the first start zone, rows of groups packed from the front (on the flat arena: `FormationSpot` positions), then calls `ASandboxDummy::ApplySize`. Each selection becomes a group spawned in its formation.
- `ASandboxDummy::ApplySize` sets actor scale (S 0.5, M 1, L 1.5), `MaxWalkSpeed` (the stat in cm/s), crouch speed, jump speed and a starting camera arm length (the controller reframes it each frame), and stores the stats and HP.

Rules are validated in `FSkirmishTeam`; nothing in play re-implements them. Tests: Private/Tests/SkirmishTeamTests.cpp (pure rules) and SandboxPlayTests.cpp (`Team.*` in a test world).

New game entered from the main menu calls `NewPreviewMap`, which clears the last match's actors and builds a map with a random seed (or `-SandboxSeed=`); regenerate calls it again. Continue passes that seed to `SetNextSeed`, so Start builds the previewed map. The menus and builder otherwise keep whatever map is there (`EnsureBackdrop` makes one if none exists).

A player can join before the game mode's `BeginPlay`, so the map actor is created by whoever needs it first (`EnsureMap`), which also removes a placed `ASandboxArena`. The seed of a match is `-SandboxSeed=`, else `SetNextSeed`, else random.

Pathfinding (generated map only; the flat arena walks in straight lines as before): `AGeneratedMap::Generate` rebuilds an `FMapPathfinder` from the plan. It keeps a clearance (capsule radius + 30 cm) from the blockers' true footprints, searches the 1 m cells (8 neighbours, no corner cutting, slow and water cells cost 1 / `SlowSpeedFactor`) and string-pulls the result. If the clearance closes the only way it tries less, down to the planner's blocked cells, for the same goal. A goal inside a blocker's clearance margin is always moved to the nearest open spot; any other goal moves only when no level reaches it. `ASandboxDummy::SteerPoint` serves move orders, follow spots and the attack approach; `OrderMoveTo` moves each goal to an open spot away from the others, a follow spot stays put unless a unit cannot stand on it (moved spots keep apart), and a move order that gets nowhere for 3 s is dropped, unless a friend is what holds the unit up: then `StepAside` sends it past first.

Stopped enemy blocks are obstacles too; a moving one (`Moves()`) is left out of the paths. Each `ASandboxEnemy` calls `AGeneratedMap::UpdateBlocks` when it appears and when it is destroyed, and `Generate` does the same, which hands the living blocks to `FMapPathfinder::SetBlocks`. The grids of the plan alone are kept; only the copies with the blocks stamped in are redone, once per change, when a path next needs them. Paths, clear lines, follow spots and nearest-open spots all count the blocks. No level goes closer to a block than the body's radius, so a gap too narrow for a Large unit is gone round. An attacker walks to a spot beside its target (`ApproachPoint`) rather than to its centre, and passes the target as `Beside`, which drops the 30 cm margin (not the radius) for that one block.

Line of sight: `ASandboxDummy::CanSee` sweeps a projectile-sized sphere on the Visibility channel from the upper body to the enemy block's centre, ignoring every enemy (dummies and projectiles ignore the channel). `FireAt` launches along the same segment, or for a walking block toward `LeadPoint`, where the shot meets it, once that line is clear too. `TickAttack` takes the closest visible enemy within reach, tracing only those in reach, else the closest. A leader without sight walks toward it; if that gets it nowhere it looks for a spot it can get to that does see (`FindVantage`, preferring room past the corner), and it stops where it first sees. It keeps a hidden target unless another is 2 m closer. With no such spot it stands, and looks again when it or the target moves, or after 10 s. Group members hold fire in formation.

Slow ground: `AGeneratedMap::SpeedFactorAt` gives the `SlowSpeedFactor` rule in water and slow patches, else 1 (always 1 on the flat arena). Each dummy reads it in `Tick` and walks and crouches at stat x factor, then the group cap, then the follow catch-up boost. `UpdateFormations` sets the cap from the slowest member's stat x factor each frame. A goal under 2 m away with no blocker between is walked to directly, slow ground or not.

Non-shipping debug support lives in SandboxDebug.cpp: the `Sandbox.Dump` console command, and the `-SandboxDumpAfter` and `-SandboxShotAfter` launch flags handled by ASandboxGameMode. Automation tests are under Source/SkirmishSandbox/Private/Tests. See [development workflow](development-workflow.md#agent-verification-tools).

Input mappings live in Config/DefaultInput.ini. The engine entry map is a minimal starting world. The generated map exists only during play; it removes the arena placed in SandboxArena.umap. The preview level contains separate editor actors and is not yet integrated with runtime spawning.

## Boundaries

This milestone runs locally. Squad orders, the points budget, fighting with placeholder enemy blocks (which patrol and shoot but have no tactics) and the generated map exist. Network replication, opponent logic and match rules are future work. Before adding multiplayer, decide how authority and ownership will work and test with separate clients.

Use C++ for reusable gameplay behavior. Introduce Blueprints when designer tuning or authored presentation becomes useful. Keep theme-specific assets separate from gameplay logic.

See [current state](current-state.md) for verification status and [decisions](decisions.md) for the rationale behind the preview workflow.
