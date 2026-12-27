# Hidden Enemies in the Game Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Each Team sees only what the sight rules allow, on screen and in targeting and Orders.

**Architecture:** A new `UArmySightComponent` beside `UArmyBattleComponent` keeps one `FArmyKnowledge` per Group, several times a second, and writes a seen flag onto each figure. Everything that picks, draws or avoids an enemy reads that flag; nothing works sight out for itself.

**Tech Stack:** Unreal Engine 5.9 C++, automation tests (`scripts/ue build`, `scripts/ue test`).

**Spec:** `docs/superpowers/specs/2026-12-27-core-rules-sight-adoption-design.md`

## Global Constraints

- Sight 10 m a point, trees -66%, higher ground +25%, reveal 3 s, marker 5 s, quiet reveal 300 s, counted only once a hit has landed: from `FArmyRules`, never literals.
- Distances are edge to edge between figures; trees and higher ground are measured as for damage (`Field.TreeNearCm`, `Field.HigherGroundCm`).
- A Group is seen or hidden as a whole. Contact is always seen. Both sides play by the same rules.
- Do not stage `.claude/settings.json`, `Config/DefaultEditor.ini` or `unreal-engine-skills/`.

## Review Focus

- A hidden enemy leaks through anything: minimap, bars, off-screen arrows, crosshair prompt, order preview, a path bending round it, a follower's plate.
- A Group ordered, picked, followed against or engaged goes hidden: everyone lets go, nobody walks to its true position.
- Rematch, give up or return to builder: no seen flag, marker, quiet clock or hidden figure carries over.
- A hidden Group that is wiped out, or loses the figure a marker was taken from: no marker is left and no dangling pointer.
- The first frame of a match: no enemy flashes into view and leaves a marker.

---

### Task 1: What each Team sees

**Files:**
- Create: `Source/SkirmishSandbox/Public/ArmySightComponent.h`, `Private/ArmySightComponent.cpp`, `Private/ArmyFieldQueries.h`, `Private/ArmyFieldQueries.cpp`, `Private/Tests/ArmySightPlayTests.cpp`
- Modify: `Private/ArmyBattleComponent.cpp` (use the moved queries), `Public/SandboxDummy.h`, `Public/SandboxController.h`, `Private/SandboxController.cpp`, `Private/Tests/SandboxTestWorld.h`, `Private/Tests/SandboxOrderTestHelpers.h` (move `FStand`, `Field`, `BATTLE_SETUP` here from `ArmyBattleTests.cpp`)

**Interfaces:**
- Modify: `FArmyQuietClock` (`Public/ArmyMatch.h`, `Private/ArmyMatch.cpp`): `bool bStruck`; `Update` counts only after the first
  blow, `IsRevealing` is false before it. `FArmyMatchRules::QuietRevealSeconds` defaults to 300. Update the existing `Army.*`
  quiet-clock test to these values first and watch it fail.
- Produces: `ArmyFieldQueries`: `FArmyPine`, `GatherPines(UWorld*)`, `InTrees(Pines, From, Target, NearCm)`, `ShotBlocked(UWorld*, From, Target)`, `FeetZ(const ASandboxDummy&)` (moved unchanged).
- Produces: `ASandboxDummy::IsSeen() const` (by the opposing Team; true by default), `SetSeen(bool)`, `GetLastSeen() const -> FVector`.
- Produces: `UArmySightComponent`: `SetSides(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy)` (resets and refreshes at once), `Advance(float)`, `Refresh(float DeltaSeconds)`, `NoteAttack(int32 Side, int32 Group)`, `NoteBlow()`, `bool bRevealAll`, `TArray<FArmyMarker> GetMarkers(int32 ViewerSide) const` with `FArmyMarker { FVector At; float Fade; }`.
- Produces: `ASandboxController::GetSight()`. The controller calls `Sight->Advance` before `Battle->Advance`. Test world: `bRevealAll` true unless a test clears it; `Tick` advances sight.
- `UArmyBattleComponent` calls `NoteAttack` for each striker and `NoteBlow` when any blow lands.

- [ ] **Step 1: Write the failing tests** (`SkirmishSandbox.Sight.*`, each starts `BATTLE_SETUP`, sets `C->GetSight()->bRevealAll = false` and calls `Refresh(0.f)`; `Them` figure = `Them->GetAnchor(0)`)

```
"RangeOfSight":   Warriors (0,0) vs Warriors (1900,0): seen both ways. Vs (2400,0): neither seen.
"SharedSight":    add our Archers at (0,600): enemy at (2400,0) is seen (their 40 m), and our Warriors are not seen by them.
"WallHides":      enemy (1000,0), wall at (500,0): hidden. Destroy wall, Refresh: seen.
"TreesConceal":   pine tag at enemy (1000,0): hidden. Enemy at (600,0), pine moved with it: seen.
"AttackReveals":  ours Warriors (0,0), enemy Archers... use enemy Commander stats not needed: NoteAttack(1,0) on enemy at (2400,0):
                  seen; Refresh(2.9f) still seen; Refresh(0.2f) hidden.
"Marker":         enemy seen at (1000,0) moved to (3000,0): GetMarkers(0) is one at (1000,0); Refresh(5.1f): none.
                  A never-seen enemy leaves none. A wiped-out enemy leaves none.
"QuietReveal":    enemy (2400,0): Refresh(600.f) hidden (no hit yet); NoteBlow(); Refresh(299.f) hidden; Refresh(1.f) seen;
                  NoteBlow(), Refresh(0.1f) hidden, one marker.
```

- [ ] **Step 2:** `scripts/ue build` — Expected: fails, `UArmySightComponent` missing.
- [ ] **Step 3: Implement.** `Refresh`: per side and Group, spotted if `bRevealAll`, the quiet clock reveals, or any opposing figure passes `ArmySpots` against any of its figures (check distance before tracing; contact from `Field.ContactCm`); feed `FArmyKnowledge::Update`; write `SetSeen` on every member, `LastSeen` while seen. `Advance` refreshes every 0.1 s.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test` — Expected: all pass.
- [ ] **Step 5: Commit** "Work out what each Team sees"

### Task 2: Fighting and Orders obey sight

**Files:** Modify `Private/SandboxDummy.cpp`, `Private/GroupCommandComponent.cpp`, `Private/ArmyBattleComponent.cpp`, `Private/SandboxOrders.cpp`, `Private/GeneratedMap.cpp`; Test `Private/Tests/ArmySightPlayTests.cpp`

**Interfaces:** Consumes `IsSeen`, `GetLastSeen`, `GetSight`.

- [ ] **Step 1: Write the failing tests** (sight on)

```
"NoShotAtUnseen":    Archers (0,0), wall-free enemy at (1500,0) but with pine on it (hidden): Resolve, Lost(Them,0)==0 and
                     nobody's GetAttackedEnemy. Add our Riders next to it at (1500,400) (spots it): Resolve, Archers hurt it.
"CannotPickOrOrder": hidden enemy: PickEnemy false; OrderPriorityAttack (select group 1 first) false; ResolveAim at it is not Enemy.
"OrderEndsAtLastSeen": group 1 ordered AttackTarget on a seen enemy at (1500,0); move it to (-1500,1500) out of sight, Refresh:
                     after ticking, order is Move then Defend within 150 cm of (1500,0); enemy reappearing changes no order.
"PickIsRemembered":  PickEnemy, hide, show again, Resolve: Lost on the picked Group.
"BodyguardLetsGo":   Commander's attacked enemy goes hidden: following group has no priority target.
"HiddenBlocksNothing": on a generated map (SpawnCodes), hidden enemy figures are not in GatherPlacement's Occupied
                     (order preview over one is valid) and UpdateBlocks leaves them out (path goes straight through).
```

- [ ] **Step 2:** Run `scripts/ue test SkirmishSandbox.Sight` — Expected: the new tests fail.
- [ ] **Step 3: Implement.** Skip `!IsSeen()` in `FindTarget`, `FindSeenEnemy`, battle candidates, aim resolution, `GatherPlacement`, `UpdateBlocks` and the goal-spot loops in `SandboxDummy.cpp`; `HasSight` returns `Enemy.IsSeen()`. `AttackTarget` on a hidden target issues `Move` to `GetLastSeen()` (else `DefendHere`); `TickBodyguard` drops a hidden target. The sight component calls `AGeneratedMap::UpdateBlocks` when an enemy's flag changes.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test` — Expected: all pass.
- [ ] **Step 5: Commit** "Fight and give Orders only on what is seen"

### Task 3: Scouting

**Files:** Modify `Public/GroupCommandComponent.h`, `Private/GroupCommandComponent.cpp`, `Private/ArmySightComponent.cpp`, `Private/SandboxController.cpp`; existing scout tests; Test `ArmySightPlayTests.cpp`

**Interfaces:** Produces `UGroupCommandComponent::NoteSpotted(int32 Group, const FVector& At)`, called by the sight component for each viewer Group that spots an enemy Group as it turns from hidden to seen.

- [ ] **Step 1: Write the failing tests**

```
"ScoutSpots":   Riders scouting toward an enemy beyond sight turn back once it is within 40 m, with one sighting at it.
"ScoutSeenAlready": an enemy another Group already sees does not turn the scout back.
"ScoutHit":     NoteAttack + DamageGroup from a seen attacker farther than the scout's sight: it turns back, sighting at the
                attacker, bEnemySeen true.
```

- [ ] **Step 2:** run — Expected: fail.
- [ ] **Step 3: Implement.** `TickScout` turns back on a noted spot or lost health; place = the spot, else the nearest seen enemy figure. Remove `ScoutSightCm` and the "hit, enemy not seen" notice. Existing scout tests set `bRevealAll = false` and place enemies within sight distance.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test` — Expected: all pass.
- [ ] **Step 5: Commit** "Scouts report what they are first to see"

### Task 4: The screen, the launch flag and the record

**Files:** Modify `Private/SandboxDummy.cpp` (`SetSeen` hides side-1 figures), `Private/UI/SandboxHudWidgets.cpp`, `Private/UI/SandboxHudState.cpp`, `Private/SandboxGameMode.cpp` (`-SandboxRevealAll`, non-shipping), docs (`current-state`, `architecture`, `game-design`, `development-workflow`); Test `ArmySightPlayTests.cpp`

- [ ] **Step 1: Write the failing tests**

```
"HiddenNotDrawn": hidden enemy figure IsHidden(); seen again, not. Our own hidden-from-them figures are never IsHidden().
"MarkerInHud":    after a loss of sight BuildHudState(...).Sightings holds one with bEnemySeen false at the last place, gone after 5 s.
"ConcealedPlate": our group with every figure within Field.TreeNearCm of a pine: BuildHudState group bConcealed true and its card
                  shows "Concealed"; one figure outside: false. An enemy in sight of it changes nothing.
"FirstSeenNotice": an enemy spotted by group 1: GetNotice() "Group 1: enemy sighted"; hidden and spotted again: no new notice;
                  revealed by NoteAttack first: "Enemy sighted"; a second match notices it anew.
"NewMatchClean":  start a second match: no markers, quiet clock at zero.
```

- [ ] **Step 2:** run — Expected: fail.
- [ ] **Step 3: Implement.** `FSandboxGroupView::bConcealed` shown as a plate like "Hold fire" (regenerate `WBP_UnitCard` and `WBP_Overhead` with `scripts/create_hud_assets.py` if a widget is added, via `SandboxUIGenLibrary`). The sight component records, per enemy Group, whether it has ever been seen and notifies the controller once, naming the spotting Group if it has a number. Minimap dots and overhead bars skip unseen; markers reach the HUD as sightings with `bEnemySeen` false, labelled "?".
- [ ] **Step 4:** `scripts/ue build && scripts/ue test`, `scripts/ue run 90`, then `scripts/ue shot` of a match start (no enemy drawn or on the minimap) and one with `-SandboxRevealAll` (enemy shown). Look at both.
- [ ] **Step 5:** Update the docs with only what was seen; commit "Hide unseen enemies on screen".
