# Bannerlord-Style Order Menu Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the fight order input and order bar with a Bannerlord-style seven-order menu (`T` Move, `E` Attack-move, `V` Scout, `C` Charge, `X` Stop, `F` Follow, `H` Hold fire), add a true `Charge` order, remove enemy-marking without sending (`PickEnemy`), and put selection-clearing behind a single hook.

**Architecture:** Five vertical slices following the existing area layering (`Combat` -> `Orders` -> `Match` -> `Player` -> `UI` -> `Game`). First remove the unused `PickEnemy` / `Battle::Pick` path cleanly across layers; next add `EGroupOrder::Charge` using `EFireRule::Seek` with unlimited Group-level engagement so charging Groups never take or return to a post; next update `SkirmishOrderInputComponent`, `SkirmishSelectionComponent::OnOrderIssued`, and `SkirmishController` for same-key/left-click placement and at-once `Charge`; then update `SkirmishHudState`, `SkirmishHudWidgets`, `WBP_Hud`/`WBP_OrderButton`, and key guides for the seven buttons and three-state title line; finally run full verification and update docs.

**Tech Stack:** Unreal Engine 5.9, C++, UMG (`SkirmishSandboxUIGen` + `scripts/create_hud_assets.py`), Unreal Automation Tests via `scripts/ue`.

**Spec:** `docs/superpowers/specs/2026-12-30-order-menu-design.md`

## Global Constraints

- Follow area include layering (`Combat` < `Orders` < `Match` < `Player` < `Sandbox` < `UI` < `Game`); `scripts/lib/boundary_baseline.txt` stays empty.
- No new source files are required; if any are added, update `docs/code-map.md`.
- Every test lives in `<Area>/Tests/` named `SkirmishSandbox.<Area>.*`.
- Run `scripts/ue build && scripts/ue test --changed` after each task; run the `-DisableAdaptiveUnity` build, and `scripts/ue net 240` in Task 5.
- Work on `feature/order-menu` in `worktrees/order-menu` and merge into `dev` only after the owner approves (see `AGENTS.md`, Git).
- Exact order bar titles from the spec:
  - Controlled (nothing selected): `ORDERS FOR: YOUR GROUP (<name>)`
  - Selected (one Group): `ORDERS FOR: <number> <name>`; several: `ORDERS FOR: <labels>`; all selectable (when > 1 selectable): `ORDERS FOR: ALL GROUPS`
  - Waiting (`T`/`E`/`V` armed): `<ORDER> <who>:  <letter> or left click = place   hold = turn   right click = cancel`
- Follow `docs/menu-style.md` (`SkirmishMenuStyle` palette and `F_AlegreyaSC`).
- `GroupCommandComponent.cpp` (728 lines) and `SkirmishOrderInputComponent.cpp` (720 lines) are over the 600-line guideline; note them in the final report without splitting them solely for line count.

## Review Focus

1. **Holding fire during a Charge:** pressing `H` on a charging Group stops it where it stands (neither chasing nor returning to an old post); toggling `H` off resumes charging the nearest seen enemy. (Pinned in Task 2)
2. **No phantom destination at `(0, 0, 0)` for Charge:** `DestinationOf` returns unset for `EGroupOrder::Charge` (no world marker or route to the map origin), and `GatherPlacement` during Arranging keeps a charging Group's occupied footprint where it stands rather than offsetting to `Order.Goal`. (Pinned in Tasks 2 and 3)
3. **Invalid aim or mid-hold cancel on same-letter placement (`T`/`E`/`V`):** pressing the armed letter a second time on sky/wall (`ESkirmishAim::None`) does not start a stuck gesture and keeps the order waiting; cancelling a held second press with right click or `Esc` followed by releasing the key issues nothing. (Pinned in Task 3)
4. **At-once orders (`C`/`X`/`F`/`H`) with a waiting verb on the Controlled group:** puts away the waiting verb even though Recipients was already empty (including when `F` is refused for the Commander or `X` when already in hand), while pressing an at-once order mid-drag (`bOrdering == true`) is ignored. (Pinned in Task 3)
5. **Single selectable Group vs `ALL GROUPS`, and hidden title bar:** with only one selectable Group beside the Commander, selecting it titles `ORDERS FOR: 1 <name>` rather than `ALL GROUPS`; when `bOrdersShown` is false with `HoldFire` lit, `OrderTitleBar` stays collapsed while `HoldFireOrder` alone shows. (Pinned in Task 4)

---

### Task 1: Remove enemy-marking (`PickEnemy` and `Battle::Pick`)

**Files:**
- Modify: `Source/SkirmishSandbox/Combat/SkirmishRequest.h:9-28`
- Modify: `Source/SkirmishSandbox/Combat/SkirmishBattleComponent.h:66-85`
- Modify: `Source/SkirmishSandbox/Combat/SkirmishBattleComponent.cpp:128-150,248-252`
- Modify: `Source/SkirmishSandbox/Orders/GroupEngagement.h:31-34`
- Modify: `Source/SkirmishSandbox/Orders/GroupEngagement.cpp:51-53`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.h:45-49`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.cpp:651-653`
- Modify: `Source/SkirmishSandbox/Match/SkirmishMatchComponent.cpp:31-41`
- Modify: `Source/SkirmishSandbox/Match/SkirmishRequests.cpp:62-73,90-97`
- Modify: `Source/SkirmishSandbox/Match/SkirmishSideView.h:26-29`
- Modify: `Source/SkirmishSandbox/Match/SkirmishSideView.cpp:53-55,118-120`
- Modify: `Source/SkirmishSandbox/Player/SkirmishLinkComponent.cpp:220-222`
- Modify: `Source/SkirmishSandbox/Player/SkirmishSelectionComponent.cpp:125-145`
- Modify: `Source/SkirmishSandbox/Player/SkirmishOrderInputComponent.h:48-50`
- Modify: `Source/SkirmishSandbox/Player/SkirmishOrderInputComponent.cpp:251-259,372-380,414-420`
- Test: `Source/SkirmishSandbox/Combat/Tests/SkirmishBattleTests.cpp`, `Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp`, `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`, `Source/SkirmishSandbox/Sight/Tests/SkirmishSightPlayTests.cpp`, `Source/SkirmishSandbox/Sandbox/Tests/UnitFightTests.cpp`, `Source/SkirmishSandbox/Match/Tests/MatchSideViewTests.cpp`, `Source/SkirmishSandbox/Match/Tests/MatchRequestTests.cpp`, `Source/SkirmishSandbox/Match/Tests/MatchSidesTests.cpp`, `Source/SkirmishSandbox/Player/Tests/SwitchPlayTests.cpp`

**Interfaces:**
- Produces:
  - `USkirmishBattleComponent::Mirror(int32 Side, int32 Group, const FSkirmishBattleRecord& Record)` (no `Pick` parameter; `Pick`, `GetPick`, and `Send` removed; `FSkirmishEngagement::Picked` kept because `AttackTarget` / `Follow` bodyguards still feed it via `SoughtGroup`)
  - `ESkirmishRequest` without `Pick`; `FSkirmishRequest` without `EnemyGroup`; `FSkirmishOwnGroup` without `Pick`
  - `FGroupEngageQuery` without `PreferredGroup`; `UGroupCommandComponent` without `PreferredEnemy`
  - `USkirmishOrderInputComponent` without `PickEnemy`

- [ ] **Step 1: Update and add failing tests for no left-click enemy-marking**

In `Source/SkirmishSandbox/Combat/Tests/SkirmishBattleTests.cpp`:
- Update `FBattlePickTest` (`PickedEnemyWhenInReach` -> ordered `AttackTarget` still prioritizes the ordered enemy Group over a nearer one, and strikes others while it is out of reach).
- Update `FBattleLeftPickTest`: switching away from a Group in hand leaves it on unattended `EGroupOrder::Defend`, never `AttackTarget`.
- Update `FBattleClickTest`: left-clicking a seen enemy with nothing waiting in action view does nothing (`IsControlledInHand()` stays true and `GetOrder(0).Kind == EGroupOrder::Defend`); left-clicking an enemy in tactical view with Recipients selected does nothing and keeps Recipients intact; right-click and `Gamepad_RightTrigger` still issue `AttackTarget`.

In `Source/SkirmishSandbox/Player/Tests/SwitchPlayTests.cpp`:
- Update the switch test at lines 174-205: leaving a Group in hand puts it on unattended `Defend` (not `AttackTarget`), while an explicit `Defend` and a WASD-paused `Defend` stay intact across switching.

In `Source/SkirmishSandbox/Match/Tests/MatchSidesTests.cpp`:
- Remove `FSidesPickTest`. Update `FSidesClickTest` to issue `AttackTarget` via `OrderContext` from side 1 and verify side 1 strikes target Group 2.

In `Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp`, `Orders/Tests/CommandTests.cpp:1688-1703`, `Sight/Tests/SkirmishSightPlayTests.cpp` (`FSightCannotPickTest` keeps `ResolveAim` and `OrderContext`; remove `FSightPickKeptTest` and `FSightPickSwitchTest`), `Sandbox/Tests/UnitFightTests.cpp:395` (assert `OrderContext` against the hidden enemy returns `false` instead of `PickEnemy`), `Match/Tests/MatchSideViewTests.cpp`, `Match/Tests/MatchRequestTests.cpp`:
- Remove assertions calling the deleted `Pick` / `PickEnemy` / `ESkirmishRequest::Pick` APIs.

- [ ] **Step 2: Run build/test to verify failure against old code**

Run: `scripts/ue build && scripts/ue test SkirmishSandbox.Combat.Battle.ClickingAnEnemyPicksIt`
Expected: FAIL on the left-click-does-nothing assertion (or compile failure once signatures change).

- [ ] **Step 3: Remove `PickEnemy` and `Battle::Pick` across the layers**

1. `Combat/SkirmishRequest.h`: remove `Pick` from `ESkirmishRequest` and `EnemyGroup` from `FSkirmishRequest`.
2. `Combat/SkirmishBattleComponent.{h,cpp}`: remove `Pick`, `GetPick`, `Send`, `FGroupFight::Pick`; change `Mirror` to `void Mirror(int32 Side, int32 Group, const FSkirmishBattleRecord& Record)`; set `Fight.Engagement.Picked = SoughtGroup;` in `ResolveStep`.
3. `Orders/GroupEngagement.{h,cpp}`: remove `FGroupEngageQuery::PreferredGroup`; rank in `SkirmishChooseGroupTarget` becomes `Enemy.Group == Query.CurrentGroup ? 0 : Enemy.bClearLine ? 1 : 2`.
4. `Orders/GroupCommandComponent.{h,cpp}`: remove `PreferredEnemy` and its assignment to `Query.PreferredGroup`.
5. `Match/SkirmishMatchComponent.cpp`: remove the `SideCommands[Side]->PreferredEnemy = ...` loop in `Setup`.
6. `Match/SkirmishRequests.cpp`: remove `ApplyPick` and `case ESkirmishRequest::Pick:`.
7. `Match/SkirmishSideView.{h,cpp}`: remove `FSkirmishOwnGroup::Pick`, `Out.Pick`, and pass only `Record` to `Battle->Mirror`.
8. `Player/SkirmishLinkComponent.cpp`: remove `Match().GetBattle()->Send = Ask;`.
9. `Player/SkirmishSelectionComponent.cpp`: remove the `Battle->GetPick` / `AttackTarget` block in `PossessSlot` (lines 129-144).
10. `Player/SkirmishOrderInputComponent.{h,cpp}`: remove `PickEnemy`. In `SelectPressed()`, return immediately when `!View().IsTacticalView()` (action view, not armed). In `FinishSelection()`, if `Aim.Kind == ESkirmishAim::Enemy`, return without calling `ClickRecipient` (so tactical click on an enemy does nothing and does not clear Recipients).

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 5: Commit**

```bash
rtk git add -A && rtk git commit -m "refactor(orders,combat): remove left-click PickEnemy and Battle::Pick"
```

---

### Task 2: Add the `Charge` order and replicate it

**Files:**
- Modify: `Source/SkirmishSandbox/Orders/GroupOrders.h:8-18`
- Modify: `Source/SkirmishSandbox/Orders/GroupEngagement.h:25`
- Modify: `Source/SkirmishSandbox/Orders/GroupEngagement.cpp:20-61`
- Modify: `Source/SkirmishSandbox/Orders/GroupTargeting.cpp:58-74`
- Modify: `Source/SkirmishSandbox/Orders/GroupCommandComponent.cpp:27-39,199-201,271-289,380-420,510-560,645-668`
- Modify: `Source/SkirmishSandbox/Match/SkirmishRequests.cpp:21-38`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.cpp:46-93`
- Test: `Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp`, `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`, `Source/SkirmishSandbox/Match/Tests/MatchRequestTests.cpp`, `Source/SkirmishSandbox/Match/Tests/MatchSideViewTests.cpp`, `Source/SkirmishSandbox/Player/Tests/LinkTests.cpp`

**Interfaces:**
- Consumes: Task 1's cleaned `FGroupEngageQuery` and `SkirmishRequests`
- Produces:
  - `EGroupOrder::Charge` (last entry in `EGroupOrder`)
  - `GroupOrderName(EGroupOrder::Charge)` -> `TEXT("CHARGE")`
  - `UGroupCommandComponent::Issue(Group, Order)` accepting `EGroupOrder::Charge` (clears `bHoldFire`, uses `EFireRule::Seek` + Group target, no post, cancelled to in-hand by `NotifyControlledMove`)
  - `SkirmishApplyRequest` accepting `EGroupOrder::Charge` and rejecting `> static_cast<uint8>(EGroupOrder::Charge)`
  - `OrderIconName(EGroupOrder::Charge)` -> `TEXT("T_Order_Attack")`, `ActivityText` -> `"Charge"`, `DestinationOf(Charge)` -> unset

- [ ] **Step 1: Write failing tests for `Charge` engagement, behaviour, HUD safety, and replication**

1. In `Source/SkirmishSandbox/Orders/Tests/GroupEngagementTests.cpp` (`SkirmishSandbox.Orders.GroupEngagement.ZonesAndTargets`):
   - `Query.Order = EGroupOrder::Charge` with `CurrentSpots` at `(0, 0)` and `PostSpots` at `(-50000, 0)`:
     - `SkirmishGroupZoneCm(Query) == TNumericLimits<float>::Max()`
     - Enemy at `10000.f` (far beyond `SightCm`) qualifies and is chosen.
     - Nearer enemy without `bClearLine` (`400.f`, `bClearLine = false`) beats a farther enemy with `bClearLine` (`1200.f`, `bClearLine = true`).
     - `CurrentGroup` still wins while seen (`1200.f`, `CurrentGroup = 2` beats `400.f`).
     - An enemy with `bContact` beats a `CurrentGroup` that is not in contact; with both in contact `CurrentGroup` wins.

2. In `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`, add `ORDER_TEST(FChargeOrderTest, "Orders.Command.Charge")`:
   - Melee Group with Team sight (a second friendly Group spots an enemy > 2x Sight away): `Issue(1, Charge)` switches `bHoldFire` off, walks toward that far enemy, and once it is destroyed moves on to a second seen enemy; once none is seen it stands where it ended and does NOT walk back to where it started; when a new enemy becomes seen it sets off again.
   - Shooting Group (`Archers` or `Marksmen`) on `Charge` stops once in weapon range and shoots without walking into melee.
   - **Review Focus #1:** toggling `SetHoldFire(1, true)` mid-Charge stops the Group where it stands (neither approaching nor returning to any post); `SetHoldFire(1, false)` resumes charging.
   - Controlled group on `Charge`: `NotifyControlledMove` cancels `Charge` and puts the Group `in hand` (does not resume after `RepostDelaySeconds`); switching control away keeps `Charge` running; switching into a charging Group keeps `Charge` until movement input.
   - **Review Focus #2 (HUD safety):** `BuildHudState(*C)` for a charging Group reports `Destination.IsSet() == false`, `Route.Num() == 0`, `ActivityText == "Charge"`, and `OrderIconName == "T_Order_Attack"`.
   - `AttackMove` still ends in `EGroupOrder::Attack` (not `Charge`).
   - An enemy that walks into a charging Group on its way to a farther one becomes its target; once that one is destroyed it goes on to the nearest left.
   - A charging Group sent to `Scout` stops attacking; on contact (first to see an enemy, or hit), also after a second `Scout` order, it is on `Defend` where it is, not `Charge`. Scouts sent from other orders still go back to them.

3. In `Source/SkirmishSandbox/Match/Tests/MatchRequestTests.cpp` and `MatchSideViewTests.cpp` and `Player/Tests/LinkTests.cpp`:
   - `SkirmishApplyRequest` accepts `EGroupOrder::Charge` (even without a goal) and refuses `static_cast<uint8>(EGroupOrder::Charge) + 1`.
   - `SkirmishExportSide` / `SkirmishApplySide` round-trips `EGroupOrder::Charge`.
   - Guest issuing `Charge` sends `ESkirmishRequest::Order` with `EGroupOrder::Charge` and host carries it out.

- [ ] **Step 2: Run build/test to verify failure**

Run: `scripts/ue build`
Expected: FAIL (`EGroupOrder::Charge` does not exist).

- [ ] **Step 3: Implement `EGroupOrder::Charge`**

1. `Orders/GroupOrders.h`: append `Charge` after `Attack` in `enum class EGroupOrder : uint8`.
2. `Orders/GroupEngagement.cpp`:
   - In `SkirmishGroupZoneCm`: `if (Query.Order == EGroupOrder::Charge) { return TNumericLimits<float>::Max(); }`.
   - In `SkirmishEngageGapCm`: measure `bFromHere` for `AttackMove`, `Charge`, or ranged `Defend`; if `Query.Order == EGroupOrder::Charge`, return `Gap` directly (avoiding `Max() + BreakOff`).
   - In `SkirmishChooseGroupTarget`: for `Charge`, rank `(Enemy.bContact ? 0 : 2) + (Enemy.Group == Query.CurrentGroup ? 0 : 1)`; for other orders keep `Enemy.Group == Query.CurrentGroup ? 0 : Enemy.bClearLine ? 1 : 2`.
3. `Orders/GroupTargeting.cpp`: gate the `!Group.bClearLine` trace on `Query.Order != EGroupOrder::Charge` so Charge only traces when a member is in melee/shot reach.
4. `Orders/GroupCommandComponent.cpp`:
   - `GroupOrderName`: `case EGroupOrder::Charge: return TEXT("CHARGE");`.
   - `Issue`: clear `bHoldFire` for `EGroupOrder::Charge` alongside `Attack`, `AttackMove`, `AttackTarget`.
   - `ApplyFire`: `Charge` gets `EFireRule::Seek` (when not `bHoldFire` or `bHeld`, else `EFireRule::None`) and `bByGroup = true`.
   - `NotifyControlledMove`: include `Kind == EGroupOrder::Charge` in `bCancels`.
   - `TickOrders`: add `case EGroupOrder::Charge:` alongside `Defend`/`Attack` calling `TickEngagement(Group, *Anchor)`.
   - `TickEngagement`: include `Kind == EGroupOrder::Charge` in `bMayLeavePost`.
   - `TickScout`: a `Before` of `Charge` is not taken up again: `if (Before.Kind == EGroupOrder::Charge || !Issue(Group, Before)) { DefendHere(Group); }`.
5. `Match/SkirmishRequests.cpp`: raise upper bound check in `ApplyOrder` to `static_cast<uint8>(EGroupOrder::Charge)` and exclude `EGroupOrder::Charge` from the map-clamping `Order.Goal` block alongside `Follow` and `AttackTarget`.
6. `UI/SkirmishHudState.cpp`:
   - `OrderIconName`: map `EGroupOrder::Charge` to `TEXT("T_Order_Attack")`.
   - `DestinationOf`: add `case EGroupOrder::Charge:` alongside `Follow` returning `{}`.
   - `ActivityText`: append `TEXT("Charge")` to `Orders[]` (and add `static_assert` matching `EGroupOrder::Charge`).

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS` (including all existing `Match.Opponent.*` tests unchanged).

- [ ] **Step 5: Commit**

```bash
rtk git add -A && rtk git commit -m "feat(orders,net): add Charge order with unlimited team-sight engagement"
```

---

### Task 3: Bannerlord-style input (`T`/`E`/`V` same-key placement, `C` Charge, `OnOrderIssued` hook)

**Files:**
- Modify: `Source/SkirmishSandbox/Player/SkirmishSelectionComponent.h:67-70`
- Modify: `Source/SkirmishSandbox/Player/SkirmishSelectionComponent.cpp`
- Modify: `Source/SkirmishSandbox/Player/SkirmishOrderInputComponent.h:23,41-50,107-115`
- Modify: `Source/SkirmishSandbox/Player/SkirmishOrderInputComponent.cpp:28-45,172-231,277-337,460-472,595-646,682-720`
- Modify: `Source/SkirmishSandbox/Game/SkirmishController.cpp:163-188`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.cpp:314-317` (temporary compile compatibility for `EOrderVerb::Move`; full bar comes in Task 4)
- Test: `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`, `Source/SkirmishSandbox/Player/Tests/ArrangeTests.cpp`, `Source/SkirmishSandbox/Player/Tests/GamepadTests.cpp`, `Source/SkirmishSandbox/UI/Tests/MenuTests.cpp`, `Source/SkirmishSandbox/UI/Tests/HudStateTests.cpp`

**Interfaces:**
- Consumes: Task 2's `EGroupOrder::Charge`
- Produces:
  - `USkirmishSelectionComponent::OnOrderIssued()` (sole post-order selection hook; currently calls `ClearRecipients()`)
  - `enum class EOrderVerb : uint8 { Smart, Move, AttackMove, Scout }`
  - `USkirmishOrderInputComponent::ArmOrder(FKey Key, EOrderVerb Verb)` (first press arms; different verb switches; same verb calls `PressOrder(Key, Verb)`)
  - `USkirmishOrderInputComponent::ChargeSelected()` (at-once `Charge` order, disarms, calls `OnOrderIssued()`)
  - `ASkirmishController`: `T`/`E`/`V` bound on `IE_Pressed` (`ArmOrder`) and `IE_Released` (`ReleaseOrder`); `C` bound on `IE_Pressed` (`ChargeSelected`)

- [ ] **Step 1: Write failing tests for the new key bindings, same-key placement, Charge key, and `OnOrderIssued`**

In `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`:
- Update the key-binding test (around lines 1292-1335):
  - `T`, `E`, `V` are each bound on BOTH `IE_Pressed` and `IE_Released`.
  - `C`, `X`, `F`, `H` are bound on `IE_Pressed` (and `C` has no `IE_Released` binding).
  - First press + release of `T` arms `EOrderVerb::Move` and gives no order; second press of `T` anchors, drag/turn sets facing (`DragYaw`), release issues `EGroupOrder::Move` with that facing, disarms, and clears Recipients.
  - Same-letter placement works for `E` (ground -> `AttackMove`, visible enemy -> `AttackTarget`, friendly -> `AttackMove` to ground) and `V` (`Scout` to ground, including when aimed at a Character).
  - Left click places a waiting `T`, `E`, or `V` identically, including hold-drag facing.
  - Pressing another of `T`/`E`/`V` switches the waiting verb without giving an order.
  - Right click or `Esc` puts away the waiting verb and gives nothing.
  - Refused spot keeps the verb waiting and keeps Recipients.
  - **Review Focus #3:** pressing the armed letter a second time while aimed at sky/wall (`ESkirmishAim::None`) leaves `IsGesturing() == false` and `IsArmed() == true`; pressing right click or `Esc` while holding the second press of `E`, then releasing `E`, gives no order and disarms.
  - **Review Focus #4:** with nothing selected (Controlled group) and `E` waiting, pressing `C` (`ChargeSelected`), `X` (`StopSelected`, even when already in hand), `F` (`FollowCommander`, even when refused for the Commander), or `H` (`ToggleHoldFire`) puts away `E` (`!IsArmed()`); pressing `C`/`X`/`F`/`H` while holding a drag (`bOrdering == true`) is ignored.
  - `H` (`ToggleHoldFire`) toggles Hold fire **without** clearing Recipients (so `1` -> `H` -> `T` works in one flow; update any existing test that assumed `H` cleared selection).
  - `C` gives `EGroupOrder::Charge` to Recipients (clearing selection) or with none to the Controlled group, and releases Hold fire with a notice.
  - `C` while the Team sees no enemy still gives the order and notices `<labels>: no enemy in sight` (this replaces the hold-fire notice); with any enemy seen, or while Arranging, there is no such notice.
  - Remove old double-press "Defend here" / "Attack here" / "`V V` disarms" assertions and update existing tests referencing `EOrderVerb::Defend` to use `EOrderVerb::Move` or `ChargeSelected`.

In `Source/SkirmishSandbox/Player/Tests/ArrangeTests.cpp`:
- Update `ArmOrder` calls for the new signature.
- **Review Focus #2 (Arranging placement):** give Group 1 `Charge` while Arranging, then plan/place Group 2 onto Group 1's spot -> refused (Group 1 still occupies its standing spot, not `(0, 0, 0)`).

In `Source/SkirmishSandbox/Player/Tests/GamepadTests.cpp`, `UI/Tests/MenuTests.cpp`, `UI/Tests/HudStateTests.cpp`:
- Update `ArmOrder` calls to `(FKey, EOrderVerb)` and remove `EOrderVerb::Defend` references.

- [ ] **Step 2: Run build/test to verify failure**

Run: `scripts/ue build`
Expected: FAIL (`EOrderVerb::Move` / `ChargeSelected` / `ArmOrder(FKey, EOrderVerb)` do not exist).

- [ ] **Step 3: Implement the new input and `OnOrderIssued` hook**

1. `Player/SkirmishSelectionComponent.{h,cpp}`: add `void OnOrderIssued();` that calls `ClearRecipients()`. (Document that timed selection will change only this function.)
2. `Player/SkirmishOrderInputComponent.{h,cpp}`:
   - Change `EOrderVerb` to `{ Smart, Move, AttackMove, Scout }`; update `OrderFor` and `DescribeOrder` (`Move` -> `"Move %s here"`).
   - Change `ArmOrder` to `void ArmOrder(FKey Key, EOrderVerb Verb)`:
     - Return if `!Flow().IsOrdering() || bOrdering || (Arranger().HasGesture() && !bSelecting)`.
     - Notify and return if `EffectiveRecipients().Num() == 0`.
     - Drop any selection box (`bSelecting = false`).
     - If `ArmedVerb != Verb`: set `ArmedVerb = Verb`, call `UpdateOrderPreview()`, return.
     - Otherwise (`ArmedVerb == Verb`): call `PressOrder(Key, Verb)`.
   - Add `void ChargeSelected()`:
     - Return if `!Flow().IsOrdering() || bOrdering`.
     - `Disarm()`.
     - Check `Recipients = EffectiveRecipients()`; if empty, `Notices().NotifySelectFirst()`, return.
     - Capture `Held = Holding(...)`, issue `FGroupOrder{ .Kind = EGroupOrder::Charge }` to each Recipient, `Notices().NotifyReleased(Held)`; if any succeeded, not Arranging, and no living figure of the other side `IsSeen()`, `Notify` `<GroupLabels>: no enemy in sight`; call `Selection().OnOrderIssued()` if any succeeded.
   - In `StopSelected()` and `FollowCommander()`: return if `!Flow().IsOrdering() || bOrdering`; call `Disarm()`; replace `Selection().ClearRecipients()` with `Selection().OnOrderIssued()` on success.
   - In `ToggleHoldFire()`: return if `!Flow().IsOrdering() || bOrdering`; call `Disarm()`; remove `Selection().ClearRecipients()` (Hold fire is a toggle, not a replacing Order, so Recipients stay selected).
   - In `EndOrder()`: replace `Selection().ClearRecipients()` with `Selection().OnOrderIssued()` when `bGiven`.
   - In `GatherPlacement`: exclude `EGroupOrder::Charge` from the Arranging `Away` calculation (`Held.Kind != EGroupOrder::Follow && Held.Kind != EGroupOrder::AttackTarget && Held.Kind != EGroupOrder::Charge`).
   - In `OrderPrompt`: update `Verbs[]` for `{ Smart, Move, AttackMove, Scout }` and waiting prompt suffix to `FString::Printf(TEXT(". %s or click to place"), Key)` where `Key` is `T`/`E`/`V`.
3. `Game/SkirmishController.cpp`:
   - Bind `T` (`Move`), `E` (`AttackMove`), `V` (`Scout`) on both `IE_Pressed` (`ArmOrder`) and `IE_Released` (`ReleaseOrder`).
   - Bind `C` on `IE_Pressed` to `USkirmishOrderInputComponent::ChargeSelected`.
4. `UI/SkirmishHudState.cpp`: update the `GetArmedVerb()` branch to handle `EOrderVerb::Move` -> `Order_Move` (removing `EOrderVerb::Defend`).

- [ ] **Step 4: Build and run changed tests**

Run: `scripts/ue build && scripts/ue test --changed`
Expected: `BUILD PASS` and `TESTS PASS`.

- [ ] **Step 5: Commit**

```bash
rtk git add -A && rtk git commit -m "feat(input): arm-and-place T/E/V by same key or click, C for Charge, OnOrderIssued hook"
```

---

### Task 4: HUD order bar (7 buttons, title line, 3 states, regenerated assets, key guides)

**Files:**
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.h:18-20,60-66,110-128`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudState.cpp:294-318`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudWidgets.h:77-96,196-225`
- Modify: `Source/SkirmishSandbox/UI/SkirmishHudWidgets.cpp:197-215,425-436`
- Modify: `Source/SkirmishSandboxUIGen/SkirmishHudGen.cpp:100-113,254-264`
- Modify: `Content/UI/WBP_OrderButton.uasset`, `Content/UI/WBP_Hud.uasset` (regenerated by `scripts/ue py scripts/create_hud_assets.py`)
- Modify: `Source/SkirmishSandbox/UI/SkirmishMenuWidgets.cpp:32-58,455-458`
- Modify: `Source/SkirmishSandbox/Player/SkirmishGamepadComponent.cpp:145-153`
- Test: `Source/SkirmishSandbox/UI/Tests/HudStateTests.cpp`, `Source/SkirmishSandbox/UI/Tests/HudTests.cpp`, `Source/SkirmishSandbox/UI/Tests/MenuTests.cpp`, `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp`

**Interfaces:**
- Consumes: Task 2's `EGroupOrder::Charge`, Task 3's `EOrderVerb::{Move, AttackMove, Scout}`
- Produces:
  - `enum ESkirmishOrder : uint8 { Order_Move, Order_AttackMove, Order_Scout, Order_Charge, Order_Stop, Order_Follow, Order_HoldFire, Order_Count }`
  - `enum class ESkirmishOrderBarState : uint8 { Controlled, Selected, Waiting }`
  - `FSkirmishHudState::OrderBarState` and `FSkirmishHudState::OrderBarTitle`
  - `USkirmishOrderWidget::Show(ESkirmishOrder Order, const FSkirmishOrderView& View, ESkirmishOrderBarState BarState, bool bGamepad = false)`
  - `USkirmishHudWidget`: `ChargeOrder` (replaces `DefendOrder`), `OrderTitleBar` (`UBorder`), `OrderTitleText` (`UTextBlock`)

- [ ] **Step 1: Write failing tests for HUD state, three bar states, widget bindings, and key guides**

1. In `Source/SkirmishSandbox/UI/Tests/HudStateTests.cpp` (`FHudOrderBarTest`):
   - Nothing selected (Controlled group = Commander):
     - `State.OrderBarState == ESkirmishOrderBarState::Controlled`
     - `State.OrderBarTitle == FString::Printf(TEXT("ORDERS FOR: YOUR GROUP (%s)"), *CommanderName)`
     - None of `Order_Move..Order_Follow` is `bCurrent`; `Order_Follow.bAvailable == false`; `Order_Stop.bAvailable == false`.
   - Selecting one Group (in a 3-Group Team `C1,M1,S1`):
     - `State.OrderBarState == ESkirmishOrderBarState::Selected`
     - `State.OrderBarTitle == FString::Printf(TEXT("ORDERS FOR: 1 %s"), *Group1Name)`
   - Selecting two of three selectable Groups (`C1,M1,S1,M1`, select 1 and 2):
     - `State.OrderBarTitle == TEXT("ORDERS FOR: 1, 2")`
   - Selecting all selectable Groups (`0` on `C1,M1,S1`):
     - `State.OrderBarTitle == TEXT("ORDERS FOR: ALL GROUPS")`
   - **Review Focus #5 (single selectable Group):** on `C1,M1`, selecting Group 1 titles `ORDERS FOR: 1 <name>`, NOT `ALL GROUPS`.
   - Waiting state for each of `T` (`Move`), `E` (`AttackMove`), `V` (`Scout`), both with nothing selected (`YOUR GROUP`) and with Group 1 selected (`1 <name>`):
     - `State.OrderBarState == ESkirmishOrderBarState::Waiting`
     - `State.OrderBarTitle == "<ORDER> <who>:  <letter> or left click = place   hold = turn   right click = cancel"` (exact match for `MOVE`/`T`, `ATTACK-MOVE`/`E`, `SCOUT`/`V`).
     - Only that button has `bArmed == true`.
   - Button lighting:
     - `EGroupOrder::Defend` lights NO button (`bCurrent == false` for all of `Order_Move..Order_Follow`).
     - `EGroupOrder::Charge` lights `Order_Charge` alone.
     - `EGroupOrder::Attack`, `AttackMove`, `AttackTarget` light `Order_AttackMove` alone.
     - `EGroupOrder::Move` lights `Order_Move`; `Scout` lights `Order_Scout`; `Follow` lights `Order_Follow`.

2. In `Source/SkirmishSandbox/UI/Tests/HudTests.cpp`:
   - `FSkirmishHudStateTest`: update `Order_Defend` checks (Defend lights no button; Charge lights `Order_Charge`).
   - `FSkirmishHudWidgetTest`:
     - Check bindings: `OrderTitleBar`, `OrderTitleText`, `MoveOrder`, `AttackOrder`, `ScoutOrder`, `ChargeOrder`, `StopOrder`, `FollowOrder`, `HoldFireOrder`.
     - Verify child order inside `OrderButtons` matches Keys table order (`T`, `E`, `V`, `C`, `X`, `F`, `H`) and display names (`Move`, `Attack-move`, `Scout`, `Charge`, `Stop`, `Follow`, `Hold fire`) and icons visible.
     - Verify gamepad key texts (`-`, `D-up`, `-`, `-`, `D-left`, `Y`, `-`).
   - Order bar state rendering test (around line 330):
     - **Review Focus #5:** when `bOrdersShown == false` and `HoldFire` is lit, `OrderTitleBar` is collapsed while `HoldFireOrder` is visible.
     - `Controlled` vs `Selected`: `Selected` buttons are brighter (`GetRenderOpacity()` higher and `SelectedFrameColor` vs `FrameColor`).
     - `Waiting` with `Order_AttackMove.bArmed`: `AttackOrder` uses `ArmedColor` at opacity `1.f`, while every other button is dimmed (opacity `< 0.5f`).
     - `OrderTitleText` matches `State.OrderBarTitle`.

3. In `Source/SkirmishSandbox/Orders/Tests/CommandTests.cpp:1335-1342` and `UI/Tests/MenuTests.cpp`:
   - Assert keyboard hints and Controls popup name `T` (Move), `E` (Attack-move), `V` (Scout), `C` (Charge), `X` (Stop), `F` (Follow), `H` (Hold fire), and do NOT claim `Left click` targets an enemy or `EE`/`CC` orders here.

- [ ] **Step 2: Run build/test to verify failure**

Run: `scripts/ue build`
Expected: FAIL (`Order_Charge`, `ESkirmishOrderBarState`, `OrderBarTitle`, `ChargeOrder`, `OrderTitleText` do not exist).

- [ ] **Step 3: Implement HUD state, widgets, generator, and key texts**

1. `UI/SkirmishHudState.{h,cpp}`:
   - Reorder `ESkirmishOrder` to `{ Order_Move, Order_AttackMove, Order_Scout, Order_Charge, Order_Stop, Order_Follow, Order_HoldFire, Order_Count }`.
   - Add `enum class ESkirmishOrderBarState : uint8 { Controlled, Selected, Waiting };` and `OrderBarState` / `OrderBarTitle` fields on `FSkirmishHudState`.
   - In `BuildHudState`:
     - Map `Shared` order to `TOptional<ESkirmishOrder>`: `Move` -> `Order_Move`, `AttackMove`/`AttackTarget`/`Attack` -> `Order_AttackMove`, `Scout` -> `Order_Scout`, `Charge` -> `Order_Charge`, `Follow` -> `Order_Follow`, `Defend` -> unset (no button lit).
     - Map `GetArmedVerb()` to `Order_Move` / `Order_AttackMove` / `Order_Scout`.
     - Count selectable living Groups (`Group != Selection.HandGroup() && Group != Selection.ShieldedGroup() && Selection.GetGroupAnchor(Group)`).
     - Build `Who` and `OrderBarState` / `OrderBarTitle` verbatim from the spec's table:
       - If `Verb` is set: `OrderBarState = Waiting`, `OrderBarTitle = FString::Printf(TEXT("%s %s:  %s or left click = place   hold = turn   right click = cancel"), OrderWord, *Who, Letter)`.
       - Else if `Recipients.Num() > 0`: `OrderBarState = Selected`, `OrderBarTitle = TEXT("ORDERS FOR: ") + Who`.
       - Else: `OrderBarState = Controlled`, `OrderBarTitle = FString::Printf(TEXT("ORDERS FOR: YOUR GROUP (%s)"), *ControlledName)`.
2. `UI/SkirmishHudWidgets.{h,cpp}`:
   - `USkirmishOrderWidget`: add `SelectedFrameColor` (`SkirmishMenuStyle::Raised()`) and `ArmedColor` (`SkirmishMenuStyle::Gold()`), explicit `Keys[]`, `Buttons[]`, `Names[]`, `Icons[]` tables indexed by `ESkirmishOrder`, and update `Show(Order, View, BarState, bGamepad)` for the three states:
     - `Waiting`: `View.bArmed` -> `ArmedColor` & opacity `1.f`; others -> `FrameColor` & opacity `0.35f`.
     - `Selected`: `View.bCurrent ? CurrentColor : SelectedFrameColor`, opacity `View.bAvailable ? 1.f : 0.55f`.
     - `Controlled`: `View.bCurrent ? CurrentColor : FrameColor`, opacity `View.bAvailable ? 0.85f : 0.45f`.
   - `USkirmishHudWidget`: replace `DefendOrder` with `ChargeOrder`; add `BindWidget` `OrderTitleBar` (`UBorder`) and `OrderTitleText` (`UTextBlock`).
   - In `USkirmishHudWidget::Refresh`: pass `State.OrderBarState` to each button in Keys table order; set `OrderTitleText->SetText(FText::FromString(State.OrderBarTitle))`; style `OrderTitleBar` / `OrderTitleText` per `State.OrderBarState` using `SkirmishMenuStyle` (`Bronze`/`Muted` for `Controlled`, `Gold`/`Cream` for `Selected`, `Gold`/`Gold` for `Waiting`); collapse `OrderTitleBar` when `!State.bOrdersShown`.
3. `Source/SkirmishSandboxUIGen/SkirmishHudGen.cpp`:
   - Widen `WBP_OrderButton` `ButtonSize` to `108.f` x `158.f` (default sample key `T`, name `Move`).
   - In `WBP_Hud`, make `OrderBar` a `UVerticalBox` pinned bottom-right `FVector2D(1, 1), FVector2D(-24, -40)` containing:
     - `OrderTitleBar` (`UBorder`, `Menu::Bronze()`, padding `2.f`) wrapping an inner `UBorder` (`Menu::Iron()`, padding `FMargin(10.f, 4.f)`) holding `OrderTitleText` (`Text(..., 14)` with `ETextOverflowPolicy::Ellipsis` and `ClipToBounds`), bottom margin `6.f`.
     - `OrderButtons` (`UHorizontalBox`) holding `MoveOrder`, `AttackOrder`, `ScoutOrder`, `ChargeOrder`, `StopOrder`, `FollowOrder`, `HoldFireOrder` with `FMargin(5.f, 0.f)`.
4. `UI/SkirmishMenuWidgets.cpp` and `Player/SkirmishGamepadComponent.cpp`: update `KeysYou`, `KeysGroups`, `ControlsNoteText`, and `ControlHints(false)` to the new keys.

- [ ] **Step 4: Build C++ and regenerate `WBP_OrderButton` and `WBP_Hud`**

Run:
```bash
scripts/ue build && rm Content/UI/WBP_OrderButton.uasset Content/UI/WBP_Hud.uasset && scripts/ue py scripts/create_hud_assets.py
```
Expected: `BUILD PASS`, `created WBP_OrderButton`, `created WBP_Hud`, `set WBP_Hud classes`, no `FAILED`.

- [ ] **Step 5: Run changed tests and inspect a live screenshot**

Run:
```bash
scripts/ue test --changed
scripts/ue shot Saved/AgentLogs/order-bar-check.png -SandboxTeam=Dwarves:Warriors,Archers,Guards -SandboxSeed=1 -SandboxShotAfter=3
```
Expected: `TESTS PASS`. Open `Saved/AgentLogs/order-bar-check.png` with `Read` and confirm the seven buttons (`T`, `E`, `V`, `C`, `X`, `F`, `H`), the title line above them, readable `Attack-move` text with no clipping, and clear clearance from the minimap and screen edges at 1280x720.

- [ ] **Step 6: Commit**

```bash
rtk git add -A && rtk git commit -m "feat(ui): seven-order Bannerlord bar with three-state title line and updated key guides"
```

---

### Task 5: Full verification and documentation handoff

**Files:**
- Modify: `CONTEXT.md` only if the build changes a term (**Charge**, **Scout** and **Hold fire** are already there)
- Modify: `docs/game-design.md` (update Controls table, Placing an order, Order buttons, Arranging keys)
- Modify: `docs/architecture.md` (update `USkirmishOrderInputComponent`, `UGroupCommandComponent`, `WBP_Hud` / `WBP_OrderButton`, `BuildHudState`)
- Modify: `docs/decisions.md` (record the Bannerlord-style order menu, Charge, and PickEnemy removal decision)
- Modify: `docs/current-state.md` (record observed build, test, unity build, net run, screenshot results, and flag that owner manual play check is still pending)

- [ ] **Step 1: Run the tests of the touched areas**

Run: `scripts/ue test --changed`
Expected: `TESTS PASS` (boundary and code-map checks pass).

- [ ] **Step 2: Run non-adaptive unity build**

Run:
```bash
ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
"$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex -DisableAdaptiveUnity
```
Expected: build succeeds with exit code 0.

- [ ] **Step 3: Run two-player networked check**

Run: `scripts/ue net 240`
Expected: passes with 0 unseen enemies on guest and no errors.

- [ ] **Step 4: Update project documentation**

Update `CONTEXT.md`, `docs/game-design.md`, `docs/architecture.md`, `docs/decisions.md`, and `docs/current-state.md` with the implemented behaviour and exact observed verification results. Explicitly record that the owner's manual play check (one match from the main menu testing all seven orders on both Recipients and the Controlled group) has not been run yet.

- [ ] **Step 5: Commit docs and verify a clean working tree**

```bash
rtk git add CONTEXT.md docs/ && rtk git commit -m "docs: update design, architecture, decisions and state for order menu"
rtk git status --short --branch
```
Expected: clean working tree on `feature/order-menu`, ready for the owner's manual play check.
