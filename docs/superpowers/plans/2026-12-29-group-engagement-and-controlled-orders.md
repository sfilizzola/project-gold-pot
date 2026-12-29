# Group Engagement and Controlled-Group Orders Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make Group engagement and line-of-sight Group-wide with separate **Defend** (half-sight melee guard / range-only ranged) and **Attack** (full `max(Sight, Range)`) standing Orders, switch `E`/`C`/`V` to arm-then-click (double-press for in-place Attack/Defend), and let all order inputs command the **Controlled group** (including the Commander) in single-player and two-player matches.

**Architecture:** Extract pure Group target/zone selection into `Orders/GroupEngagement`, add `EGroupOrder::Attack`, and drive each Group's anchor from `UGroupCommandComponent` while formation members stay in formation. Track **in hand** vs explicit **Order** on the Controlled group using the existing `ASkirmishCharacter::SetReleased` / `IsHandDriven` hook (with Host unpossess/re-possess for Guests), and replace press-release on `E`/`C`/`V` with an armed state in `USkirmishOrderInputComponent`.

**Tech Stack:** Unreal Engine 5.9, C++ (`Source/SkirmishSandbox`), Unreal Automation Tests (`scripts/ue build`, `scripts/ue test`, `scripts/ue net`).

**Spec:** `docs/superpowers/specs/2026-12-29-squad-engagement-and-orders-design.md`

## Global Constraints

- Follow area layer order (`Army` < `Map` < `Movement` < `Characters` < `Combat` < `Sight` < `Orders` < `Match` < `Player` < `Sandbox` < `UI` < `Game`). Never add entries to `scripts/lib/boundary_baseline.txt`.
- Keep every source file under 600 lines where practical (tests aside); note in the report if a touched file exceeds 600 lines.
- Update `docs/code-map.md` whenever adding, renaming, or removing a source file (`scripts/ue test` fails otherwise).
- Use `CONTEXT.md` terminology in code comments, UI copy, and docs (**Group**, **Team**, **Order**, **Controlled group**, **in hand**, **Recipients**, **Order preview**, **Command line**).
- Work directly on `dev` (no git worktrees); do not touch untracked/dirty user assets (such as `Content/Maps/SkirmishArena.umap`).
- Run `scripts/ue build && scripts/ue test --changed` after each task; run full `scripts/ue test`, `-DisableAdaptiveUnity` build, and `scripts/ue net` at the end.
- All project test names follow `SkirmishSandbox.<Area>.<Name>`.

## Review Focus

1. **Toggling Tactical view (`Q`) while `E`/`C`/`V` is armed:** `ASkirmishController` currently wires `View->OnTacticalChanged` to `OrderInput->DropGestures()`; toggling `Q` must drop an active drag/box only and keep `E`/`C`/`V` armed. *(Pinned in Task 5.)*
2. **Repeated WASD pulses within 0.5 s on `Defend`/`Attack`:** Continuous or tapped WASD must keep resetting the 0.5 s re-post timer so the Group never jerks back mid-steering, and on expiry re-post at the Group's new location rather than walking back to the old post. *(Pinned in Task 4.)*
3. **Computer opponent stalling when `AttackMove` ends in `Attack`:** `USkirmishOpponentComponent::Give` and `HuntGoal` currently treat `EGroupOrder::Defend` as an arrived `AttackMove`; both must also accept `EGroupOrder::Attack` or the opponent will re-issue orders every 0.5 s and stall. *(Pinned in Task 3.)*
4. **Marksmen (`Range > Sight`) and non-anchor Characters already able to strike:** `Attack` zone must be `max(Sight, Range)`, and when any formation member already has a clear shot in Range (or melee contact), the anchor must stop so the Group fires immediately instead of walking closer. *(Pinned in Tasks 2 & 3.)*
5. **Two-player Guest authority and view flicker:** A Guest's `TakeHand` / Controlled-group `Order` request must be refused for the Host's side, wiped Groups, or during Arranging; and `FSkirmishSideView` must mirror `bInHand` alongside `Answered` so the Guest HUD reflects the Host's state without stale overwrite. *(Pinned in Task 6.)*

---

### Task 1: Army Rules Engagement Settings & `EGroupOrder::Attack`

**Files:**
- Modify: `Source/SkirmishSandbox/Army/ArmyRules.h:90-103`
- Modify: `Source/SkirmishSandbox/Army/ArmyRules.cpp` (`Validate`)
- Modify: `Source/SkirmishSandbox/Orders/GroupOrders.h:8-17`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.cpp:12-43`
- Test: `Source/SkirmishSandbox/Army/Tests/ArmyRulesTests.cpp`

**Interfaces:**
- Produces:
  - `FArmySightRules::GuardZoneFraction` (`float`, default `0.5f`, valid range `(0.f, 1.f]`)
  - `FArmySightRules::EngageBreakOffCm` (`float`, default `200.f`, valid range `>= 0.f`)
  - `EGroupOrder::Attack` (last value in `EGroupOrder`, index 6; `GroupOrderName(EGroupOrder::Attack)` returns `TEXT("ATTACK")`)

- [ ] **Step 1: Write failing tests in `Source/SkirmishSandbox/Army/Tests/ArmyRulesTests.cpp`**

Add assertions checking defaults (`Rules.Sight.GuardZoneFraction == 0.5f`, `Rules.Sight.EngageBreakOffCm == 200.f`) and validation failures when `GuardZoneFraction <= 0.f`, `GuardZoneFraction > 1.f`, or `EngageBreakOffCm < 0.f`.

- [ ] **Step 2: Run changed tests to verify failure**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Army.`
Expected: FAIL (compile error: missing `GuardZoneFraction` / `EngageBreakOffCm`).

- [ ] **Step 3: Add rules fields, validation, and `EGroupOrder::Attack`**

- In `Army/ArmyRules.h` inside `FArmySightRules`: add `UPROPERTY(EditAnywhere, Category = "Sight") float GuardZoneFraction = 0.5f;` and `UPROPERTY(EditAnywhere, Category = "Sight") float EngageBreakOffCm = 200.f;`.
- In `Army/ArmyRules.cpp` inside `FArmyRules::Validate`: reject `Sight.GuardZoneFraction <= 0.f || Sight.GuardZoneFraction > 1.f` and `Sight.EngageBreakOffCm < 0.f`.
- In `Orders/GroupOrders.h`: add `Attack` after `Follow` in `EGroupOrder` ("hold the spot aggressively: engage seen enemies in Sight/Range and return").
- In `Orders/GroupCommandComponent.cpp`: handle `EGroupOrder::Attack` in `GroupOrderName` (`TEXT("ATTACK")`) and `PostureFor` (`ESkirmishPosture::Ready`).

- [ ] **Step 4: Run tests to verify pass**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Army/ Source/SkirmishSandbox/Orders/GroupOrders.h Source/SkirmishSandbox/Orders/GroupCommandComponent.cpp
rtk git commit -m "feat(orders): add guard zone rules and Attack order kind"
```

---

### Task 2: Pure Group-Level Engagement Logic (`Orders/GroupEngagement`)

**Files:**
- Create: `Source/SkirmishSandbox/Orders/GroupEngagement.h`
- Create: `Source/SkirmishSandbox/Orders/GroupEngagement.cpp`
- Create: `Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp`
- Modify: `docs/code-map.md` (add `GroupEngagement` row under `## Orders`)

**Interfaces:**
- Consumes: `EGroupOrder`, `FArmySightRules` (`GuardZoneFraction`, `EngageBreakOffCm`)
- Produces (in `Orders/GroupEngagement.h`, pure data — no `UWorld` or `AActor` dependency):
  - `struct FGroupEngageFigure { FVector2D Spot; float RadiusCm = 0.f; };`
  - `struct FGroupEngageEnemy { int32 Group = INDEX_NONE; TArray<FGroupEngageFigure> Figures; bool bClearLine = false; bool bCanStrikeNow = false; bool bContact = false; };`
  - `struct FGroupEngageQuery { EGroupOrder Order = EGroupOrder::Defend; bool bShoots = false; float SightCm = 0.f; float RangeCm = 0.f; float GuardFraction = 0.5f; float BreakOffCm = 200.f; TOptional<float> LeashCm; int32 PreferredGroup = INDEX_NONE; int32 CurrentGroup = INDEX_NONE; TArray<FGroupEngageFigure> PostSpots; TArray<FGroupEngageFigure> CurrentSpots; };`
  - `float SkirmishGroupZoneCm(const FGroupEngageQuery& Query);`
  - `int32 SkirmishChooseGroupTarget(const FGroupEngageQuery& Query, TConstArrayView<FGroupEngageEnemy> SeenEnemies, bool& bOutCanStrikeNow);`

- [ ] **Step 1: Write failing pure unit tests in `Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp`**

Test name `SkirmishSandbox.Orders.GroupEngagement.ZonesAndTargets`, asserting:
1. Melee `Defend` (`SightCm=1600`, `RangeCm=0`, `bShoots=false`, `GuardFraction=0.5f`): zone is `800.f`; enemy at 900 cm returns `INDEX_NONE`; enemy at 750 cm from a non-anchor formation spot is chosen.
2. Break-off margin: with `CurrentGroup = 0` and `BreakOffCm = 200.f`, enemy at 950 cm (`<= 800 + 200`) stays chosen; at 1050 cm returns `INDEX_NONE`; with `bContact = true` at 1200 cm, stays chosen.
3. Ranged `Defend` (`bShoots=true`, `RangeCm=2000`, `SightCm=2400`): never chases (`SkirmishGroupZoneCm` returns `RangeCm` measured from `CurrentSpots`, only chooses enemies with `bCanStrikeNow = true`).
4. `Attack` zone is `max(SightCm, RangeCm)`: Marksmen (`SightCm=1600`, `RangeCm=2500`) choose an enemy at 2200 cm; melee (`SightCm=1600`, `RangeCm=0`) chooses at 1500 cm and ignores at 1700 cm.
5. Explicit `LeashCm` (sandbox `Stand`): `LeashCm = 0.f` returns `INDEX_NONE` for melee unless `bContact`; `LeashCm = 800.f` overrides half-sight.
6. Priority order: `PreferredGroup` beats `CurrentGroup`, which beats nearest with `bClearLine`, which beats nearest without `bClearLine`.
7. `bOutCanStrikeNow` is true whenever the chosen enemy has `bCanStrikeNow == true` (including when only a non-anchor Character has a clear shot/contact).

- [ ] **Step 2: Add `GroupEngagement` row to `docs/code-map.md` and verify build fails**

Add `| \`GroupEngagement\` | Pure Group-level engagement zones and target choice for Defend, Attack and Attack-move. |` under `## Orders` in `docs/code-map.md`.
Run: `scripts/ue build`
Expected: FAIL (missing `GroupEngagement.h/.cpp`).

- [ ] **Step 3: Implement `Orders/GroupEngagement.h` and `Orders/GroupEngagement.cpp`**

- Zone rules:
  - `Defend` with `LeashCm.IsSet()`: `*LeashCm`.
  - `Defend` with `bShoots`: `RangeCm` (and requires `bCanStrikeNow` since ranged Defend never leaves its post).
  - `Defend` melee: `SightCm * GuardFraction`.
  - `Attack`: `FMath::Max(SightCm, RangeCm)`.
  - `AttackMove`: `bShoots ? RangeCm : SightCm` measured from `CurrentSpots`.
- Distance between two figure sets = minimum surface-to-surface 2D gap `max(0, Dist2D(A.Spot, B.Spot) - A.RadiusCm - B.RadiusCm)`.
- Current target qualifies if `bContact` OR distance `<= ZoneCm + BreakOffCm` (for ranged `Defend`, still requires `bCanStrikeNow`). Other candidates qualify if `bContact` OR distance `<= ZoneCm` (and `bCanStrikeNow` for ranged `Defend`).
- Select by priority: `PreferredGroup` (if qualifying) > `CurrentGroup` (if qualifying) > lowest distance among qualifying with `bClearLine` > lowest distance among remaining qualifying.

- [ ] **Step 4: Run tests to verify pass**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Orders.GroupEngagement`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Orders/GroupEngagement.h Source/SkirmishSandbox/Orders/GroupEngagement.cpp Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp docs/code-map.md
rtk git commit -m "feat(orders): add pure GroupEngagement zone and target selection"
```

---

### Task 3: Wire Group-Wide Engagement, `Attack` Order, and Computer Opponent

**Files:**
- Modify: `Source/SkirmishSandbox/Characters/SkirmishAttackComponent.h`
- Modify: `Source/SkirmishSandbox/Characters/SkirmishAttackComponent.cpp`
- Modify: `Source/SkirmishSandbox/Characters/SkirmishCharacter.cpp:217-245`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.h`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.cpp`
- Modify: `Source/SkirmishSandbox/Match/SkirmishOpponentComponent.cpp:64-112`
- Modify: `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`
- Modify: `Source/SkirmishSandbox/Orders/Tests/AimOrderTests.cpp`
- Modify: `Source/SkirmishSandbox/Match/Tests/MatchOpponentTests.cpp`

**Interfaces:**
- Consumes: `Orders/GroupEngagement.h` (`SkirmishChooseGroupTarget`), `FArmySightRules` (`GuardZoneFraction`, `EngageBreakOffCm`)
- Produces:
  - `USkirmishAttackComponent::SetGroupTarget(ASkirmishCharacter* Target, bool bGroupCanStrike, bool bMayLeavePost)` — drives approach/facing/stop-when-group-can-strike for a Group-selected target, returning to post when `Target == nullptr`.
  - `UGroupCommandComponent::AttackHere(int32 Group)` — sets `EGroupOrder::Attack` at anchor's current spot and facing.

- [ ] **Step 1: Write failing tests in `Orders/Tests/CommandTests.cpp` and `Match/Tests/MatchOpponentTests.cpp`**

Add tests:
1. `Orders.Command.DefendGuardZoneAndAttackZone`: melee `Defend` ignores seen enemy at `0.75 * SightCm`, engages at `0.4 * SightCm`, holds through `+150 cm` break-off margin, returns when enemy leaves beyond `0.5 * SightCm + 200 cm`; `Attack` engages at `0.85 * SightCm` and returns; Marksmen (`Range > Sight`) on `Attack` engage ally-spotted enemy at `SightCm + 300 cm` (`< RangeCm`).
2. `Orders.Command.GroupEngagesAsOne`: 4-figure Group where only a rear/side formation member is within zone/range of an enemy — the whole Group engages that enemy, formation members do not split onto a second closer enemy, and if a formation member already has a clear shot in Range the anchor stops moving.
3. `Orders.Command.TeamSightAcrossOrders`: enemy behind a wall spotted by an ally within zone is engaged on `Defend`, `Attack`, and `AttackMove`.
4. `Orders.Command.DefenderShotOutOfZoneStays`: defending Group struck by a longer-range enemy outside its zone does not leave its post.
5. `Orders.Command.AttackOrdersEndInAttack`: `AttackMove` arrival and `AttackTarget` kill end in `EGroupOrder::Attack`; `AttackTarget` losing sight switches to `EGroupOrder::AttackMove` toward last-seen position.
6. In `Match/Tests/MatchOpponentTests.cpp`: add assertion that the computer opponent advances to its next route point after its leader's `AttackMove` finishes in `EGroupOrder::Attack`.

- [ ] **Step 2: Run new tests to verify failure**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Orders.Command.DefendGuardZone`
Expected: FAIL.

- [ ] **Step 3: Implement Group-driven targeting across `Characters/`, `Orders/`, and `Match/`**

- `Characters/SkirmishAttackComponent`:
  - Add `SetGroupTarget(ASkirmishCharacter* Target, bool bInGroupCanStrike, bool bInMayLeavePost)` (stores `GroupTarget`, `bGroupCanStrike`, `bMayLeavePost`, `bUseGroupTarget = true`).
  - In `TickAttack(float DeltaSeconds, bool bMayMove)`: when `bUseGroupTarget` is true, skip `FindTarget` and use `GroupTarget` (unless `PriorityTarget` is set, which still overrides). Treat `bCanShoot || bCanHit || bGroupCanStrike` as "in position to strike" so the anchor stops immediately when any Character can strike; if `!Target` and `bFromSpot && bMayMove`, call `ReturnToPost(DeltaSeconds)`.
  - Preserve legacy path (`bUseGroupTarget == false`) only for any standalone test character without a `UGroupCommandComponent`.
- `Characters/SkirmishCharacter.cpp`:
  - Line 230: set `bMayMove = !Mover->IsFormationMember() && !bTrailing && !bMarching && !bFormingUp` for `bFromSpot` (so formation members NEVER break formation to chase independently on `Defend` or `Attack`; only the anchor moves and formation members follow it in formation while turning to aim).
- `Orders/GroupCommandComponent`:
  - In `FGroupState`: track `int32 EngagedEnemyGroup = INDEX_NONE;` and a 10 s unreachable skip map (`TMap<int32, double> UnreachableGroups`, reusing `UnreachableSeconds = 10.0`) so if the anchor sets `HasGivenUp()` on a walled-off enemy Group, the Group pivots to another reachable enemy in its zone instead of stalling.
  - Add `TickGroupEngagement(int32 Group, ASkirmishCharacter& Anchor)` called each `TickOrders` for `Defend` and `Attack` **only when `!Anchor.GetMover()->HasMoveOrder()`** (so a Group marching to a distant `C` post arrives cleanly first), and for `AttackMove` via `HasFight`:
    - Build `FGroupEngageQuery` using `Order.Goal` + `SkirmishFormationOffsets` rotated by `Order.Yaw` for `PostSpots` (or `LeashAt` when set by `Stand`), actual member locations for `CurrentSpots`, and `UArmyRulesSettings::GetRules().Sight`.
    - Gather all seen living hostile `ASkirmishCharacter`s via `TActorIterator<ASkirmishCharacter>` grouped by `GetGroupId()` (so both match enemy rosters and standalone `SpawnEnemy` test actors work identically), skipping enemy Groups currently inside `UnreachableGroups`, and checking `SkirmishGapCm` and `SkirmishShotBlocked` against all member pairs for `bClearLine`, `bCanStrikeNow`, `bContact`.
    - Call `SkirmishChooseGroupTarget`, pick the nearest enemy figure of the chosen enemy Group as `Target`, and call `SetGroupTarget(Target, bCanStrikeNow, bMayLeavePost)` on every member (`bMayLeavePost = (Order.Kind == EGroupOrder::Attack) || (Order.Kind == EGroupOrder::Defend && (!Anchor.GetReach().bShoots || (State.LeashAt.IsSet() && State.LeashCm > 0.f)))`).
  - Update `HasFight` for `AttackMove` to delegate to `SkirmishChooseGroupTarget` (using Team sight across all Group members instead of `FindSeenEnemy`).
  - Update `Issue`: `EGroupOrder::Attack` clears `bHoldFire` just like `AttackMove` and `AttackTarget`.
  - Update `ApplyFire`: `EGroupOrder::Attack` uses `EFireRule::FromSpot` (with Group-driven target and `bMayLeavePost = true`).
  - Update `Apply`: `EGroupOrder::Attack` calls `TakePost(Group)` just like `Defend`.
  - Add `AttackHere(int32 Group)` and call it where `AttackMove` finishes (`TickAttackMove`) and where `AttackTarget` ends (`TickOrders` line 404). When an `AttackTarget` goes unseen (`!Target->IsSeen()`), issue `EGroupOrder::AttackMove` instead of `EGroupOrder::Move`.
- `Match/SkirmishOpponentComponent.cpp`:
  - Lines 72 and 108: treat `Now.Kind == EGroupOrder::Attack || Now.Kind == EGroupOrder::Defend` as a completed `AttackMove`.
- Update existing tests in `Orders/Tests/CommandTests.cpp` and `Orders/Tests/AimOrderTests.cpp` that previously asserted `EGroupOrder::Defend` after `AttackMove`/`AttackTarget` or full-sight `Defend` to assert the new spec behaviour (list each updated test in the commit message).

- [ ] **Step 4: Run tests to verify pass**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Characters/ Source/SkirmishSandbox/Orders/ Source/SkirmishSandbox/Match/SkirmishOpponentComponent.cpp Source/SkirmishSandbox/Match/Tests/MatchOpponentTests.cpp
rtk git commit -m "feat(orders): Group-wide engagement, Attack order and opponent compatibility"
```

---

### Task 4: Controlled Group **In Hand** vs Explicit **Order** Lifecycle

**Files:**
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.h`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.cpp`
- Modify: `Source/SkirmishSandbox/Player/SkirmishSelectionComponent.h`
- Modify: `Source/SkirmishSandbox/Player/SkirmishSelectionComponent.cpp`
- Modify: `Source/SkirmishSandbox/Game/SkirmishController.h`
- Modify: `Source/SkirmishSandbox/Game/SkirmishController.cpp`
- Modify: `Source/SkirmishSandbox/Sandbox/SandboxTestComponent.cpp:175-200`
- Test: `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`
- Test: `Source/SkirmishSandbox/Orders/Tests/OrderPlayTests.cpp`
- Test: `Source/SkirmishSandbox/Player/Tests/SwitchPlayTests.cpp`

**Interfaces:**
- Consumes: `EGroupOrder::Attack`, `ASkirmishCharacter::SetReleased(bool)`
- Produces:
  - `UGroupCommandComponent::IsControlledInHand() const` (`bool`)
  - `UGroupCommandComponent::TakeControlledInHand()` (`void`, stops Controlled group and puts it **in hand** with `bExplicitOrder = false`)
  - `UGroupCommandComponent::NotifyControlledMove(double Now)` (`void`, called on non-zero WASD input: cancels Move/Scout/Follow to **in hand**; pauses Defend/Attack/AttackMove/AttackTarget and schedules re-post at `Now + 0.5`)
  - `UGroupCommandComponent::HasExplicitOrder(int32 Group) const` (`bool`)
  - `static constexpr double RepostDelaySeconds = 0.5;` on `UGroupCommandComponent`

- [ ] **Step 1: Write failing tests in `Orders/Tests/CommandTests.cpp` and `Player/Tests/SwitchPlayTests.cpp`**

Add tests:
1. `Orders.Command.ControlledInHandDoesNotCharge`: melee Controlled group starts **in hand**, walks near an enemy (inside half-sight), stops, and stays put without charging.
2. `Orders.Command.ControlledOrderAndSwitchLifecycle`: issuing `AttackMove` or `Attack` to Controlled group runs it (`IsControlledInHand() == false`, anchor walks); switching away keeps the Order; switching back keeps the Order; switching away from a Group **in hand** puts it on unattended `Defend` and returning restores **in hand**; killing the anchor while carrying out an Order keeps the Order and `bReleased` on the next Character.
3. `Orders.Command.WasdTakeoverRules`:
   - WASD during `Move`, `Scout`, or `Follow` cancels the Order and sets `IsControlledInHand() == true`.
   - WASD during `AttackMove` or `AttackTarget` drops destination/target and holds `Attack`; repeated WASD taps every 0.2 s keep delaying re-post; 0.5 s after the last WASD input, `Attack` resumes with `Order.Goal` updated to the anchor's new location (never returning to old post).
   - WASD during `Defend` similarly re-posts `Defend` at the new spot 0.5 s after the last WASD input.
   - `TakeControlledInHand()` (`X`) cancels `Attack` or `Defend` immediately and puts the Controlled group **in hand**.
   - Jump and Crouch do nothing while `!IsControlledInHand()`.

- [ ] **Step 2: Run new tests to verify failure**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Orders.Command.Controlled`
Expected: FAIL.

- [ ] **Step 3: Implement Controlled group lifecycle in `Orders/`, `Player/`, and `Game/`**

- `Orders/GroupCommandComponent`:
  - Per `FGroupState`: add `bool bExplicitOrder = false;` (set `true` by `Issue` unless `bDefault`, set `false` by `DefendHere` when leaving an **in hand** Group or by `TakeControlledInHand`).
  - Track `bool bControlledInHand = true;` and `TOptional<double> ResumeOrderAt;` (the world time when a WASD-paused `Defend`/`Attack` re-posts).
  - Remove the `Group == Controlled` early-outs in `Issue`, `TickOrders`, `OnReached`, `TakePost`, and `ApplyFire` when `!bControlledInHand` (only when `Group == Controlled && bControlledInHand` is the anchor hand-driven and skipped by AI ticks).
  - Sync `Anchor->SetReleased(!bControlledInHand)` whenever `bControlledInHand`, `Controlled`, or the anchor changes (keep sandbox's `Selection->IsControlReleased()` working unchanged).
  - In `SetControlled(int32 Group)`:
    - On the Group being left (`Left != Controlled`): if `bControlledInHand`, put `Left` on unattended `DefendHere(Left)` with `bExplicitOrder = false` (and let `Selection` upgrade it to `AttackTarget` if it had a seen pick, as today); if `!bControlledInHand`, leave `Left`'s Order untouched!
    - On the newly Controlled `Group`: if `Groups[Group].bExplicitOrder`, set `bControlledInHand = false` and keep its Order running; else set `bControlledInHand = true`, clear facing, and leave it **in hand**.
  - In `Issue(int32 Group, const FGroupOrder& Order)`: allow `Group == Controlled` (when `!bHeld` — Arranging still blocks via `OrderInput` / `Requests`). Set `Groups[Group].bExplicitOrder = true;` and if `Group == Controlled`, set `bControlledInHand = false; ResumeOrderAt.Reset(); Anchor->SetReleased(true);`.
  - Implement `TakeControlledInHand()`: if `Controlled` is valid, clear move/priority/target, set `bControlledInHand = true`, `Groups[Controlled].bExplicitOrder = false`, `ResumeOrderAt.Reset()`, `DefendHere(Controlled)` (only for stored idle state while `bControlledInHand`), `Anchor->SetReleased(false)`.
  - Implement `NotifyControlledMove(double Now)`: if `Controlled` is valid and `!bControlledInHand`:
    - If `Order.Kind` is `Move`, `Scout`, or `Follow`: call `TakeControlledInHand()`.
    - Else (`Defend`, `Attack`, `AttackMove`, `AttackTarget`): convert `AttackMove`/`AttackTarget` to `Attack` (keeping `Defend` as `Defend`), set `Order.Goal = Anchor->GetActorLocation()`, clear move order/target, set `bControlledInHand = true` (temporarily hand-driven), `Groups[Controlled].bExplicitOrder = true`, `ResumeOrderAt = Now + RepostDelaySeconds`, `Anchor->SetReleased(false)`.
    - If already `bControlledInHand && ResumeOrderAt.IsSet()`: push `*ResumeOrderAt = Now + RepostDelaySeconds`.
  - In `TickOrders`: if `ResumeOrderAt.IsSet() && Now >= *ResumeOrderAt`, clear `ResumeOrderAt`, update `Order.Goal = Anchor->GetActorLocation()` and `Order.Yaw = Anchor->GetActorRotation().Yaw`, set `bControlledInHand = false`, `Anchor->SetReleased(true)`, and `Apply(Controlled)`.
- `Player/SkirmishSelectionComponent.cpp`:
  - In `PossessSlot`: check `WasHandDriven = Match().GetCommands()->IsControlledInHand()` before calling `SetControlled(GetActiveGroup())`; only convert `Pick` into `AttackTarget` on `Left` when `WasHandDriven` was true.
- `Game/SkirmishController.cpp`:
  - In `MoveForward(float Value)` and `MoveRight(float Value)`: when `FMath::Abs(Value) > 0.15f` (ignores gamepad thumbstick drift while triggering immediately on WASD) and playing (not wheel/menu/arranging/sandbox-released), call `Match->GetSideCommands(Match->GetLocalSide())->NotifyControlledMove(GetWorld()->GetTimeSeconds())` BEFORE checking `GetPawn()` (so a Guest whose pawn was unpossessed by the Host still triggers take-over!) and before `Pawn->AddMovementInput(...)`.
  - In `StartJump` and `StartCrouch`: also check `Match->GetCommands()->IsControlledInHand()`.
- `Sandbox/SandboxTestComponent.cpp`:
  - In `ToggleSandboxControl()`: call `OrderInput().DropAll()` (Task 5) and when taking back control (`!Selection().bReleased`), call `Match().GetCommands()->TakeControlledInHand()` after `SetControlled(0)` so Unit Sandbox `Tab` always returns the unit to manual control.

- [ ] **Step 4: Run tests to verify pass**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Orders/ Source/SkirmishSandbox/Player/ Source/SkirmishSandbox/Game/SkirmishController.*
rtk git commit -m "feat(orders): Controlled group in-hand vs explicit Order and WASD takeover"
```

---

### Task 5: Armed `E`/`C`/`V` + Left-Click Placement, Double-Press, and Controlled-Group Fallback

**Files:**
- Modify: `Source/SkirmishSandbox/Player/SkirmishOrderInputComponent.h`
- Modify: `Source/SkirmishSandbox/Player/SkirmishOrderInputComponent.cpp`
- Modify: `Source/SkirmishSandbox/Game/SkirmishController.cpp:85-185, 340-365`
- Modify: `Source/SkirmishSandbox/Player/SkirmishSelectionComponent.cpp` (disarm on control switch, keep armed on recipient change)
- Modify: `Source/SkirmishSandbox/Player/SkirmishFlowComponent.cpp` (disarm on `OpenMatchMenu`)
- Test: `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`
- Test: `Source/SkirmishSandbox/Orders/Tests/AimOrderTests.cpp`
- Test: `Source/SkirmishSandbox/Player/Tests/ArrangeTests.cpp`
- Test: `Source/SkirmishSandbox/Player/Tests/GamepadTests.cpp`
- Test: `Source/SkirmishSandbox/UI/Tests/MenuTests.cpp`

**Interfaces:**
- Consumes: `UGroupCommandComponent::TakeControlledInHand()`, `EGroupOrder::Attack`
- Produces (on `USkirmishOrderInputComponent`):
  - `void ArmOrder(EOrderVerb Verb)` — arms `AttackMove` (`E`), `Defend` (`C`), or `Scout` (`V`); pressing the same verb again issues `Attack` here (`E`), `Defend` here (`C`), or disarms (`V`); pressing another verb switches armed verb.
  - `void Disarm()` — clears `ArmedVerb` without cancelling unrelated state.
  - `TOptional<EOrderVerb> GetArmedVerb() const`
  - `TArray<int32> EffectiveRecipients() const` — returns `Selection().GetRecipients()`, or `{ Selection().GetActiveGroup() }` during a match when Recipients is empty (empty during Arranging!).
  - `bool IsArmed() const { return ArmedVerb.IsSet(); }`

- [ ] **Step 1: Write failing tests in `Orders/Tests/CommandTests.cpp` and `Player/Tests/ArrangeTests.cpp`**

Add tests:
1. `Orders.Command.ArmedOrderFlow`:
   - Press `E` (`ArmOrder(AttackMove)`) -> `IsArmed()`, Left-click ground + drag + release -> `AttackMove` with facing, disarms.
   - Press `E`, Left-click visible enemy -> `AttackTarget` on that enemy, disarms.
   - Press `E` twice -> `EGroupOrder::Attack` at each Group's spot, disarms.
   - Press `C` twice -> `EGroupOrder::Defend` at each Group's spot, disarms.
   - Press `V` twice -> disarms with no order change.
   - Press `E` then `C` -> switches armed verb to `Defend`.
   - Press `E` then Right-click (or `Esc`) -> disarms and issues NO Smart order and does NOT open menu.
   - Press `E`, toggle Tactical view (`Q`) -> stays armed!
   - Press `E`, tap `2` -> stays armed and switches Recipients to Group 2; double-tap `2` -> switches control and disarms.
   - Refused placement while armed stays armed so player can click a valid spot.
2. `Orders.Command.ControlledGroupFallback`:
   - With empty Recipients during a match: `E` twice puts Controlled group (and Commander) on `Attack`; `C` + Left-click sets `Defend` there; Right-click ground sets `Move`; Right-click enemy sets `AttackTarget`; Right-click friendly sets `Follow`; `F` follows Commander on Group 2 and is refused with notice on Commander; `X` calls `TakeControlledInHand()`.
   - With empty Recipients, **Order preview** (`GetPreview()`) is `nullptr` while unarmed and non-null while armed or dragging Right-click.
   - With non-empty Recipients, orders affect ONLY Recipients, not the Controlled group.
3. In `Player/Tests/ArrangeTests.cpp`: with empty Recipients during Arranging, `ArmOrder`, Right-click, `X`, and `F` do not issue any Order to the Commander; with Recipients selected, armed `E` + Left-click places a first Order instead of dragging a Group.

- [ ] **Step 2: Run new tests to verify failure**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Orders.Command.ArmedOrderFlow`
Expected: FAIL.

- [ ] **Step 3: Implement armed flow and Controlled-group fallback**

- `Player/SkirmishOrderInputComponent`:
  - Add `TOptional<EOrderVerb> ArmedVerb;` and `EffectiveRecipients()` (returns Recipients if non-empty; else `{ Selection().GetActiveGroup() }` only when `!Flow().IsArranging()` and the active anchor exists).
  - Update `OrderMoveTo`, `OrderFollow`, `OrderPriorityAttack`, `OrderContext`, `StopSelected`, `FollowCommander`, `GatherPlacement`, `DescribeOrder`, `OrderPrompt` to use `EffectiveRecipients()` (with `StopSelected` calling `TakeControlledInHand()` when acting on the Controlled group with no Recipients, and `OrderContext` using `EffectiveRecipients()` instead of the old `PickEnemy` fallback on Right-click).
  - Implement `ArmOrder(EOrderVerb Verb)`:
    - Ignore if `bOrdering` is currently active (do not fire double-press mid-drag).
    - Refuse with `NotifySelectFirst()` if `EffectiveRecipients().Num() == 0` (e.g., Arranging with no Recipients).
    - Drop any in-progress selection box.
    - If `ArmedVerb == Verb`:
      - `AttackMove`: issue `EGroupOrder::Attack` at each Group's current spot & facing (`ClearRecipients()` if Recipients was non-empty), then `Disarm()`.
      - `Defend`: issue `EGroupOrder::Defend` at each Group's current spot & facing (`ClearRecipients()` if Recipients was non-empty), then `Disarm()`.
      - `Scout`: `Disarm()`.
      - Return.
    - Otherwise set `ArmedVerb = Verb;` and `UpdateOrderPreview()`.
  - Update `IsPlace(ESkirmishAim Kind, EOrderVerb Verb)`: return `false` when `Verb == EOrderVerb::AttackMove && Kind == ESkirmishAim::Enemy` (so `E` + Left-click on an enemy holds and commits `AttackTarget` on release through the same `BeginOrder`/`EndOrder` path as Right-click, allowing `Esc`/Right-click cancel mid-hold!).
  - Update `SelectPressed()` / `SelectReleased()`:
    - When `IsArmed()`: ignore normal selection/box/PickEnemy/Arrange-drag; on press, resolve aim under cursor (tactical/arranging) or crosshair (action) and call `BeginOrder(Aim, *ArmedVerb)` with `HeldOrderKey = EKeys::LeftMouseButton`.
    - On release when `HeldOrderKey == EKeys::LeftMouseButton`: finish `ReleaseOrder(EKeys::LeftMouseButton)`, and `Disarm()` only if `EndOrder()` succeeded (refused spot stays armed!).
  - Update `PressOrder(FKey Key, EOrderVerb Verb)`:
    - If `Key == EKeys::RightMouseButton && IsArmed()`: `Disarm(); return;` (cancels without Smart order or Arrange turn!).
    - Keep press-drag-release unchanged for Right-click (when unarmed) and gamepad buttons (`Gamepad_FaceButton_Left`, `Gamepad_DPad_Up`, `Gamepad_RightTrigger`).
  - Update `UpdateOrderPreview()`:
    - When `Selection().GetRecipients().Num() == 0` (acting on Controlled group), show preview ONLY when `IsArmed() || IsPlacing()`; otherwise set `bHasPreview = false` and return.
    - When `IsArmed() && !bOrdering`, show preview for `*ArmedVerb` under pointer/crosshair (and `OrderPrompt` describes the armed verb + `"Click to place; press again for here"` / `"Click to place"`).
  - Keep `DropGestures()` dropping `bSelecting` and `bOrdering` WITHOUT disarming `ArmedVerb` (so `View->OnTacticalChanged` keeps `E`/`C`/`V` armed!). Add `DropAll()` (`DropGestures(); Disarm();`) for switching control, opening match menu, opening gamepad wheel, `CancelPressed`, and `SetSquad`.
- `Game/SkirmishController.cpp`:
  - Bind `E`, `C`, `V` `IE_Pressed` to `OrderInput->ArmOrder(...)` (removing `E`/`C`/`V` from the `Placed[]` press+release array, leaving Right-click and gamepad buttons in `Placed[]`).
  - In `CancelPressed()`: check `OrderInput->IsGesturing() || OrderInput->IsArmed() || View->IsMiddleDown()` -> call `OrderInput->DropAll(); View->DropMiddle(); return;`.
  - Wire `Gamepad->OnWheelOpened` and `Flow->OpenMatchMenu` and `Selection->SelectGroup` to `OrderInput->DropAll()`.
- Update affected existing tests in `Orders/Tests/CommandTests.cpp`, `Orders/Tests/OrderPlayTests.cpp`, `Player/Tests/GamepadTests.cpp`, and `UI/Tests/MenuTests.cpp` for the new `ArmOrder` and Controlled-group fallback behaviour.

- [ ] **Step 4: Run tests to verify pass**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Player/ Source/SkirmishSandbox/Game/SkirmishController.cpp Source/SkirmishSandbox/Orders/Tests/ Source/SkirmishSandbox/UI/Tests/MenuTests.cpp
rtk git commit -m "feat(input): arm-then-click E/C/V, double-press stance and Controlled-group orders"
```

---

### Task 6: Two-Player (Host / Guest) Support for Controlled-Group Orders & Take-Over

**Files:**
- Modify: `Source/SkirmishSandbox/Combat/SkirmishRequest.h:8-27`
- Modify: `Source/SkirmishSandbox/Match/SkirmishRequests.cpp:21-85`
- Modify: `Source/SkirmishSandbox/Match/SkirmishSideView.h:47-59`
- Modify: `Source/SkirmishSandbox/Match/SkirmishSideView.cpp:69-121`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.h` / `.cpp` (guest `Send` for `TakeControlledInHand` and `NotifyControlledMove`, `Mirror` taking `bInHand`)
- Modify: `Source/SkirmishSandbox/Player/SkirmishLinkComponent.h` / `.cpp`
- Modify: `Source/SkirmishSandbox/Game/SkirmishLaunchOptions.cpp:320-327` (`-SandboxNetAuto` skips `Commands.GetControlled()`)
- Modify: `Source/SkirmishSandbox/Match/Tests/MatchRequestTests.cpp`
- Modify: `Source/SkirmishSandbox/Match/Tests/MatchSideViewTests.cpp`
- Modify: `Source/SkirmishSandbox/Player/Tests/LinkTests.cpp`

**Interfaces:**
- Consumes: `UGroupCommandComponent::IsControlledInHand()`, `TakeControlledInHand()`, `NotifyControlledMove(double)`
- Produces:
  - `ESkirmishRequest::TakeHand` and `ESkirmishRequest::MoveInput` in `Combat/SkirmishRequest.h`
  - `FSkirmishSideView::bControlledInHand` (`bool`, default `true`)
  - `UGroupCommandComponent::Mirror(TConstArrayView<FGroupOrder> Orders, int32 InControlled, bool bInHand = true)`

- [ ] **Step 1: Write failing tests in `Match/Tests/MatchRequestTests.cpp`, `Match/Tests/MatchSideViewTests.cpp`, and `Player/Tests/LinkTests.cpp`**

Add tests:
1. `MatchRequestTests`:
   - `EGroupOrder::Attack` is accepted (and requires a map like `Defend`); order value `7` is refused.
   - Ordering the Controlled group is **accepted** when `bArranging == false` and **refused** when `bArranging == true`.
   - `ESkirmishRequest::TakeHand` on Controlled group puts it **in hand**; refused for wrong side, wiped Group, or during Arranging.
   - `ESkirmishRequest::MoveInput` interrupts Controlled group's Move/Scout/Follow to **in hand**, and pauses Defend/Attack for 0.5 s re-post.
2. `MatchSideViewTests`: round-trip `bControlledInHand` (`false` when under an Order, `true` when in hand) through `SkirmishExportSide` / `SkirmishApplySide`.
3. `LinkTests`: Guest issues an Order to its Controlled group -> Host applies Order and unpossesses Guest's Anchor (so Host AI drives it cleanly without fighting client prediction); Guest sends `TakeHand` or `MoveInput` -> Host restores possession of the Anchor.

- [ ] **Step 2: Run new tests to verify failure**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Match.Request`
Expected: FAIL.

- [ ] **Step 3: Implement Host/Guest request handling, mirroring, and possession hand-off**

- `Combat/SkirmishRequest.h`: extend `ESkirmishRequest` to `{ Order, HoldFire, Pick, Place, TakeHand, MoveInput }`.
- `Match/SkirmishRequests.cpp`:
  - Update upper bound in `ApplyOrder` to `Request.Order > static_cast<uint8>(EGroupOrder::Attack)`.
  - In `ApplyOrder`: refuse if `bArranging && Request.Group == Match.GetSideCommands(Side)->GetControlled()`.
  - Handle `TakeHand` (`!bArranging && Request.Group == Commands->GetControlled()` -> `Commands->TakeControlledInHand()`) and `MoveInput` (`!bArranging && Request.Group == Commands->GetControlled()` -> `Commands->NotifyControlledMove(Now)`).
- `Match/SkirmishSideView.h/.cpp`: add `UPROPERTY() bool bControlledInHand = true;` to `FSkirmishSideView`, export `Commands.IsControlledInHand()`, pass into `Commands.Mirror(Orders, View.Controlled, View.bControlledInHand)`.
- `Orders/GroupCommandComponent.cpp`:
  - When `Send` is set (Guest): `TakeControlledInHand()` sends `ESkirmishRequest::TakeHand`; `NotifyControlledMove()` sends `ESkirmishRequest::MoveInput` (throttled to at most once every 0.15 s while `ResumeOrderAt` is active so WASD doesn't flood reliable RPCs, and immediately on the first frame of takeover!).
- `Player/SkirmishLinkComponent.cpp`:
  - In `TickComponent` / `Lead(int32 Group)` on the Host for the Guest:
    - When `Commands.IsControlledInHand()` is `false` (Guest's Controlled group is carrying out an Order): if `PC().GetPawn() == Anchor`, call `PC().UnPossess()` so `UCharacterMovementComponent` runs as server-authoritative `SimulatedProxy` on the Guest without fighting client prediction.
    - When `Commands.IsControlledInHand()` is `true`: if `PC().GetPawn() != Anchor`, call `PC().Possess(Anchor)`.
  - On the Guest (`SkirmishSelectionComponent` / `SkirmishLinkComponent::Follow`): keep `PC().SetViewTarget(Squad[ActiveSlot])` locked on the Controlled anchor whenever unpossessed by the Host.
- `Game/SkirmishLaunchOptions.cpp`:
  - In `PlayFighting` (`-SandboxNetAuto`): skip `Group == Commands.GetControlled()` in the periodic `AttackMove` loop (line 322) so `-SandboxNetAuto`'s manual back-and-forth walk of the Guest's Controlled figure isn't overridden by `AttackMove`.
- Record the Host unpossess/re-possess trade-off (and 1-RTT WASD take-over latency) in `docs/decisions.md` in Task 7.

- [ ] **Step 4: Run tests to verify pass**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/Combat/SkirmishRequest.h Source/SkirmishSandbox/Match/ Source/SkirmishSandbox/Orders/GroupCommandComponent.* Source/SkirmishSandbox/Player/SkirmishLinkComponent.* Source/SkirmishSandbox/Player/Tests/LinkTests.cpp
rtk git commit -m "feat(net): support Controlled-group orders and takeover in two-player matches"
```

---

### Task 7: HUD, Order Bar, Command Lines, Key Hints, Docs & Full Verification

**Files:**
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.h`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.cpp`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudWidgets.cpp`
- Modify: `Source/SkirmishSandbox/Player/SkirmishGamepadComponent.cpp:123-155`
- Modify: `Source/SkirmishSandbox/UI/Tests/HudStateTests.cpp`
- Modify: `Source/SkirmishSandbox/UI/Tests/HudTests.cpp`
- Modify: `docs/game-design.md`, `docs/game-rules.md`, `docs/architecture.md`, `docs/decisions.md`, `docs/current-state.md`

**Interfaces:**
- Consumes: `UGroupCommandComponent::IsControlledInHand()`, `USkirmishOrderInputComponent::GetArmedVerb()`, `EGroupOrder::Attack`
- Produces:
  - `FSkirmishOrderView::bArmed` (`bool`, lights up armed `E`/`C`/`V` button on the order bar)
  - `OrderIconName(EGroupOrder::Attack)` -> `TEXT("T_Order_Attack")`
  - `ActivityText` returns `TEXT("Attack")` for `EGroupOrder::Attack` and `TEXT("In hand")` when `Group.bInHand && Group.Activity == ESkirmishActivity::Order`.

- [ ] **Step 1: Write failing tests in `UI/Tests/HudStateTests.cpp` and `UI/Tests/HudTests.cpp`**

Add / update assertions:
1. During a match with empty **Recipients**, `State.bOrdersShown == true`; when Controlled group is **in hand**, none of `Order_Defend..Order_Stop` has `bCurrent == true`; when controlling Commander, `State.Orders[Order_Follow].bAvailable == false`.
2. When Controlled group is given `EGroupOrder::Attack`, `State.Orders[Order_AttackMove].bCurrent == true` and `ActivityText` is `"Attack"`.
3. When `E` is armed (`ArmOrder(EOrderVerb::AttackMove)`), `State.Orders[Order_AttackMove].bArmed == true`.
4. When Controlled group has a destination Order (`AttackMove` or `Move`), its `FSkirmishGroupView::Destination` and `Route` are populated (drawing its **Command line** and marker).
5. During Arranging with empty **Recipients**, `State.bOrdersShown == false`.

- [ ] **Step 2: Run HUD tests to verify failure**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.UI.`
Expected: FAIL.

- [ ] **Step 3: Implement HUD, key hints, and docs updates**

- `UI/SkirmishHudState.h`: add `bool bArmed = false;` to `FSkirmishOrderView`, and `bool bInHand = false;` to `FSkirmishGroupView`.
- `UI/SkirmishHudState.cpp`:
  - `OrderIconName`: include `EGroupOrder::Attack` -> `TEXT("T_Order_Attack")`.
  - `ActivityText`: add `TEXT("Attack")` at index 6 in `Orders[]`; when `Group.bInHand && Group.Activity == ESkirmishActivity::Order`, return `TEXT("In hand")`.
  - `DestinationOf`: handle `EGroupOrder::Attack` like `Defend` (show destination only while walking to post).
  - `BuildHudState`:
    - Set `View.bInHand = (Group == Selection.GetActiveGroup()) && Commands.IsControlledInHand() && !Selection.IsControlReleased();`.
    - Compute `bHasTargets = OrderInput.EffectiveRecipients().Num() > 0;` -> `State.bOrdersShown = bHasTargets;`.
    - Set `bAvailable = bHasTargets` for order buttons, except:
      - `Order_Follow` is `false` when `EffectiveRecipients` is only the Commander (`Selection.GetCommanderGroup()`).
      - `Order_Stop` (`X`) is `false` when acting on the Controlled group while it is already **in hand** with no paused Defend/Attack order (becomes `true` whenever carrying out or pausing an Order, or when Recipients are selected).
    - Light `bCurrent` when all `EffectiveRecipients` share the same explicit Order (including while Defend/Attack is paused during WASD steering; none lit when Controlled group is **in hand** with no explicit Order); map `EGroupOrder::Attack` to `Order_AttackMove`.
    - Set `bArmed = true` on `Order_AttackMove` / `Order_Defend` / `Order_Scout` matching `OrderInput.GetArmedVerb()`.
- `UI/SkirmishHudWidgets.cpp`:
  - In `USkirmishOrderWidget::Show`: highlight frame when `View.bCurrent || View.bArmed`.
- `Player/SkirmishGamepadComponent.cpp`:
  - Update `ControlHints` copy to reflect `E attack (click to place, EE here)   C defend (CC here)   V scout   X stop / in hand`.
- Update existing assertions in `UI/Tests/HudStateTests.cpp` and `UI/Tests/HudTests.cpp`.
- Update project wiki docs (`docs/game-design.md`, `docs/game-rules.md`, `docs/architecture.md`, `docs/decisions.md`, `docs/current-state.md`).

- [ ] **Step 4: Run full verification suite**

Run in sequence (editor closed):
1. `scripts/ue test` — Expected: all tests PASS (including code-map and boundary checks).
2. Unity-group build check:
   ```sh
   ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
   "$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex -DisableAdaptiveUnity
   ```
   Expected: exit 0, no compile/link errors.
3. `scripts/ue net 240` — Expected: PASS (host/guest matches complete cleanly with no stutter or unauthorized orders).
4. Record exact commands and outcomes in `docs/current-state.md`.

- [ ] **Step 5: Commit**

```bash
rtk git add Source/SkirmishSandbox/UI/ Source/SkirmishSandbox/Player/SkirmishGamepadComponent.cpp docs/
rtk git commit -m "feat(ui): update order bar, armed state, hints and docs for Group engagement"
```
