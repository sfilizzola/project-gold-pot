# Class splits (phase 3) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Every class has one job, areas include only earlier areas, and `scripts/lib/boundary_baseline.txt` is empty.

**Architecture:** Move members out of the five large classes into components, and replace the calls that go back up the layers with delegates or flags set from above. No gameplay, control, look or tuning changes.

**Tech Stack:** Unreal 5.9 C++, one module, `scripts/ue`, Python 3 for the runner.

**Spec:** `docs/superpowers/specs/2026-12-28-cpp-structure-design.md` (phase 3 table and "Added after approval")

## Global Constraints

- Invoke the `ponytail:ponytail` skill before writing code (owner, 2026-12-28): smallest complete change, no wrappers, no "for later".
- Feature freeze: no behaviour changes. A test that needs a changed assertion means the split is wrong; only its calls change.
- Callers, tests included, use the new class directly. No forwarding methods are left behind.
- Rewrite callers with a throwaway script in the plan workspace (`receiver->Method(` to `receiver->GetX()->Method(`); do not commit it. The compiler and the test count check it.
- Code moves with its comments, guards and error handling.
- Layers, low to high: Army, Map, Movement, Characters, Combat, Sight, Orders, Match, Player, Sandbox, UI, Game. `Tests/` and `TestSupport/` may include anything.
- Work on `dev`. Never `main`, never a worktree.
- Restore points, local tags never pushed: `before-splits` before Task 1, `before-controller` after the Task 5 play check.
- Every report lists the files the size warning names.
- Every task ends with: unity build as committed code is built (`-DisableAdaptiveUnity`, see `docs/development-workflow.md`), full `scripts/ue test` with at least the previous test count, `scripts/ue run` PASS, baseline and `EXTRA` rows updated, commit.
- A new `UCLASS` needs no redirect. A moved one keeps its name. A renamed or removed property that assets may hold is checked with `scripts/ue py scripts/verify_renames.py` (`RENAMES OK`).

## Where this differs from the approved design

Found while reading the code; each is recorded in the spec by Task 1.

1. **The attack component lives in `Characters`, not `Combat`.** The character owns it and `Characters` may not include `Combat`. `Combat` keeps the Group-against-Group battle.
2. **A new top area, `Game`,** holds the controller and the game mode. They assemble everything, so no lower area can hold them without breaking the order.
3. **Map lifetime leaves the game mode with spawning.** The menus need both and may not include `Game`.
4. **Step 3.5 (game mode) runs before 3.4 (controller),** for the same reason.
5. **`Player`, `Sandbox` and `UI` are now ordered,** in that order. Where a lower one needs to tell a higher one something, it broadcasts or holds a flag.

## Review Focus

- A match restarted (Rematch, R in the sandbox, back to the builder): no flag, delegate binding or component state survives from the last one.
- A delegate nobody bound: sight never learns of attacks, or a screen never opens. Each new delegate has a test that fails without the binding.
- A frame's order of work changes (orders, sight, battle, outcome, camera): the existing tests must pass unchanged.
- The same Group under orders and hand control when control switches or the anchor dies.
- Saved maps and animation blueprints after the character gains components: the lineup and preview maps still open with their bodies.

---

### Task 1: Break the simple upward includes

**Files:** `Army/ArmyRules.h`, `Player/SkirmishMenu.h`, `Movement/SkirmishDeploy.h`, `Match/SkirmishMatch.h`, `Sight/SkirmishQuietClock.h` (new), `Map/GeneratedMap.{h,cpp}`, `Sight/SkirmishSightComponent.cpp`, `Combat/SkirmishEngage.h`, `Sight/SkirmishSight.h`, the spec, `docs/decisions.md`

- [ ] **Step 1:** Record the five differences above in the spec ("Added after approval") and `docs/decisions.md`.
- [ ] **Step 2:** Move `ESkirmishArmy` into `ArmyRules.h`; `FSkirmishSpot`, `ESkirmishSpotResult` and `SkirmishCheckSpot` into `Movement/SkirmishDeploy.h`; `FSkirmishQuietClock` into `Sight/SkirmishQuietClock.h`; `SkirmishSpotCm` and `SkirmishPrefersShooting` (with what only they use) into `Army/ArmyRules.{h,cpp}`. Their tests move to the area that now holds the code.
- [ ] **Step 3:** Replace `AGeneratedMap::UpdateBlocks(World)` with `static void SetSeenBlocks(const UWorld*, TArray<FMapFootprint>)`; the gathering of seen enemy bodies moves to the one caller's area (`grep -rn UpdateBlocks`).
- [ ] **Step 4:** Size warning (owner, 2026-12-28): failing test first in `scripts/tests/test_check_boundaries.py` (a 601-line source file is named in a `WARNING` line and the check still passes; 600 lines and test files are not named), then add it to `check_boundaries.py`, saying the file probably needs a refactor.
- [ ] **Step 5:** Remove the 6 cleared lines from the baseline. Expected: `boundary check: PASS, 13 known violations`.
- [ ] **Step 6:** End-of-task checks and commit.

### Task 2 (3.1): The match loop leaves the controller

**Files:** Create `Match/SkirmishMatchComponent.{h,cpp}`, `Match/Tests/MatchComponentTests.cpp`. Modify `Player/SkirmishController*`, `Sandbox/SandboxUnitTestController.cpp`, `Combat/SkirmishBattleComponent.{h,cpp}`, `Sight/SkirmishSightComponent.{h,cpp}`, `TestSupport/SkirmishTestWorld.h`.

**Produces:**
- `USkirmishMatchComponent`, created by the controller, reached by `ASkirmishController::GetMatch()`.
- `GetCommands()`, `GetEnemyCommands()`, `GetBattle()`, `GetSight()`, `GetOutcome()`, `UpdateOutcome()`, `SetEnemySquad()` move to it.
- `void Advance(float DeltaSeconds, bool bFight = true)`: orders of both sides, then if `bFight` sight, battle unless `bHeld`, outcome.
- `bool bHeld` (set by the sandbox), `FSimpleMulticastDelegate OnBeforeOrders`, `DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchOver, ESkirmishOutcome) OnOver`.
- Battle: `FOnSkirmishStruck OnStruck` with `TConstArrayView<FSkirmishStrike{int32 Side, Group, TargetGroup}>`, broadcast where the controller cast is today. Sight: `bool bHoldScouting`, `FOnNewEnemy OnNewEnemy(int32 Spotter)`. The match component binds both.

- [ ] **Step 1:** Write failing tests `SkirmishSandbox.Match.AdvanceRunsTheLoop` (after `Advance` with two Groups in contact for 2 s, both have lost health) and `SkirmishSandbox.Match.HeldFightStrikesNobody` (same with `bHeld`, health unchanged). Expected: compile failure.
- `OnOver` fires whenever a side is gone; the controller acts on it only in the Match step, keeping today's sandbox message.

- [ ] **Step 2:** Implement. `PlayerTick` and `FSkirmishTestWorld::Tick` both call `Advance`, so the loop exists once.
- [ ] **Step 3:** Baseline loses the 4 lines from battle and sight to controller and sight. Expected: 9 left.
- [ ] **Step 4:** End-of-task checks and commit.

### Task 3 (3.2): Groups

**Files:** Create `Characters/SkirmishRosterComponent.{h,cpp}`, `Sandbox/SandboxPostsComponent.{h,cpp}`. Modify `Orders/GroupCommandComponent.*`, `Movement/SkirmishFormation.*`, `Combat`, `Sight`, `Match`, their callers and tests.

**Produces:**
- `USkirmishRosterComponent`, one per side, `Match->GetRoster(int32 Side)`: `SetCharacters`, `GroupIndexOf`, `GetMembers`, `GetAnchor`, `GetGroupCount`, `GetCommanderGroup`, `GetUnit`, `GetHealth`, `GetMaxHealth`, `DamageGroup`, `GetSecondsSinceHurt`, `GetControlled`; per Group `bHoldFire`, `bPassive`, `TWeakObjectPtr<ASkirmishCharacter> Sought`; `SetReached(int32, bool)` broadcasting `OnReached(int32 Group)`.
- `UpdateFormations` stays in `Orders` for now: `Movement` may not know characters, so it moves in Task 4.
- `USandboxPostsComponent`: `SetPost`, `GetPostGoal`, `TickPatrol`, `TickAdvance`, `PatrolCm`, `StepOutCm`, ticked from `OnBeforeOrders` while the match is not held.
- `UGroupCommandComponent` keeps orders only and writes `bHoldFire` and `Sought` into its roster. `Combat` and `Sight` take rosters, not orders.
- `NoteSpotted` stays on orders; the match component calls it from `OnStruck`.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.Characters.RosterTakesDamageWithoutOrders` (a roster with one Group of 3, no order component: `DamageGroup` by its max health leaves no members).
- [ ] **Step 2:** Implement and rewrite callers. Keep the order of `TickOrders`: a patrol's post is set before that Group's order is applied.
- [ ] **Step 3:** Baseline loses 3 lines (battle to orders, sight to orders, orders to sandbox). Expected: 6 left. Remove the `GroupCommandComponent` row from `EXTRA`.
- [ ] **Step 4:** End-of-task checks and commit.

### Task 4 (3.3a): Movement leaves the character

**Files:** Create `Movement/SkirmishMoveComponent.{h,cpp}`. Modify `Characters/SkirmishCharacter.*`, `Orders`, `Movement/SkirmishFormation.*`, callers and tests.

**Interfaces:** `USkirmishMoveComponent` works on `ACharacter` and includes nothing from `Characters`. `ASkirmishCharacter::GetMover()`.

- Moves to it: move order and arrival (`SetMoveOrder`, `ClearMoveOrder`, `HasMoveOrder`, `GetMoveGoal`, facing), follow (`SetFollowTarget(USkirmishMoveComponent*, const FVector2D&)`, offsets, follow spot), speed (`SetGroupSpeedCap`, `SetTerrainFactor`), path (`SteerPoint(..., const ACharacter* Beside)`, `GetRouteCorners`, `GetPathSearches`, `PathClearance`), stepping aside, `FormationSpot`.
- State it needs from above is set on it each tick by the character: `bool bHandDriven`, `bool bAway` (today `Post.IsSet()`), `bool bTrailing`, `int32 GroupId`, `int32 Side`.
- The character's `Tick` stays the arbiter, in today's order: `bool TickOrderedMove(float)`, else the attack, else `void TickFollow(float, TOptional<FVector> HeldSpot, bool bHeld)`, then `TurnToFacing`.
- `UpdateFormations` moves to `Movement/SkirmishFormation.{h,cpp}` as `void SkirmishLayFormations(TConstArrayView<FFormationGroup>)`, with `struct FFormationGroup { TArray<USkirmishMoveComponent*> Members; int32 Leader = INDEX_NONE; float BodyScale = 1.f; TArray<float> Speeds; };`. Orders builds the list.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.Movement.MoverWalksAPlainCharacter` (a plain `ACharacter` with the component and `SetMoveOrder` 500 cm ahead arrives within 50 cm in 3 s of ticks).
- [ ] **Step 2:** Implement and rewrite callers.
- [ ] **Step 3:** End-of-task checks and commit.

### Task 5 (3.3b): Attack, thrown weapon and camera rig

**Files:** Create `Characters/SkirmishAttackComponent.{h,cpp}`, `Characters/SkirmishThrowComponent.{h,cpp}`, `Characters/SkirmishCameraRigComponent.{h,cpp}`. Modify the character, anim instance, orders, tests.

- Attack (`GetAttack()`): fire rule, leash, priority target, `TickAttack`, `FindTarget`, `FindSeenEnemy`, `FindClosestEnemy`, `CanSee`, vantage, give-up, post (`TakePost`, `ReturnToPost`), `NoteAttack`, `GetAttackedEnemy`, `GetAttackedAt`, `AimedFromYaw`.
- Throw (`GetThrow()`): `EquipThrow`, `UpdateThrow`, `ReleaseThrow`, `SpawnShot`.
- Camera rig: `USkirmishCameraRigComponent : USpringArmComponent`, default subobject still named `CameraArm`; takes `SetCameraFraming`, `GetCameraPivot`, `GetCameraArmLength`, `GetCameraFocusOffset`.
- The actor keeps identity, unit, body and art, sight marks, `Strikes` (it starts the montage, then the components).
- `SetOrderPosture(EGroupOrder)` becomes `SetPosture(ESkirmishPosture{Guard, Ready, Trail})`, mapped in Orders from `Defend`, the other kinds and `Follow`.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.Characters.PostureDecidesTheGait` (`Guard` and standing gives `ESkirmishGait::Guard`; `Ready` gives `Idle`).
- [ ] **Step 2:** Implement and rewrite callers.
- [ ] **Step 3:** Baseline loses `SkirmishCharacter.h -> Orders/GroupOrders.h`. Expected: 5 left. Remove the `SkirmishCharacter` row from `EXTRA`.
- [ ] **Step 4:** End-of-task checks, `verify_renames.py`, `scripts/ue shot` of a match looked at, commit.
- [ ] **Step 5: Owner play check** (movement, attacks, thrown axes, camera). Do not start Task 6 until they report it.

### Task 6 (3.5): Game mode

**Files:** Create `Match/SkirmishFieldComponent.{h,cpp}`, `Game/SkirmishLaunchOptions.{h,cpp}`. Move `Match/SkirmishGameMode.*` to `Game/`. Modify `scripts/lib/{check_boundaries,select_tests}.py` and their tests.

- `USkirmishFieldComponent` on the game mode, found with `FindComponentByClass` from `GetAuthGameMode()`: map lifetime and seeds (`EnsureMap`, `EnsureBackdrop`, `NewPreviewMap`, `HasFixedSeed`, `SetNextSeed`, `ParseSeed`, `SetGeneratedMapEnabled`), `MakeEnemyTeam`, `SpawnTeams(USkirmishMatchComponent&, Player, Enemy)`, `SpawnGroup`, `ClearCharacters`, `FocusBuilderCamera(APlayerController*)`, `FormationSpot`, `EnemyLineX`.
- `SpawnSandboxTest` moves to `Sandbox` and uses `SpawnGroup`.
- After spawning, the match component broadcasts `OnSidesChanged`; the controller takes its squad from the roster there.
- `FSkirmishLaunchOptions::Apply(ASkirmishGameMode&)`: the whole `-Sandbox*` timer block of `BeginPlay`.
- Add to `AGENTS.md`: `Game` holds setup and input binding, never game logic.
- Layers: `Sandbox`, `UI`, `Game` become three layers after `Player`; `Game` tests select `Player Match Sandbox UI`.

- [ ] **Step 1:** Write failing Python tests: `Game` may include `UI`; `UI` may include `Sandbox`; `Sandbox` may not include `UI`; `Player` may not include `Sandbox`; a `Game/` change selects the four areas. Expected: FAIL.
- [ ] **Step 2:** Implement. Existing violations this ordering adds among `Player`, `Sandbox` and `UI` go on the baseline now and must be gone by Task 10.
- [ ] **Step 3:** Baseline loses the 5 game mode lines. Remove the `SkirmishGameMode` row from `EXTRA`.
- [ ] **Step 4:** End-of-task checks, both maps opened by `verify_renames.py`, commit.

### Task 7 (3.4a): Camera and gamepad leave the controller

**Files:** Create `Player/SkirmishViewComponent.{h,cpp}`, `Player/SkirmishGamepadComponent.{h,cpp}`; delete `SkirmishGamepad.cpp`.

- View (`GetView()`): group camera, switch blend, zoom, recentre, tactical view, middle button, orbit, look and look rates, mouse settle, cursor mode, hold view.
- Gamepad (`GetGamepad()`): `NoteInput`, `NoteCursor`, `IsUsingGamepad`, `HandleGamepadKey`, wheel, pad aim height, `ControlHints`, `SelectHint`.

- [ ] **Step 1:** Move members and rewrite callers. No new test: the camera and gamepad tests cover both.
- [ ] **Step 2:** End-of-task checks and commit.

### Task 8 (3.4b): Selection, notices and order gestures

**Files:** Create `Player/SkirmishSelectionComponent.{h,cpp}`, `Player/SkirmishNoticeComponent.{h,cpp}`, `Player/SkirmishOrderInputComponent.{h,cpp}`; delete `SkirmishOrders.cpp`.

- Selection (`GetSelection()`): squad, active slot and group, possession, numbers and labels, command group, recipients, click and box, `HandleLosses`, `bool bReleased` (the sandbox sets it).
- Notices (`GetNotices()`): `Notify`, `GetNotice`, `NotifySelectFirst`, `NotifyReleased`, enemy sighted.
- Order input (`GetOrderInput()`): aim, `OrderContext`, `DescribeOrder`, `OrderPrompt`, press, drag, release, preview and placement, `StopSelected`, `FollowCommander`, `ToggleHoldFire`, `PickEnemy`, selection box.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.Player.NewSquadForgetsSelection` (select two Groups, spawn again: no recipients, no notice, no preview).
- [ ] **Step 2:** Implement and rewrite callers.
- [ ] **Step 3:** Remove the `SkirmishOrders` row from `EXTRA`. End-of-task checks and commit.

### Task 9 (3.4c): Arranging, menu flow and team builder

**Files:** Create `Player/SkirmishArrangeComponent.{h,cpp}`, `Player/SkirmishFlowComponent.{h,cpp}`, `Player/SkirmishTeamBuilderComponent.{h,cpp}`, `UI/SkirmishScreenComponent.{h,cpp}`; delete `SkirmishArrange.cpp`, `SkirmishMenu.cpp`.

- Arrange (`GetArrange()`): everything `Arrange*`, `MoveArranged`, `TurnArranged`, `BeginMatch`, `LeaveArranging`, layout.
- Flow (`GetFlow()`): `Step`, match menu, main menu, new game, regenerate, back, give up, rematch, end match, `IsPlaying`, `OnStepChanged`, `OnLeavingMatch`.
- Builder (`GetBuilder()`): Team, Army, `BuilderAdd`, `BuilderRemove`, `BuilderRemoveLast`, `BuilderStart`, enter and return.
- Screen component (in `UI`): listens to `OnStepChanged` and shows the step's widget; `HasMenuScreen`, `OpenMenuForShot`. Widgets get components with `GetOwningPlayer()->FindComponentByClass<T>()`.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.UI.StepChangeShowsItsScreen` (entering the main menu creates the main menu widget).
- [ ] **Step 2:** Implement and rewrite callers.
- [ ] **Step 3:** Remove the `SkirmishMenu` row from `EXTRA`. End-of-task checks, `scripts/ue shot` of the main menu looked at, commit.

### Task 10 (3.4d): Unit sandbox, and the controller to Game

**Files:** Create `Sandbox/SandboxTestComponent.{h,cpp}` from `SandboxUnitTestController.cpp` (deleted). Move `Player/SkirmishController.*` to `Game/`.

- `USandboxTestComponent` (`GetSandbox()`): setup, start, restart, begin, end, control toggle, show hidden, combat log, fight time, sandbox outcome message. It sets `bHeld`, `bHoldScouting`, `bReleased` and listens to `OnOver`, `OnBlow` and `OnLeavingMatch`.
- The controller keeps component creation, input binding, `InputKey`, and `PlayerTick` calling each component in today's order.
- Nothing outside `Game` includes the controller: the debug dump, HUD state and widgets take `const APlayerController&` and find components.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.Sandbox.LeavingTheFightClearsItsFlags` (leave a held sandbox fight for the main menu, start a match: scouting runs, battle not held, unit under hand control).
- [ ] **Step 2:** Implement, move, rewrite callers.
- [ ] **Step 3:** Remove the `SkirmishController`, `SandboxSetupWidget` and `SkirmishMenuWidgets` rows from `EXTRA`. No `Player`/`Sandbox`/`UI` line is left on the baseline.
- [ ] **Step 4:** End-of-task checks, `verify_renames.py`, commit.
- [ ] **Step 5: Owner play check** (menus, arranging, orders, gamepad, unit sandbox). Do not start Task 11 until they report it.

### Task 11 (3.6): The HUD reads only its state

**Files:** `UI/SkirmishHudState.{h,cpp}`, `UI/SkirmishHudWidgets.cpp`, `UI/SkirmishHUD.cpp`

**Produces:** in `FSkirmishHudState`: `TArray<FVector> SeenEnemies` (minimap dots), `TArray<FSkirmishEnemyView> Enemies` with the fields the overhead loop reads today, `float MapSizeCm`.

- [ ] **Step 1:** Write failing test `SkirmishSandbox.UI.HudStateHoldsOnlySeenEnemies` (one seen and one hidden enemy Group: `SeenEnemies` has the seen figures only; with show-hidden on, `Enemies` has both, one marked hidden).
- [ ] **Step 2:** Implement. No widget keeps a `TActorIterator` or a roster.
- [ ] **Step 3:** Remove the `SkirmishHudState` and `SkirmishHudWidgets` rows from `EXTRA`. End-of-task checks, match screenshot looked at, commit.

### Task 12 (3.7): One home for repeated code, and close

One commit per line; each replaces every copy:

| Repeated | Home |
| --- | --- |
| Gap between two bodies (sight once, battle twice) | `double SkirmishGapCm(const ASkirmishCharacter&, const ASkirmishCharacter&)`, `Combat/SkirmishFieldQueries` |
| Army display names (builder, new game, menu, sandbox setup) | `const TCHAR* ArmyDisplayName(ESkirmishArmy)`, `Army/ArmyRules` |
| Portrait by role (builder, HUD state) | `ESkirmishPortrait PortraitOf(EArmyRole)`, `UI/SkirmishHudState` |
| Nearest seen foe (`FindSeenFoe`, `FindSeenEnemy`) | the attack component, taking the point to measure from |
| Open ground (placement, approach, arranging, spawning) | `bool FMapPathfinder::IsOpen(const FVector2D&, float ClearanceCm, const FVector2D* Beside, double ToleranceCm)`; each caller keeps its own clearance and tolerance (0.1 or 1 cm today) |
| Group footprint (formation box, arranging radius) | they measure different things; merge only if the reading shows otherwise, else record why not |

- [ ] **Step 1:** For each row add one test on the shared function where none covers it, then replace the copies. Commit per row.
- [ ] **Step 2:** Delete `EXTRA` and its use in `select_tests.py`, with the tests that named its rows.
- [ ] **Step 3:** Confirm the baseline is empty (`boundary check: PASS, 0 known violations`); delete the file's entries and the "known violations" wording.
- [ ] **Step 4:** Update `AGENTS.md` (layers, `Game`), `docs/architecture.md`, `docs/current-state.md`, `docs/decisions.md`; lift the feature freeze there only after the owner's check.
- [ ] **Step 5:** End-of-task checks, `scripts/verify_renames.py`, commit.
- [ ] **Step 6: Owner play check** of a whole match and the unit sandbox.
