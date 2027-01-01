# Code map

Where each thing lives, so you can open the right files without reading the module. All paths are under `Source/SkirmishSandbox/`; a name is its `.h` and `.cpp`. `scripts/ue test` fails if this page and the files disagree: add, rename or remove the row with the file. How the parts work together is in [architecture](architecture.md).

Areas are listed lowest first. An area may include its own and the ones above it, never one below. Tests are in `<Area>/Tests/`, shared test helpers in `TestSupport/`. The editor-only asset generator is the separate module `Source/SkirmishSandboxUIGen`.

## Where do I change…

| Change | Start in |
| --- | --- |
| How a unit walks, follows, avoids | `Movement/SkirmishMoveComponent` |
| How a unit picks and reaches an enemy | `Characters/SkirmishAttackComponent` |
| Damage and who strikes whom | `Combat/` |
| What can be seen | `Sight/` |
| What an order does | `Orders/GroupCommandComponent` |
| How a click or key becomes an order | `Player/SkirmishOrderInputComponent` (controller: `SkirmishGamepadComponent`) |
| A new key binding | bind in `Game/SkirmishController`, act in the component it belongs to |
| Unit stats, costs, a new Unit type | `Army/`, then `Characters/SkirmishArmyBodies` for its model |
| Map generation | `Map/` |
| Something on the match HUD | add it to `UI/SkirmishHudState`, draw it in `UI/SkirmishHudWidgets` |
| A menu screen | `UI/SkirmishMenuWidgets`, shown by `UI/SkirmishScreenComponent`, steps in `Player/SkirmishFlowComponent` |

## Army

The rules as data: Armies, Unit types, points, Teams. No world.

| File | Holds |
| --- | --- |
| `ArmyRules` | Unit types, stats, Army names, derived numbers (health, speed, shooting). |
| `ArmyRulesSettings` | The rules in Project Settings > Army Rules. |
| `ArmySpecialRules` | Who a special rule counts for, the total of an effect for a unit, and its ratings as numbers. |
| `ArmyTeam` | One player's Team: buying within the points, random enemy Team. |

## Map

The generated battlefield and paths over it.

| File | Holds |
| --- | --- |
| `MapPlan` | A map as plain data, `PlanMap`, footprints, cell flags. |
| `MapLayers` | The planner's layers, in order (private). |
| `MapTerrain` | Layers: start zones, route, hills, road, water. |
| `MapForest` | Places walkable dense forests before blockers. |
| `MapScatter` | Layers: blockers, slow patches, decoration. |
| `MapPath` | `FMapPathfinder`: A*, clearance, open ground (`IsOpen`, `NearestOpen`). |
| `MapShapes` | Turns a plan into triangles. |
| `MapMeshComponent` | Procedural mesh with its own collision. |
| `GeneratedMap` | The plan built in the world; owns the pathfinders. |
| `MapBlocker` | Interface of a body the map routes others round. |
| `MapGenSettings` | Map numbers in Project Settings. |
| `SkirmishArena` | The flat 40 m arena. |
| `SkirmishSky` | Light and fog shared by both. |

## Movement

How bodies get about and where Groups stand.

| File | Holds |
| --- | --- |
| `SkirmishMoveComponent` | One character: move orders, following, steering, stepping past friends. |
| `SkirmishFormation` | Figure spots in a Group; lining followers up. |
| `SkirmishPlacement` | Where ordered Groups will stand (preview and order). |
| `SkirmishDeploy` | Where Groups may stand while arranging. |

## Characters

One body on the field and what it does by itself.

| File | Holds |
| --- | --- |
| `SkirmishCharacter` | The figure: size, posture, health events, owns its components. |
| `SkirmishArmyBodies` | One subclass per model. |
| `SkirmishAttackComponent` | Picks an enemy, approaches, finds a vantage, line of sight. |
| `SkirmishThrowComponent` | The shot or thrown weapon leaving the hand. |
| `SkirmishCameraRigComponent` | The follow camera arm. |
| `SkirmishRosterComponent` | Who is in each Group of a side, and shared health. |
| `SkirmishViewer` | `ISkirmishViewer`: which side a watcher plays, asked before a figure is sent to it. |
| `SkirmishProjectile` | A cosmetic arrow or axe in flight. |
| `SkirmishAnimInstance` | Feeds the animation blueprints. |
| `AnimNotify_SkirmishStrike` | The frame a melee blow lands. |

## Combat

Group against Group.

| File | Holds |
| --- | --- |
| `SkirmishBattleComponent` | Who strikes whom, each Group at its own rate. |
| `SkirmishNearbyRulesComponent` | Which special rules of friendly Groups nearby help each Group. |
| `SkirmishCombat` | Damage, sides of a blow, blows landing together. |
| `SkirmishForecast` | How a one-on-one fight ends, and damage against no Defense. |
| `SkirmishEngage` | Choosing a target Group. |
| `SkirmishFieldQueries` | Gap between bodies, height, trees. |
| `SkirmishRequest` | `FSkirmishRequest`: a change a guest asks the host for. |

## Sight

What each Team sees.

| File | Holds |
| --- | --- |
| `SkirmishSightComponent` | Marks figures seen or hidden, last-seen markers. |
| `SkirmishSight` | Spotting and shooting distances. |
| `ScoutedGround` | Ground seen so far (gray on the minimap). |
| `SkirmishQuietClock` | Time since a blow; a long quiet reveals. |

## Orders

The order each Group holds. Knows nothing of players.

| File | Holds |
| --- | --- |
| `GroupCommandComponent` | Issues and carries out orders. |
| `GroupEngagement` | Pure Group-level engagement zones and target choice for Defend, Attack and Attack-move. |
| `GroupTargeting` | Reads the field for `GroupEngagement`: the enemy Group a Group takes on and the figure it goes for. |
| `GroupOrders` | The order kinds and their names. |

## Match

One match and what is put on the field.

| File | Holds |
| --- | --- |
| `SkirmishMatchComponent` | The match loop over both sides (`Advance`), outcome. |
| `SkirmishVersusComponent` | The two-player match on the host: who is in, their Teams, map seed and check, the phase. |
| `SkirmishSideView` | What one side alone may know: exported from the host, mirrored into a guest's components. |
| `SkirmishRequests` | The host's checks on what a player asks for, and where a Group may be arranged. |
| `SkirmishFieldComponent` | The map, seeds, spawning Teams and Groups. On the game mode. |
| `SkirmishMatch` | The outcome rule. |
| `SkirmishMarch` | Who goes where when the computer opponent marches. |
| `SkirmishOpponentComponent` | The computer opponent: gives one side its Orders. |

## Player

What the human does, each a component on the controller.

| File | Holds |
| --- | --- |
| `SkirmishLinkComponent` | A two-player match between the machines: a player's requests to the host, what the host tells it, the screens by phase. |
| `SkirmishNetwork` | This machine's addresses and the last one joined. `USkirmishFarewell`: why a two-player match ended or never began. |
| `SkirmishSteam` | Steam availability, relay-only setup, invite-only lobby and accepted invites. |
| `SkirmishSelectionComponent` | Controlled Group, numbers, recipients, possession. |
| `SkirmishGivenOrdersComponent` | Local order times and destinations. |
| `SkirmishOrderInputComponent` | Aim, selection box, press-drag-release, order preview. |
| `SkirmishViewComponent` | Camera, tactical view, cursor, zoom. |
| `SkirmishCamera` | Camera settings and framing maths. |
| `SkirmishGamepadComponent` | Controller keys, selection wheel, hint text. |
| `SkirmishArrangeComponent` | Arranging Groups before a match. |
| `SkirmishTeamBuilderComponent` | Buying the Team. |
| `SkirmishFlowComponent` | Which step or screen; match menu, result, rematch. |
| `SkirmishNoticeComponent` | The short message line. |
| `SkirmishAlertComponent` | Battle alerts and `Z` to look at the latest. |
| `SkirmishMenu` | The steps (`ESkirmishStep`). |
| `SkirmishDebug` | The `Sandbox.Dump` state dump. |

## Sandbox

The unit sandbox only.

| File | Holds |
| --- | --- |
| `SandboxTestComponent` | Starting, restarting and releasing a sandbox fight; whose range circles show, and their sizes. |
| `SandboxUnitTest` | The picks and the roll into one fight. |
| `SandboxPostsComponent` | Enemy behaviour from a post: rooted, patrol, advance. |
| `SandboxCombatLog` | The line per blow. |
| `TestCourse` | The fixed 50 m course. |

## UI

What is drawn. Reads state, decides nothing about the game.

| File | Holds |
| --- | --- |
| `SkirmishRouteRibbon` | Ground-following route strips and shared mesh data. |
| `SkirmishOrderFlag` | Camera-facing numbered order flags. |
| `SkirmishHUD` | Hosts order meshes. Canvas drawing: previews, crosshair, sandbox range circles. |
| `SkirmishHudState` | One frame of the game as plain data for the widgets. |
| `SkirmishHudWidgets` | Match HUD widgets, minimap. |
| `SkirmishIntelWidgets` | Alert lines, the enemies in view and the fight forecast. |
| `SkirmishMenuWidgets` | Menu screens, buttons, popup. |
| `SkirmishNetMenuWidgets` | The Host and Join screens. |
| `SkirmishMatchScreens` | The screens at either end of a match: arranging, and the result with its rematch vote. |
| `SkirmishMenuStyle` | Shared colours and sizes. |
| `SkirmishUnitArt` | Role icons and Unit portrait names, shared by the HUD and the builder. |
| `SkirmishBuilderWidget` | The team builder screen. |
| `SkirmishBuilderDetails` | What the builder says about a Unit type: its numbers and one-line summary. |
| `SkirmishScreenComponent` | Shows the screen of each step. |
| `SandboxSetupWidget` | The sandbox picks screen. |
| `SandboxLogWidget` | The combat log widget. |

## Game

Puts the game together. No game logic.

| File | Holds |
| --- | --- |
| `SkirmishController` | Binds input, creates the components, connects their events. |
| `SkirmishGameMode` | Chooses controller, game state and HUD, starts the menu or a flagged match. |
| `SkirmishGameState` | Creates and owns the match: both rosters and order components, battle, sight, match. |
| `SkirmishLaunchOptions` | The `-Sandbox*` launch flags. |
