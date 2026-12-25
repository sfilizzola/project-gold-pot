# Commander-first Controls Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The player leads as a Commander who fights and gives each of up to seven squads a standing order in two presses.

**Architecture:** A new `USquadCommandComponent` holds one order queue per group and drives the group's characters; the player controller only turns input into orders, so a computer opponent can use the same component later. `ASandboxDummy` loses its four stances and gets a fire rule; movement, placement, pathfinding and camera stay as they are.

**Tech Stack:** Unreal Engine 5.9 C++, legacy input (`DefaultInput.ini` + `BindKey`), UMG, automation tests in `Source/SkirmishSandbox/Private/Tests`.

**Spec:** [docs/superpowers/specs/2026-12-25-command-controls-design.md](../specs/2026-12-25-command-controls-design.md). Read it first.

## Global Constraints

- Time never pauses or slows. No menu or gesture changes time dilation.
- Keyboard and mouse lead. Pad bindings keep working only where a command maps directly.
- Orders go through `USquadCommandComponent`, never straight from input to a character.
- Values: double tap 0.3 s; queue 4; melee defend leash 300 cm; melee attack-move engage 800 cm; scout sight 2500 cm.
- Every task ends with `scripts/ue build` BUILD PASS and `scripts/ue test` TESTS PASS (editor closed), then a commit on `command-controls` (branched from `dev`) merged into `dev`. Never `main`, never a worktree.
- Leave `.claude/settings.json` and `unreal-engine-skills/` out of commits.
- Test worlds use Stopped enemies unless a test asks for another state.
- Test names are `SkirmishSandbox.<Area>.<Name>`. "Ticks" below means `FSandboxTestWorld::Tick(frames)` at 60 fps.

## Review Focus

- A selected squad is wiped out while an order key is held: the others get the order, no crash (Task 7).
- A number with no squad or a wiped-out squad is tapped or double-tapped: nothing changes (Task 6).
- The Commander dies while you drive another squad: followers Defend, Tab does nothing and says why (Tasks 5, 6).
- Window focus is lost or the view changes while an order key is held: nothing is issued (Task 7).
- A queued attack target dies before its turn: that order is skipped (Task 3).

## Files

| File | Responsibility |
| --- | --- |
| `Public/SquadOrders.h`, `Private/SquadOrders.cpp` (new) | Order types and the queue. Pure, no actors |
| `Public/SquadCommandComponent.h`, `Private/SquadCommandComponent.cpp` (new) | Runs each group's current order |
| `SandboxDummy.*` | Fire rule, taking damage |
| `SandboxEnemy.*`, `SandboxProjectile.*` | Test enemies in four states |
| `SandboxController.*`, `SandboxOrders.cpp` | Selection, control, gestures, aim |
| `UI/SandboxHudState.*`, `UI/SandboxHudWidgets.*`, `SandboxHUD.cpp` | Feedback |
| `Private/Tests/SandboxOrderTestHelpers.h` (new), `CommandTests.cpp` (new) | Shared helpers and new tests |

---

### Task 1: Defend fights back

**Files:** Modify `Public/SandboxDummy.h`, `Private/SandboxDummy.cpp`, `Private/Tests/RecipientTests.cpp`. Create `Private/Tests/SandboxOrderTestHelpers.h`, `Private/Tests/CommandTests.cpp`.

**Interfaces — Produces:**
```cpp
enum class EFireRule : uint8 { None, FromSpot, Seek };
// EngageCm: Seek only, how near an enemy must be to be taken on (0 = any distance).
void ASandboxDummy::SetFireRule(EFireRule Rule, float EngageCm = 0.f);
EFireRule ASandboxDummy::GetFireRule() const;
```
Helpers header holds `SpawnSpread`, `SpawnEnemy`, `SpawnWall`, `At`, moved unchanged from `RecipientTests.cpp`.

- [ ] Move the helpers into the header; run tests; expect the same pass count as before.
- [ ] Write `Command.DefendShoots` (team `C1,M1,L1`): group 1 Defend, enemy 600 cm from it, 120 ticks → enemy lost HP, group 1 anchor moved < 20 cm. Group 2 (melee) Defend, enemy surface 200 cm from a member's spot → enemy lost HP and, 180 ticks after the enemy is destroyed, the member is within 50 cm of its spot. Enemy 600 cm from group 2 → it does not move.
- [ ] Run; expect FAIL (no HP lost).
- [ ] Implement. `SetStance` maps Defend → `FromSpot`, Attack → `Seek`, Idle and Follow → `None`. `Tick` calls `TickAttack` by fire rule instead of by stance. `FromSpot` ranged never moves; melee moves only to targets within 300 cm of its spot, then walks back.
- [ ] Build, test, commit: `Make Defend fight back`.

### Task 2: Test enemies in four states

**Files:** Modify `SandboxEnemy.*`, `SandboxProjectile.*`, `SandboxDummy.*`, `SandboxGameMode.*`, `GeneratedMap.cpp` (`UpdateBlocks`), `SkirmishRules.h`, `Config/DefaultGame.ini`, `Tests/SandboxTestWorld.h`, `Tests/CommandTests.cpp`.

**Interfaces — Produces:**
```cpp
int32 ASandboxDummy::ApplyHit(int32 Damage);                 // returns damage dealt; destroys at 0
float ASandboxDummy::GetSecondsSinceHit() const;             // large if never hit
enum class EEnemyState : uint8 { Stopped, StoppedFighting, Moving, MovingFighting };
void  ASandboxEnemy::SetState(EEnemyState State);
bool  ASandboxEnemy::Moves() const;
enum class EEnemyMix : uint8 { Mixed, Stopped, StoppedFighting, Moving, MovingFighting };
void  ASandboxGameMode::SetEnemyMix(EEnemyMix Mix);          // call before spawning
// FSkirmishRules: EEnemyMix EnemyMix=Mixed; float EnemyRangeCm=1000; int32 EnemyDamage=4;
//                 float EnemyAttackIntervalSeconds=1.5f; float EnemySpeedCmPerSecond=300; float EnemyPatrolCm=1500
```
Launch flag `-SandboxEnemies=Mixed|Stopped|StoppedFighting|Moving|MovingFighting` overrides the setting. `Mixed` deals the four states in turn along the spawn line.

- [ ] Write `Command.EnemyStates`, 180 ticks each, one enemy and one Medium group 600 cm apart: Stopped → neither moves nor loses HP from it. StoppedFighting → group HP fell, and not with a wall between. Moving → the enemy left its start, stayed within 750 cm of it, fired nothing. MovingFighting from 2000 cm → it closed to within 1000 cm, stopped, and group HP fell.
- [ ] Write `Command.UnitsDie`: a Small with 4 HP hit once is destroyed, and after one more tick the group has 3 members.
- [ ] Write `Command.EnemyMix`: Mixed spawns all four states; each single mix spawns only that one.
- [ ] Write `Map.MovingEnemyIsNoBlock`: on a generated map a moving enemy adds no path block, a stopped one does.
- [ ] Run; expect FAIL.
- [ ] Implement. The enemy ticks; moving states steer with `FMapPathfinder::Find` on a map and straight on the flat arena, repathing at most twice a second. `UpdateBlocks` skips enemies where `Moves()`. A projectile launched by an enemy overlaps pawns and damages `ASandboxDummy` only; a dummy's shot still ignores pawns. The test harness sets the mix to Stopped before spawn, so older tests are unchanged.
- [ ] Build, test, `scripts/ue run`, commit: `Add test enemies that move and fight`.

### Task 3: Order queue

**Files:** Create `Public/SquadOrders.h`, `Private/SquadOrders.cpp`; test in `CommandTests.cpp`.

**Interfaces — Produces:**
```cpp
enum class ESquadOrder : uint8 { Defend, Move, AttackMove, AttackTarget, Scout, Follow };
struct FSquadOrder { ESquadOrder Kind = ESquadOrder::Defend; FVector Goal = FVector::ZeroVector; TOptional<float> Yaw;
                     TWeakObjectPtr<ASandboxEnemy> Target; int32 Leader = INDEX_NONE; };
struct FSquadOrderQueue {
    static constexpr int32 MaxOrders = 4;
    void Set(const FSquadOrder& Order);                 // replaces everything
    bool Append(const FSquadOrder& Order);              // false when full or the last is Defend or Follow
    const FSquadOrder& Current() const;                 // never empty
    TConstArrayView<FSquadOrder> All() const;
    void Finish(const FVector& EndedAt);                // next order, else Defend at EndedAt
    void Abort(const FSquadOrder& Resume);              // drops the queue and takes up Resume
    bool bHoldFire = false;
};
```
A fresh queue holds Defend. A lone default Defend does not block `Append`: appending to it replaces it.

- [ ] Write `Command.Queue`: fresh → Defend; Set(Move A), Append(AttackMove B), Finish(A) → AttackMove B; Finish(B) → Defend at B. Fifth append returns false. Append after Set(Follow) returns false. Abort(Defend at P) from a queue of 3 → `All().Num()==1`, Defend at P; Abort(Follow) → Follow. Queue [Move, AttackTarget(dead), Move C]: after Finish, `Current()` is Move C.
- [ ] Run; expect FAIL to compile. Implement. Run; expect PASS. Commit: `Add the squad order queue`.

### Task 4: Command component replaces stances

**Files:** Create `SquadCommandComponent.*`. Modify `SandboxController.*`, `SandboxOrders.cpp`, `SandboxDummy.*`, `SandboxGameMode.cpp`, `SandboxHUD.cpp`, `UI/SandboxHudState.*`, every test using `SetStance`/`EDummyStance`.

**Interfaces — Consumes:** Tasks 1, 3. **Produces:**
```cpp
class USquadCommandComponent : public UActorComponent {
    void SetSquad(const TArray<ASandboxDummy*>& Squad);          // groups by GroupId in first-seen order
    bool Issue(int32 Group, const FSquadOrder& Order, bool bQueue);
    void TickOrders(float DeltaSeconds);                          // PlayerTick and the test harness call it
    const FSquadOrderQueue& GetQueue(int32 Group) const;
    void SetDriven(int32 Group);                                  // the hand-driven group, INDEX_NONE for none
    void SetHoldFire(int32 Group, bool bHold);
};
USquadCommandComponent* ASandboxController::GetCommands() const;
void ASandboxDummy::SetOrderPosture(ESquadOrder Order);           // Defend crouches; replaces Stance
```

| Order | Move order | Fire rule | Finishes |
| --- | --- | --- | --- |
| Defend | to Goal | FromSpot | never |
| Move | to Goal | None | on arrival |
| AttackMove | to Goal, paused while engaging | Seek, ranged range / melee 800 | on arrival |
| AttackTarget | priority target | Seek | target gone |

- [ ] Write `Command.Orders` (team `C1,M1,L1,S1`): after spawn every queue is Defend. Move past an enemy 600 cm off the route → enemy HP unchanged, then on arrival Defend and HP falls. AttackMove past a destructible enemy → enemy destroyed, then the anchor arrives within 100 cm of Goal. Melee AttackMove with an enemy 1500 cm aside → ignored. AttackTarget → destroyed → Defend where it stands. Hold fire on a Defend group by an enemy → HP unchanged.
- [ ] Run; expect FAIL.
- [ ] Implement, delete `EDummyStance`. Old tests that set Attack to make units hunt call `SetFireRule(EFireRule::Seek)`; Idle assertions become Defend. `-SandboxAttack` issues AttackMove at the enemy start zone; `-SandboxDefend` issues Defend. The existing keys map for now: X Defend, C AttackMove at crosshair, Z nothing, G Move.
- [ ] Build, test, `scripts/ue run`, commit: `Run squad orders through a command component`.

### Task 5: Follow and Scout

**Files:** Modify `SquadCommandComponent.*`, `SandboxController.*`, `SandboxOrders.cpp`, tests. Older tests that expect groups to stand still after spawn give them Defend first.

**Interfaces — Produces:**
```cpp
int32 ASandboxController::GetCommanderGroup() const;              // INDEX_NONE when dead
struct FScoutSighting { FVector At; double Time; int32 Group; };
TConstArrayView<FScoutSighting> USquadCommandComponent::GetSightings() const;
```
Follow keeps `FollowTarget` behaviour with fire rule `FromSpot` (no leaving the spot). `F` always means `Leader = GetCommanderGroup()`.

- [ ] Write `Command.Follow`: after spawn every non-Commander group is on Follow with the Commander as leader (the component sets this in `SetSquad`; update the Task 4 spawn assertion); group 1 follows the Commander, control group 2, move the Commander 800 cm → group 1 ends nearer the Commander than group 2. Destroy the leader → queue is Defend. A following group shoots an enemy in range without leaving its spot.
- [ ] Write `Command.Scout`: scout toward an enemy 2000 cm ahead with a queued Move → never fires, one sighting at the enemy, queue drops to the one order held before the scout: from Follow it follows again; from Defend it returns within 150 cm of its post. Damage from an unseen source also aborts. No enemy → arrives and Defends.
- [ ] Run; expect FAIL. Implement: sight is `CanSee` within 2500 cm by any living member; the component keeps the order held when the Scout was issued and aborts to it. Run; PASS. Commit: `Add follow and scout orders`.

### Task 6: Commander first: selecting and taking control

**Files:** Modify `SandboxController.*`, `SandboxOrders.cpp`, `SandboxGameMode.cpp`, `SandboxGamepad.cpp`, `SkirmishTeam.*`, `UI/SandboxBuilderWidget.cpp`, `UI/SandboxHudState.cpp`, `Config/DefaultInput.ini`, tests.

**Interfaces — Produces:**
```cpp
int32 ASandboxController::GroupForNumber(int32 Number) const;     // 1..7 = non-Commander groups in team order
int32 ASandboxController::NumberForGroup(int32 Group) const;      // 0 for the Commander
void  ASandboxController::TapNumber(int32 Number, bool bShift, double Now);
void  ASandboxController::TakeCommander();                        // Tab
```

- [ ] Write `Command.Numbers`: tap 2 → recipients = {GroupForNumber(2)}, control unchanged; Shift+tap 1 adds; tap 0 selects all but the Commander and the driven group. Tap 2 at t=0 and t=0.2 → driving squad 2, selection empty, Commander queue Defend; t=0 and t=0.4 → still the Commander. Tab → Commander; the squad left holds Defend where it stands. Tap or double-tap 7 with no squad, or a wiped squad → nothing changes. Driven squad destroyed → control returns to the Commander. Commander destroyed → Tab keeps control and `GetNotice()` is not empty. Box and click never select the Commander.
- [ ] Write `Command.NeedsCommander`: `BuilderStart()` returns false for a team without one.
- [ ] Run; expect FAIL. Implement. Bind `Zero`..`Seven` with `BindKey`; remove `Select1`–`Select4` mappings, keys 8 and 9, `R`, Shift+Tab. Call `Commands->SetDriven` on possess. Pad LB/RB and the wheel keep cycling and selecting. `-SandboxTeam=` without `C` still spawns (debug only). Update older switching tests to `SelectGroup` where they pressed keys.
- [ ] Build, test, commit: `Select squads by number and double tap to take control`.

### Task 7: One gesture for every order

**Files:** Modify `SandboxController.*`, `SandboxOrders.cpp`, `SandboxGamepad.cpp`, `Config/DefaultInput.ini`, tests.

**Interfaces — Produces:**
```cpp
enum class EOrderVerb : uint8 { Smart, AttackMove, Defend, Scout };
void ASandboxController::BeginOrder(const FSandboxAim& Aim, EOrderVerb Verb = EOrderVerb::Smart);
bool ASandboxController::EndOrder(bool bQueue = false);
void ASandboxController::StopSelected();          // X: Defend where each stands
void ASandboxController::FollowCommander(bool bQueue);   // F
void ASandboxController::ToggleHoldFire();        // H: recipients, else the driven group
```

| Key | Call |
| --- | --- |
| Right mouse, E, C, V press/release | `BeginOrder(aim, Smart/AttackMove/Defend/Scout)` / `EndOrder(Shift)` |
| X, F, H | `StopSelected`, `FollowCommander`, `ToggleHoldFire` |

- [ ] Write `Command.Gesture`: each verb on ground gives every recipient that `ESquadOrder` with the dragged yaw; a verb aimed at an enemy gives AttackTarget for Smart and the ground beside it for the others; Smart on a friendly squad gives Follow with that leader, and a follow cycle is refused as today. Shift queues, and the second placement is planned from the first goal. Nothing selected → no order, notice shown. After any order, X, F or H the recipients are empty; with Shift held they stay. One recipient destroyed between Begin and End → the other is ordered. `FlushPressedKeys()`, Esc or a view change between Begin and End → nothing issued. A second order key while one is held is ignored. H with two recipients, one holding → both hold; again → both fire.
- [ ] Run; expect FAIL. Implement. Delete `MoveOrderPressed`, `OrderMoveToAim`, stance actions, `ToggleFollow` and their mappings; pad X → Smart at reticle, D-pad Up → AttackMove, Left → Stop, Y → Follow, Down unbound. `DescribeOrder` takes the verb and names it.
- [ ] Build, test, commit: `Give every placed order the same press, drag and release`.

### Task 8: Left click attacks

**Files:** Modify `SandboxController.*`, `SandboxDummy.*`, `SandboxProjectile.cpp`, `SandboxGamepad.cpp` (none needed for pad), tests.

**Interfaces — Produces:** `bool ASandboxDummy::AttackToward(const FVector& Point);` — ranged fires at the point, melee strikes the enemy in front within reach; false while the attack timer runs.

- [ ] Write `Command.ManualAttack`: Commander does not attack an enemy in range over 120 ticks; `AttackToward` damages it; a second call within the interval returns false. In a driven squad the other members damage it on their own and the anchor does not; with hold fire on they do not, and `AttackToward` still works. In tactical view the left button selects and nothing is fired.
- [ ] Write `Command.Bodyguard`: a melee and a ranged group follow the Commander; `AttackToward` an enemy 700 cm from the Commander: both damage it, the melee group leaving its spot, and both are back following once it is destroyed. An enemy 900 cm away: the melee group stays. A group on hold fire stays. A group following a named group does not join.
- [ ] Write `Command.LeaveWhileFighting`: in a driven group, `AttackToward` an enemy, take the Commander within 3 s: that group's order is AttackTarget on it, and Defend once it is destroyed. Leaving 4 s after the last attack, or after it died, gives Defend where it stands.
- [ ] Run; expect FAIL. Implement: in action view `SelectPressed` starts firing, repeating at the interval while held; aim point from `ResolveAim` through the crosshair. The driven anchor's fire rule is `None`, driven members' `FromSpot`.
- [ ] Build, test, commit: `Attack with the left button`.

### Task 9: Seeing your squads

**Files:** Modify `UI/SandboxHudState.*`, `UI/SandboxHudWidgets.*`, `SandboxHUD.cpp`, `scripts/create_hud_assets.py` if a widget needs a new element, `Tests/HudTests.cpp`. Read `docs/menu-style.md` and `docs/hud-assets.md` first.

**Interfaces — Produces** (added to `FSandboxGroupView`):
```cpp
int32 Number;                    // NumberForGroup; 0 = Commander
ESquadOrder Order; bool bHoldFire; bool bUnderFire;   // hit in the last 3 s
float DistanceM;                 // from the driven anchor
TArray<FVector> Destinations;    // current then queued
// FSandboxHudState: TArray<FVector> Sightings;  // last 5 s
```
`ESandboxOrder` becomes Defend, AttackMove, Scout, Follow, Move, Stop, HoldFire.

- [ ] Write `Hud.SquadState`: each field after a known setup (queued orders, one hit group, a sighting older than 5 s dropped). `Hud.EdgeArrow`: a new pure `bool EdgePoint(const FVector2D& Screen, bool bBehind, const FVector2D& Size, float Margin, FVector2D& Out)` returns false on screen and a point on the margin rectangle otherwise, mirrored when behind.
- [ ] Run; expect FAIL. Implement the state, then cards, a short notice on each new sighting, world markers with number and order, route lines, edge arrows, minimap destinations and sightings, the new hint text in `ControlHints`.
- [ ] Build, test, `scripts/ue shot Saved/command-hud.png -SandboxSeed=1 -SandboxAttack -SandboxShotAfter=8`; read the image; fix overlaps. Commit: `Show each squad's order, place and danger`.

### Task 10: Tactical tap or hold, and the Esc menu

**Files:** Modify `SandboxController.*`, `SandboxMenu.cpp`, `UI/SandboxMenuWidgets.*`, `SandboxCamera.h` (remove `bTacticalViewToggle`), tests.

**Interfaces — Produces:** `void TacticalPressed(double Now); void TacticalReleased(double Now);` (held under 0.25 s toggles, longer is a peek); `void OpenMatchMenu(); void CloseMatchMenu(); bool IsMatchMenuOpen() const;`

- [ ] Write `Tactical.TapOrHold`: 0.1 s press stays tactical after release, next tap leaves; 0.5 s press leaves on release. `Menu.MatchMenu`: Esc cancels a gesture, then clears selection, then opens; the world keeps ticking and movement input is ignored while open; Resume closes; Back to builder and Exit each ask first; B does nothing.
- [ ] Run; expect FAIL. Implement; the overlay lists the controls.
- [ ] Build, test, commit: `Toggle or peek the tactical view; add the match menu`.

### Task 11: Docs and play check

**Files:** `docs/game-design.md` (controls table), `docs/controls-and-camera.md` (mark replaced parts, link the spec), `docs/current-state.md`, `docs/decisions.md`, `docs/architecture.md`, `docs/development-workflow.md`.

- [ ] Update each from what was built. `decisions.md`: commander-first, stances replaced, radial wheel still not built. `current-state.md`: commands run and their real output, and what no person has tried.
- [ ] Run `scripts/ue build`, `scripts/ue test`, `scripts/ue run`; record results.
- [ ] Commit: `Document the commander-first controls`. Then ask the owner to play: defend one squad, scout with another, attack-move a third while advancing.
