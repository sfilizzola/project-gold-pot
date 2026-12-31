# Architecture

## Where code lives

Every file of the game module sits in one folder per area, with that area's tests in `<Area>/Tests/` and shared test files in `TestSupport/`. Project headers are included with their area (`"Map/MapPlan.h"`). Names say which is which: `Skirmish` is the game, `Sandbox` the unit sandbox, and `Army` only an Army.

| Layer | Folders |
| --- | --- |
| 1 | `Army` |
| 2 | `Map` |
| 3 | `Movement` |
| 4 | `Characters` |
| 5 | `Combat` |
| 6 | `Sight` |
| 7 | `Orders` |
| 8 | `Match` |
| 9 | `Player` |
| 10 | `Sandbox` |
| 11 | `UI` |
| 12 | `Game` |

An area may include its own layer and the ones above it in this table. `scripts/lib/check_boundaries.py` enforces that on every `scripts/ue test`, with no exceptions listed. `Game` assembles the rest (the controller, the game mode, the launch flags) and holds no game logic, so nothing else includes it.

The controller only takes input and owns components; each component has one job and reaches the others through its owner.

## Current prototype

Unreal Engine 5.9, one runtime C++ module (plus the engine's ProceduralMeshComponent plugin). The battlefield is built at runtime: a generated map by default, the flat arena behind `-SandboxFlatArena`. Units use their Army's model from Content/Characters/Armies, playing its own clips through `ABP_<Model>`. The Goblin Wolf Rider layers the attack on both rider_spine_01 and the wolf’s head, so the bite plays with the swing while the legs keep their gait. Elves use `High_Archer` (Commander), `Woodland_Swordsman_01` (Warriors) and `Ranger_02` (Archers, Marksmen, Pathfinders). A unit with no model (Elf Guards, Riders and Brute) borrows the Dwarf Warrior, stretched to the 96 cm half height of the plain `ASkirmishCharacter`. The startup level shows every model in a lineup of three groups across two rows (Dwarves and Orcs & Goblins behind, Elves in front) that the game removes when play starts (scripts/create_skirmish_map.py). A separate editor inspection level is present at Content/Maps/SkirmishPreview.umap.

| Class | Responsibility |
| --- | --- |
| ASkirmishGameMode | Chooses the controller and HUD, and starts the main menu or the Teams the launch flags name. |
| USkirmishFieldComponent | On the game mode: the map, the spawning of Groups and Teams, the preview and the backdrop. |
| AGeneratedMap | Builds the planned map (`PlanMap`) in the world and owns its pathfinders: for each side, one for units that slow ground slows and one for those that ignore it. |
| FMapPathfinder | Paths round the planned blockers and the standing enemy figures: pure data, no actors. |
| ASkirmishController | Binds input, creates its player components below and connects their events. |
| ASkirmishGameState | Creates and owns the match: both rosters and Order components, battle, sight and match. It belongs to no player. |
| USkirmishViewComponent | Action framing, tactical view and cursor, zoom, recentre and the switch transition. |
| USkirmishGamepadComponent | The device in use, the trigger order, the selection wheel and the hint text. |
| USkirmishSelectionComponent | The player's Groups, who is selected, and possession, handing control on after losses. Every given order ends in `OnOrderIssued`, which clears the recipients. |
| USkirmishGivenOrdersComponent | Local accepted order timestamps and up to two destinations per group for Scout returns. Reset on squad change. No replicated state. |
| USkirmishOrderInputComponent | Aim resolution and placed orders: `T`/`E`/`V` armed by the first press and placed by the same key or the left button, `C` charge at once, and press, drag, release for the right button and pad. `EffectiveRecipients` says who the next order reaches: the recipients, else in a match the Controlled group. |
| USkirmishArrangeComponent | Arranging the Groups before a match. |
| USkirmishTeamBuilderComponent | The player's Team in the team builder. |
| USkirmishFlowComponent | The step (`ESkirmishStep`), the match menu, result, rematch and map preview. |
| USkirmishNoticeComponent | The hint line. |
| USkirmishScreenComponent | Shows the screen of each step (UI). |
| USkirmishMatchComponent | On the game state. One match: both sides' Orders, sight and battle, the Teams on the field, the outcome and the local side. |
| USkirmishOpponentComponent | On the game state. The computer opponent: twice a second it reads what its side sees and gives that side's Groups ordinary Orders. No chance of its own. `SkirmishOrderOfMarch` decides who leads. |
| USkirmishRosterComponent | A side's Groups and their health. |
| UGroupCommandComponent | The one order each Group has (`FGroupOrder`): issues it, carries it out through the Group's anchor and fire rules, ends it in Defend or Attack, picks the one enemy a Group on Defend, Attack, Attack-move or Charge engages (`Orders/GroupEngagement`, which gives a Charge a zone without limit, measured from where the Group is), keeps the Controlled group's in-hand state apart from its Order, and keeps formations. Knows nothing of input or players. |
| USkirmishBattleComponent | The fighting between the two sides: whom each Group strikes, contact, cover, and each Group's own wait between blows, counted in steps of 0.05 s. |
| USkirmishNearbyRulesComponent | On the game state. Four times a second, on the host: which nearby special rules help each Group. The figures replicate it. |
| ArmySpecialRules | Pure functions: which rows of the special rules count for a unit, their total, and its ratings as numbers. Everything that uses a rating asks here; nothing else tests for a Role or an Army to give a bonus. |
| SkirmishEngage, SkirmishFieldQueries | Pure functions: how a Group chooses its target, and the battlefield measures (contact, height, trees, side of a blow). |
| SkirmishPlacement | Pure planning of where ordered groups stand: facing, line abreast, adjustment, routes. Used by both the preview and the order. |
| SkirmishCamera | Camera tunables (USkirmishCameraSettings, Project Settings > Game > Skirmish Camera) and the pure framing and focus maths. |
| ASkirmishCharacter, ASkirmishBerserker | The body: collision, skeletal mesh, posture and health events. The Berserker keeps its native scale and uses a 75 cm capsule half-height. |
| USkirmishMoveComponent | A character's move orders, following, steering round blockers and friends. |
| USkirmishAttackComponent | What one character does to fight: picks an enemy, approaches, finds a vantage, gives up. |
| USkirmishThrowComponent, USkirmishCameraRigComponent | A thrower's weapon and release; the follow camera arm. |
| USkirmishAnimInstance, UAnimNotify_SkirmishStrike | Feed the `ABP_<Model>` blueprints the gait and play rate; land a melee blow at the swing's strike frame. |
| ASkirmishHUD | Creates the UMG match HUD and feeds it; draws routes, order previews, crosshair, hint and map seed on the canvas. |
| ASkirmishProjectile | A cosmetic shot owned by the figure that fired it. Axes tumble, spears and Elven arrows point along the flight path, and placeholder archers keep the sphere. |
| ASkirmishArena | The flat 40 m arena. |

### Sides

Sides are absolute, 0 and 1, in rosters, battle, sight and figures. Side 0 starts at -X facing +X. The match component holds the local side, the one played on this machine (default 0): `GetCommands()` is mine and `GetEnemyCommands()` theirs, for reading, while anything that changes the match names the side through `GetSideCommands`. What is drawn, walked round, scouted, announced and read as victory follows the local side (`ResetSight` hands it to sight, the map and every figure). On side 1 the arranging and builder cameras and the minimap are turned half a circle. `-SandboxSide=1` plays it (non-shipping). The unit sandbox always plays side 0. Tests: `Match/Tests/MatchSidesTests.cpp`.

### Match HUD (UMG)

The HUD owns a separate world actor for non-colliding order meshes. SkirmishRouteRibbon samples terrain under the band. SkirmishOrderFlag reuses a camera-facing mesh per visible marker. Preview positions temporarily replace planted flags in the HUD list. The flag material reduces opacity behind scenery.

`BuildHudState` (UI/SkirmishHudState.h) reads the controller into plain data each frame: a view per Group (name, order, activity, edge, health, hold fire, under fire, distance, destination and route), the lost Groups, the named enemies in view, the alerts, the fight forecast for the aimed enemy (`Combat/SkirmishForecast`), the order bar (for `EffectiveRecipients`: its title, whether nothing is selected, Groups are or an order waits, and per button offered, lit, armed), the scout sightings of the last 5 s and the last-seen markers. The classes in UI/SkirmishHudWidgets.h and UI/SkirmishIntelWidgets.h fill widgets from it; layout, fonts, brushes and the colour properties belong to the assets. `USkirmishAlertComponent` on the controller decides what is worth an alert.

| Asset (Content/UI) | C++ base | Shows |
| --- | --- | --- |
| WBP_Hud | USkirmishHudWidget | Roster, order buttons, alerts, enemy list, forecast, minimap, overhead layer. |
| WBP_UnitCard | USkirmishCardWidget | Number, portrait, role icon, name, health bar, state line, order icon, distance; "Under fire" and "Hold fire" plates beside it. One per Group. |
| WBP_UnitBars | USkirmishBarsWidget | Health. |
| WBP_OrderButton | USkirmishOrderWidget | Key, name, icon; lit when current, dimmed when it cannot be given. |
| WBP_Overhead | USkirmishOverheadWidget | Role plate, number or enemy name, alerts and bar over a Group. |
| WBP_AlertLine | USkirmishAlertLineWidget | One alert. |
| WBP_EnemyList, WBP_EnemyRow | USkirmishEnemyListWidget, USkirmishEnemyRowWidget | The enemy Groups in view. |
| WBP_Forecast | USkirmishForecastWidget | Verdict and reasons for the aimed enemy. |
| WBP_Marker | USkirmishMarkerWidget | A plate on the world: a destination, a scout sighting, or an arrow to a group off the screen. |
| WBP_Minimap | USkirmishMinimapWidget | Picture of the map plan (+X up), grayed by `GrayUnseen` where `FSkirmishHudState::Scouted` is unseen (remade at most every 0.2 s, at once for a new match), with group and enemy dots, routes, destinations (hollow blue) and sightings (hollow yellow, pale if the enemy was not seen). |

Widgets bound with `BindWidget` must keep their names, or the blueprint will not compile. Textures are looked up by name and may be missing: `/Game/UI/Portraits/T_Portrait_Unit_<Army>_<Unit>` (else the shared `T_Portrait_{Small,Medium,Large,Commander}` of the Army), `/Game/UI/Icons/T_Role_<Role>`, `/Game/UI/Icons/T_Order_{Defend,Attack,Scout,Follow,Move,Stop,HoldFire}` and `/Game/UI/Emblems/T_Emblem_{Dwarves,Orcs,Elves}` (plus `_Red` / `_Blue` side variants). The frames and font are set on the assets by the generator.

`scripts/ue py scripts/create_hud_assets.py` imports the PNGs in SourceArt/UI and generates any missing `WBP_*` through the editor-only module SkirmishSandboxUIGen. It never overwrites an asset. Enemy bars show within `EnemyBarRangeCm` (60 m) of the camera. Tests: UI/Tests/HudTests.cpp, UI/Tests/HudStateTests.cpp, Player/Tests/AlertTests.cpp.

### Menus (UMG)

The classes in UI/SkirmishMenuWidgets.h hold behaviour; the generated `WBP_MainMenu`, `WBP_NewGame`, `WBP_Builder`, `WBP_BuilderRow`, `WBP_MatchMenu`, `WBP_Arrange`, `WBP_Result`, `WBP_MenuButton` and `WBP_MenuPopup` hold the look. Shared type sizes, colours and the game's title are in UI/SkirmishMenuStyle.h. Its sizes are the style guide's reference px x 1.5, because Unreal's DPI curve scales by 2/3 at 720p.

The builder shows the selected Unit type (or the Commander) beside the list. `UnitFacts` (UI/SkirmishBuilderDetails.h) derives its numbers from the same rules the fight uses; the portrait is the Unit type's own, or the army emblem if there is none. No screen shows a figure count.

`USkirmishScreenComponent` shows one screen per step and the controller holds only that step's input; match input is ignored outside a match. A screen takes focus back if it loses it, and Esc or controller B calls `MenuBack`. If a screen's asset, or one nested in it, is missing, the game logs `SANDBOX_MENU missing <asset>` and opens the team builder instead (arranging stays, and works by keys); a missing builder screen leaves its keys working and draws a one-line notice. The match menu is not a step: `OpenMatchMenu` puts `USkirmishMatchMenuWidget` over a running match and drops whatever is held, `IsPlaying()` then turns the match's input away, and `CloseMatchMenu` restores the input mode the view needs. A screen ignores key repeats of Esc and B, and the controller those of a key that closed a menu. The builder screen (UI/SkirmishBuilderWidget.h) sets its own controller navigation so switched-off buttons are skipped. `-SandboxMenu=Main|NewGame|Builder|Arrange|Settings|Quit` opens a screen directly (non-shipping). Tests: UI/Tests/MenuTests.cpp.

Arranging is its own step (`ESkirmishStep::Arrange`). Both Teams are spawned, `UGroupCommandComponent::Hold` keeps Orders from running, and neither sight nor fighting advances until `BeginMatch`. Where a Group may stand is decided by `SkirmishDeploy` (circles, the start area, open ground); the top-down camera, the drags and the kept layout are in `USkirmishArrangeComponent`. Tests: Player/Tests/ArrangeTests.cpp and SkirmishDeployTests.cpp.

### Map generator

| Type | Responsibility |
| --- | --- |
| FMapRules, UMapGenSettings | Every number the planner works from, in Project Settings > Game > Map Generator Rules, with optional model overrides per object kind. Invalid rules are replaced by the defaults; slopes over 44 degrees are invalid, because units cannot walk up them. |
| FMapPlan, PlanMap | The map as plain data: heights, 1 m cell flags, objects, route, start zones. Same seed, rules and build give the same plan. No actors, no world. |
| MapLayers (private) | The planner's layers: terrain (MapTerrain.cpp), then objects (MapScatter.cpp). |
| MapShapes (private) | Turns a plan into flat-shaded triangles, with vertex colours: ground blend weights and each object's shade. A pine spot grows a pine or a fractal broadleaf (`IsBroadleaf`, patches from seed and position). |
| Map surfaces | `scripts/create_map_materials.py` builds `/Game/MapSurfaces`: `M_MapSurface` (one instance a palette colour) and `M_MapGround`, both projecting textures from world position, plus `M_MapWater` (`MI_Map_Pool`): shader-made ripples, depth colour and bank foam. The water mesh covers the water cells and one cell around them, so the ground draws the shoreline, and each corner's vertex colour holds its depth. `M_MapMist` draws the `Mist` component, the same mesh 40 cm higher: translucent, at most 25% opaque, no collision or shadow, and absent when the asset is missing. `AGeneratedMap` sets the palette colours and falls back to flat colour without the assets. Trees are a separate mesh that ignores the visibility trace. |
| UMapMeshComponent (private) | A procedural mesh whose cached collision is told apart by its triangles. |
| AGeneratedMap | Builds ground, water, objects, edge walls and light; times planning and building (`SANDBOX_MAP` log line). |
| FMapPathfinder | A* over the plan's cells. |
| CreateSkirmishSky (private) | The light rig shared by the arena and the generated map, with the `Haze` height fog: none within 40 m, at most 35%, not volumetric. |

Layers, in order: start zones and the route between them, hills and an optional road, ponds and an optional river, big objects (boulders, pines, ruin walls and arches, fences), slow patches (brush, rubble), decoration without collision. `PlanMap` checks that every open cell can be reached; a plan that fails is planned again from a seed derived from the first, and after 20 retries blockers are removed until it passes.

A fence is drawn as posts and rails with an unseen panel up to its 120 cm height, so sight and shots cannot pass under or between the rails; higher sight lines pass over it. A ruin arch blocks with its two pillars only: the lintel has no collision.

UE 5.9 editor builds gave large procedural meshes each other's cached collision. Use `UMapMeshComponent`, not `UProceduralMeshComponent`, for generated geometry with collision.

Tests: Map/Map/Tests/MapPlanTests.cpp (the plan alone, including 500 seeds) and MapPlayTests.cpp (`Map.*` in a test world).

### Teams and fighting

| Type | Responsibility |
| --- | --- |
| FArmyRules, UArmyRulesSettings | The rules as data, in Project Settings > Game > Army Rules: each Army's Unit types and Commander, points, Group limit, and the combat, sight, match and field numbers. |
| FArmyTeam, ArmyRandomTeam | One Team: what was bought, points left, the Groups to field and team text such as `Elves:Marksmen,Guards`. Also the random enemy. |
| SkirmishCombat | A Group's full health, the side a blow comes from, one blow's damage, and all blows of a moment landing together. |
| SkirmishSight | How far a Group shoots and spots, and what a Team knows about an enemy Group. |
| USkirmishSightComponent | On the game state. Ten times a second, and as blows land, works out which Groups each Team sees, marks every figure seen or hidden, and keeps last-seen markers. Targeting, orders, paths and the HUD read the mark. Every frame `ScoutGround` also looks at ground not seen yet, with at most 256 line traces and 2048 cells, one figure looking for each Group. |
| FScoutedGround | Which ground the local side has seen this match, in 2 m cells. Plain data: no world, no actors. |
| SkirmishMatch | Start-area fit, the outcome from the Groups left, and the quiet-spell clock. Only the outcome is used by the game so far. |
| SkirmishFormationOffsets | Where each figure of a Group stands relative to its anchor. |

Each Group is one Unit type with one health bar; its figures fall as the health drops, and the anchor (or the figure you control) falls last. `USkirmishFieldComponent` puts both Teams on the field, each in its own start zone, and `ASkirmishCharacter::ApplyUnit` sets size and speed. Each side has its own `UGroupCommandComponent`; the side nobody plays only defends.

`USkirmishBattleComponent` runs one clock for both sides, on which each Group has its own wait between blows. A Group strikes only while standing still, only figures with a clear line shoot, and nothing is struck through something solid. `USkirmishMatchComponent` reads the outcome each frame and `WBP_Result` is shown; Rematch keeps your Team and brings a new enemy and map. Tests: `Combat/Tests/`, `Sight/Tests/`, `Match/Tests/` and `Army/Tests/` (the pure rules, and `Battle.*` in a test world).

- Group control: a `ASkirmishCharacter` has a side and a group id (a character without one is a group of its own, which keeps the four-character test squad working). Number keys and Tab are key bindings, not mapped actions: `TapNumber` selects or, on a double tap, takes control, and `GroupForNumber` / `NumberForGroup` translate between the player's numbers (the Commander has none) and group indices. The player possesses a Group's anchor; `UGroupCommandComponent::UpdateFormations` makes the other figures follow it at their formation offsets and lines following Groups up behind their leader. Orders go through `Issue`. Every Group but the Commander's starts on Follow; a following or attack-moving Group that is reached stops to fight. The Controlled group is in hand (`IsControlledInHand`, moved only by the player) or carrying out an explicit Order (`HasExplicitOrder`). Movement input calls `NotifyControlledMove`, which cancels the Order or, on Defend or Attack, pauses it and posts it again 0.5 s after the last input. A Scout keeps the order held when it was issued and reissues it on contact.
- `USkirmishTeamBuilderComponent` holds the player's `FArmyTeam` (`EnterTeamBuilder`, `BuilderAdd`, `BuilderRemove`, `BuilderStart`, `ReturnToTeamBuilder`). While the builder is open there is no squad, no pawn and a visible mouse cursor.
- `ASkirmishGameMode::RestartPlayer` opens the main menu, or starts at once when `-SandboxTeam=` is given (or `SetTeamBuilderEnabled(false)`, used by tests, which gives four independent characters).

New game entered from the main menu calls `NewPreviewMap`, which clears the last match's actors and builds a map with a random seed (or `-SandboxSeed=`); regenerate calls it again. Continue passes that seed to `SetNextSeed`, so Start builds the previewed map. The menus and builder otherwise keep whatever map is there (`EnsureBackdrop` makes one if none exists).

A player can join before the game mode's `BeginPlay`, so the map actor is created by whoever needs it first (`EnsureMap`), which also removes a placed `ASkirmishArena`. The seed of a match is `-SandboxSeed=`, else `SetNextSeed`, else random.

Pathfinding (generated map only; the flat arena walks in straight lines as before): `AGeneratedMap::Generate` rebuilds an `FMapPathfinder` from the plan. It keeps a clearance (capsule radius + 30 cm) from the blockers' true footprints, searches the 1 m cells (8 neighbours, no corner cutting, slow and water cells cost 1 / `SlowSpeedFactor`, for a unit that ignores slow ground only water ones) and string-pulls the result. If the clearance closes the only way it tries less, down to the planner's blocked cells, for the same goal. A goal inside a blocker's clearance margin is always moved to the nearest open spot; any other goal moves only when no level reaches it. `USkirmishMoveComponent` steers move orders, follow spots and the attack approach; `OrderMoveTo` moves each goal to an open spot away from the others, a follow spot stays put unless a unit cannot stand on it (moved spots keep apart), and a move order that gets nowhere for 3 s is dropped, unless a friend is what holds the unit up: then `StepAside` sends it past first.

Standing enemy figures are obstacles to the local side's paths: `AGeneratedMap::UpdateBlocks` hands them to `FMapPathfinder::SetBlocks`; the other side plans on the bare grid. With `SetTwoViewers(true)` (a two-player match) each side has its own blocks, from the enemy figures it sees. The grids of the plan alone are kept; only the copies with the blocks stamped in are redone, once per change, when a path next needs them. Paths, clear lines, follow spots and nearest-open spots all count the blocks. No level goes closer to a block than the body's radius, so a gap too narrow for a Large unit is gone round. An attacker walks to a spot beside its target (`ApproachPoint`) rather than to its centre, and passes the target as `Beside`, which drops the 30 cm margin (not the radius) for that one block.

Thrown and shot weapons. The battle resolves damage once per Group and calls `Strikes` on each standing figure with a clear shot. The Berserker, Goblin Spearman, Elf Ranger and High Archer use [standalone weapon meshes](../SourceArt/Armies/README.md#thrown-weapons). Each tracks its own Throw/Shoot montage in clip time, so speeding up an attack also speeds up the release. At 30 fps, counting from zero, the axe releases on frame 15 and rearms on 30, the spear releases on 25 and rearms on 41, and the Elven arrow releases on 57 and rearms on 76. During that interval the weapon bone is hidden, including preview flight. Once the pose is final the figure launches one visual from its launch bone (`hand_r` for throws, `hand_l` for bows) toward its target or the saved position if the target has fallen. When a close blow plays a melee clip (Berserker and Goblin), the weapon bone stays visible and no projectile is spawned; when an Elf archer replays `Shoot` up close, no projectile is spawned while `arrow` still hides across frames 57–76 to suppress the preview flight. A shooter that falls before release leaves no pending shot.

Line of sight: `USkirmishAttackComponent::CanSee` sweeps a small sphere on the Visibility channel from the upper body to the target, ignoring figures and pines. A Group that may move and cannot see its target looks for a spot it can reach that does (`FindVantage`); figures in formation do not move to get a shot.

Slow ground: `AGeneratedMap::SpeedFactorAt` gives the `SlowSpeedFactor` rule in water and slow patches, else 1 (always 1 on the flat arena). Each character reads it in `Tick` and walks and crouches at stat x factor, then the group cap, then the follow catch-up boost. `UpdateFormations` sets the cap from the slowest member's stat x factor each frame. A goal under 2 m away with no blocker between is walked to directly, slow ground or not.

Non-shipping debug support lives in SkirmishDebug.cpp: the `Sandbox.Dump` console command, and the `-SandboxDumpAfter` and `-SandboxShotAfter` launch flags (read in `Game/SkirmishLaunchOptions.cpp`). Automation tests are under the `Tests/` folder of each area under Source/SkirmishSandbox. See [development workflow](development-workflow.md#agent-verification-tools).

Input mappings live in Config/DefaultInput.ini. The engine entry map is a minimal starting world. The generated map exists only during play; it removes the arena placed in SkirmishArena.umap. The arena floor and walls receive shadows but do not cast dynamic shadows. The editor lineup casts no shadows because its meshes lack physics assets. The preview level contains separate editor actors and is not yet integrated with runtime spawning.

### Two players

The host runs the whole match in a listen server and plays one side; the guest draws what it is sent and asks for everything it wants. The computer opponent is off. Player 0 is the host and 1 the guest; which side each plays swaps with a rematch.

| Type | Responsibility |
| --- | --- |
| USkirmishVersusComponent | On the game state, replicated to both. The phases Waiting, Choosing, Arranging, Fighting and Result, the map seed, who is ready and the votes. Teams stay on the host. It puts out a guest whose balance rules or map differ. |
| USkirmishLinkComponent | On each controller, so only that player's machine receives it. Carries requests to the host and the player's private view back, and moves the screens with the phases. |
| SkirmishSideView | The private view: one side's Groups, orders, markers and sightings. Sent up to ten times a second. |
| SkirmishRequests | Checks every request on the host before it is carried out. |
| SkirmishNetwork | Addresses, the 60 s rejoin URL kept in `GameUserSettings.ini`, and the reason a match ended or never began, which has to survive the map reload that follows. |
| USkirmishSteam | Game-instance subsystem (`Player/SkirmishSteam.*`). Opens and closes a 2-slot invite-only Steam lobby while hosting, opens the Steam invite overlay, asks before following a Steam invite while in a match, forces Steam Datagram Relay (no peer-to-peer IP disclosure), and stays inert when Steam is absent or `-nosteam` is passed. |

What goes to whom:

- A figure goes to its own side and to a side that sees it (`IsNetRelevantFor`). Its channel closes the moment it is lost, so a guest's memory holds no unseen enemy.
- The view goes to its own player. The phase and the enemy's Army go to both.
- The map is not sent: both build it from the seed, and the host puts out a guest whose checksum differs.
- The guest's controlled figure uses Unreal's predicted movement. Everything else it does is a request; a refused one comes back with the next view.
- When Steam is running, traffic uses `SteamSocketsNetDriver` through Valve's relay (`IpNetDriver` is the fallback when Steam is absent or `-nosteam` is passed).
- If a guest disconnects without choosing to leave during Arranging or Fighting, the host pauses the match for up to 60 s, holds the guest's slot with a per-match `?Rejoin=` token, and runs a 3 s countdown to resume once the guest returns and passes the map checksum.

The view counts the requests it answers, so an old one never undoes a newer click, and carries the match number, so news of the last match is dropped. Tests: `Match/Tests/`, `Player/Tests/LinkTests.cpp`, `Player/Tests/SteamTests.cpp`, `UI/Tests/NetMenuTests.cpp`, and [the two-player run](development-workflow.md#two-player-run).

### Unit sandbox

| Type | Responsibility |
| --- | --- |
| SandboxUnitTest | The picks (`FSandboxTestSetup`), the roll into one fight, the launch flags and the setup screen's cycling. Pure functions. |
| TestCourse | The fixed 50 m `FMapPlan`, the start and the enemy spots. Built with `AGeneratedMap::Build`. |
| USandboxTestComponent | Start, restart, held start, release, the G view. `FieldSandboxTest` rebuilds everything from the rolled fight. |
| USandboxPostsComponent | What a sandbox enemy Group does from its post: rooted, patrol, advance. |
| SandboxCombatLog.cpp | A line per `USkirmishBattleComponent::OnBlow`, and the fight clock. |
| USandboxSetupWidget, USandboxLogWidget | `WBP_Sandbox` and `WBP_CombatLog`, made by the widget generator. |

`USandboxTestComponent` fields one Group against the enemy Groups. `UGroupCommandComponent::SetPassive` makes an enemy Group never strike, and `USandboxPostsComponent::SetPost` gives it its movement. A released unit is still possessed, for the camera and the order keys; `ASkirmishCharacter::IsHandDriven` is what stops its own AI, so code that means "the player is moving this figure" asks that and not `IsPlayerControlled`. `SetGhost` swaps a Hidden enemy to the see-through `M_Ghost` material without marking it seen. Tests: `Sandbox/Tests/`; `FSkirmishTestWorld` reveals everyone by default, so a test about hiding turns `bRevealAll` off.

## Boundaries

One machine plays one side against the computer, or two machines play each other over Steam (invite-only lobby via Steam Datagram Relay) or directly by IP on a local network ([two players](#two-players)). Lists of open matches and matchmaking are later stages of [the multiplayer design](superpowers/specs/2026-12-28-multiplayer-network-design.md).

Use C++ for reusable gameplay behavior. Introduce Blueprints when designer tuning or authored presentation becomes useful. Keep theme-specific assets separate from gameplay logic.

See [current state](current-state.md) for verification status and [decisions](decisions.md) for the rationale behind the preview workflow.
