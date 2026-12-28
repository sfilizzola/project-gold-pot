# Computer opponent Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The enemy Team marches on you, commits to a fight, and hunts you down, so a match can be lost by being outplayed.

**Architecture:** One `USkirmishOpponentComponent` on the game state reads what its side sees and gives ordinary Orders to that side's `UGroupCommandComponent`; the match component ticks it. It has no movement, combat or sight code of its own. A pure function decides the order of march, used both to arrange the Team and to give Orders.

**Tech Stack:** Unreal 5.9 C++, module `SkirmishSandbox`, automation tests through `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-28-computer-opponent-design.md](../specs/2026-12-28-computer-opponent-design.md). Terms: [CONTEXT.md](../../../CONTEXT.md).

## Global Constraints

- Same Orders, points and random Army and Team as a player. No extra information: it reads only enemy Characters with `IsSeen()`, plus the map and both Start areas.
- "It uses no chance of its own": no random numbers, no wall-clock time.
- It works for either side; with no side set it does nothing (stage 2 and the unit sandbox).
- Not in this version: scout Group, flanking, choosing ground, pulling back, difficulty levels, clever searching.
- Area layering (`scripts/lib/check_boundaries.py`): the component lives in `Match/`; it may include Orders, Sight, Combat, Characters, Movement, Map, Army, never Player or Game. New source files get a row in `docs/code-map.md`.
- Tests are `SkirmishSandbox.<Area>.<Name>` in `<Area>/Tests/`.
- Work on `dev`, one commit per task, never push or merge `main`, no worktrees. Leave the owner's uncommitted `SourceArt/` files and their lines in `docs/current-state.md` alone.
- **Before Task 1, ask the owner whether they have played one match by hand** (the design asks for it first). If they say to go ahead without it, go.

"Run Match" means `scripts/ue build && scripts/ue test SkirmishSandbox.Match` (a filtered run does not build). "Run everything" means `scripts/ue test`. Maps are 200 m across and most melee Groups walk 3 m/s, so reaching the other side takes about a minute of game time. Long tests may tick at 1/20 s. Guards and Warriors see 32 m, a Brute 16 m, a third of that among trees.

## Review Focus

- The leading Group or the Commander dies on the march: a new leader takes over and no Follow ring is left. Task 2.
- A goal nobody can reach (water, hill, a body in the way): the opponent moves on instead of standing there. Task 3.
- A Team with no melee Group, or only the Commander: it still advances. Tasks 1 and 2.
- Rematch or leaving the match: nothing remembered carries into the next. Task 4.
- The player on side 1 (`-SandboxSide=1`): the opponent plays side 0. Task 4.

---

### Task 1: Order of march, and the leader arranged at the front

**Files:** Create `Match/SkirmishMarch.{h,cpp}`. Modify `Match/SkirmishMatchComponent.h`, `Match/SkirmishFieldComponent.cpp` (`SpawnTeams`). Test `Match/Tests/MatchOpponentTests.cpp` (new).

**Interfaces:**
- Produces: `struct FSkirmishMarch { int32 Lead = INDEX_NONE; int32 Commander = INDEX_NONE; TArray<int32> Melee; TArray<int32> Shooters; TArray<int32> Ordered() const; }` (`Ordered`: Lead, Commander, Melee, Shooters, without `INDEX_NONE`).
- Produces: `FSkirmishMarch SkirmishOrderOfMarch(TConstArrayView<FArmyUnitType> Groups, TConstArrayView<bool> Alive)`.
- Produces on `USkirmishMatchComponent`: `void SetOpponent(TOptional<int32> Side)`, `TOptional<int32> GetOpponentSide() const`.

Rules: melee means not `SkirmishPrefersShooting`; `Lead` is a living melee non-Commander Group chosen by Role: Guards, else Warriors, else the one with the most maximum health; ties to the lowest index; with none, `Lead` is the Commander and `Commander` is `INDEX_NONE`. Dead Groups appear nowhere.

- [ ] **Step 1: Failing tests** `Match.OrderOfMarch` (pure: a Team with Brute, Warriors, Guards, Archers and Commander gives Lead = the Guards, Commander second, Archers last; with the Guards dead, Lead = the Warriors; with both dead, the Brute; Archers and Commander only gives Lead = Commander) and `Match.OpponentArrangesItsLeaderInFront`: `SetOpponent(1)`, `SpawnTeams` with `TeamFrom(TEXT("L1,M2,S1"))` on a generated map; the Lead's anchor has the smallest X on side 1 of all its anchors, ties allowed within 1 cm.
- [ ] **Step 2: Run Match.** Expected: compile failure.
- [ ] **Step 3: Implement.** `SpawnTeams` packs the opponent side's footprints in `Ordered()` order (`PackGroups` fills from the front) and maps the anchors back to Group order. Other sides are packed as before.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: order of march for the computer opponent`.

### Task 2: March and fight

**Files:** Create `Match/SkirmishOpponentComponent.{h,cpp}`. Modify `Game/SkirmishGameState.{h,cpp}`, `Match/SkirmishMatchComponent.{h,cpp}`. Test `Match/Tests/MatchOpponentTests.cpp`.

**Interfaces:**
- Consumes: Task 1.
- Produces: `void USkirmishOpponentComponent::Reset()`; `void Think(USkirmishMatchComponent& Match, int32 Side, float DeltaSeconds)` (decides twice a second of accumulated game time); `FVector GetGoal() const`. `Setup` of the match component takes it as a fifth argument. `SetOpponent` calls `Reset`. `Advance` calls `Think` before the orders tick, when a side is set, the match is ongoing, not `bHeld` and that side's commands are not held.

Each decision, in this order:
1. **Trouble:** a Group of its own has `bReached`, or was hurt or dealt a blow in the last 3 s. Goal = the seen enemy Group nearest that Group (its own position if none is seen). Every Group gets Attack-move there, except that a `Commander` farther than 30 m from the goal Follows the Lead instead (a following melee Group strikes only what touches it, so it must get the Attack-move once near). Shooters stop in range by themselves. **The first fight holds:** the goal chosen for it stays while any of its Groups within 30 m of that goal is in trouble; only then may trouble elsewhere set a new one.
2. **Enemy seen, no trouble:** goal = the seen enemy nearest the Lead. The Lead gets Attack-move there; the rest march as below.
3. **Otherwise:** goal = the route (step 4 of this task); the Lead gets Attack-move, `Melee` and `Commander` Follow the Lead, `Shooters` Follow the Commander (the Lead if there is none). Give the Lead its order first, so `CanFollow` does not refuse the others.
4. **Route:** first one point partway, `(0, Lane * 0.3 * SizeCm)` with `Lane = int32(uint32(Seed) % 3) - 1`, then the middle of the other side's Start area. On the flat arena only the latter. Both go through `FMapPathfinder::NearestOpen`.

An Order is issued only when its kind or leader differs from what the Group has, or the goal moved more than 5 m: reissuing restarts paths every time.

- [ ] **Step 1: Failing tests**, each on a generated map with `SetOpponent(1)` and different Teams from `SpawnTeams`:
  - `Match.OpponentMarches`: player's Team moved off the route and sight left on; after 10 s the Lead has an Attack-move order, the Commander follows the Lead, a shooting Group follows the Commander, and the Lead is at least 25 m nearer the other side.
  - `Match.OpponentTakesTheRouteOfItsSeed`: seeds 0, 1, 2 give a first goal with Y below, at and above zero.
  - `Match.OpponentCommits`: damage one of its trailing Groups beside a player Group; within 1 s every living Group of its side but the Commander has an Attack-move within 5 m of one common point, and the Commander, placed 60 m from it, Follows the Lead; moved to 20 m from it, it gets the Attack-move too.
  - `Match.OpponentStaysOnTheFirstFight`: hurt one of its Groups, then another 60 m away a second later; the goal stays at the first while it stays in trouble, and moves to the second within 4 s of the first ending.
  - `Match.OpponentReplacesItsLeader`: kill the Lead; within 1 s another Group (the next melee, else the Commander) has the Attack-move and `CanFollow` holds for every Follow order.
  - `Match.OpponentOfShootersAdvances`: Team `M2` plus Commander still gets nearer.
- [ ] **Step 2: Run Match.** Expected: compile failure.
- [ ] **Step 3: Implement** as above.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: the computer opponent marches and commits to fights`.

### Task 3: Losing you, and searching

**Files:** Modify `Match/SkirmishOpponentComponent.{h,cpp}`. Test `Match/Tests/MatchOpponentTests.cpp`.

**Interfaces:**
- Produces: `static TArray<FVector2D> USkirmishOpponentComponent::SearchPoints(float SizeCm)`.

Rules: while an enemy is seen, remember the goal. When none is, the goal is that spot until the Lead is within 3 m of it or its Attack-move has ended (arrived or given up), then forget it and resume the route. A route point counts as passed the same way. After the last route point, walk the search points in turn, for ever. They are a 5 by 5 grid at -0.4, -0.2, 0, 0.2 and 0.4 of `SizeCm`, row by row, alternating direction (40 m apart on a 200 m map, so no spot is farther than 29 m from one); on the flat arena the same fractions of 40 m.

- [ ] **Step 1: Failing tests**
  - `Match.OpponentGoesWhereItLostYou`: show it a player Group, then move that Group 80 m aside behind its back; the goal stays within 3 m of where it was seen until the Lead gets there.
  - `Match.OpponentSearchCoversTheMap`: pure; every point of a 200 m map is within 29 m of a search point.
  - `Match.OpponentFindsACornerHider`: the player's Commander alone in a far corner, holding fire; on the open ground of a fixed seed, against a Team with Guards leading, within 420 s of game time some Group of the opponent has dealt a blow. A full sweep is about 1 km.
  - `Match.OpponentPassesWhatItCannotReach`: put the remembered spot inside water or a blocked cell; within 30 s the goal has moved on.
- [ ] **Step 2: Run Match.** Expected: the new tests FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: the computer opponent hunts a lost enemy`.

### Task 4: Every match is against it

**Files:** Modify `Match/SkirmishFieldComponent.h`, `Player/SkirmishFlowComponent.cpp` (`StartMatch`, `LeaveMatch`), `Sandbox/SandboxTestComponent.cpp`, `Game/SkirmishGameMode.cpp`, `TestSupport/SkirmishTestWorld.h`. Test `Match/Tests/MatchOpponentTests.cpp`, `Match/Tests/MatchSidesTests.cpp`.

**Interfaces:**
- Produces: `void USkirmishFieldComponent::SetOpponentEnabled(bool)` / `bool IsOpponentEnabled() const`, default true.

Rules: `StartMatch` sets the opponent to the other side from the local one **before** `SpawnTeams` (arranging needs it), or to none when disabled. `LeaveMatch` and the unit sandbox set none. Launch flags, non-shipping: `-SandboxStand` disables it; `-SandboxTeam=` keeps the standing enemy unless `-SandboxOpponent` is also given. `FSkirmishTestWorld` disables it, so existing tests keep their standing enemy.

- [ ] **Step 1: Failing tests**
  - `Match.MenuMatchHasAnOpponent`: with it enabled, start through `BuilderStart`; `GetOpponentSide()` is 1; nobody of side 1 moves while arranging; after `BeginMatch` its Lead gets an Attack-move.
  - `Match.OpponentIsForgotten`: after a rematch the goal is the first route point again; after `EnterMainMenu` and in the sandbox `GetOpponentSide()` is unset.
  - `Match.OpponentPlaysTheOtherSide`: local side 1 gives opponent side 0, which gets nearer +X.
  - `Match.OpponentAttacksAStandingTeam`: on three seeds, the player's Team never moves; within 120 s the opponent has dealt a blow on each.
  - `Match.OpponentRepeatsItself`: the same seed and Teams run twice for 60 s give every Character the same position within 1 cm and the same Group health.
- [ ] **Step 2: Run Match.** Expected: compile failure.
- [ ] **Step 3: Implement.** If `OpponentRepeatsItself` fails, find which decision or movement step depends on something that differs between runs (superpowers:systematic-debugging); do not widen the tolerance.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: matches are played against the computer opponent`.

### Task 5: Watch it, document it, hand it over

**Files:** Modify `docs/architecture.md`, `docs/code-map.md`, `docs/development-workflow.md`, `docs/current-state.md`, `docs/game-rules.md` (the rule that the enemy stands its ground), `docs/game-design.md`, `docs/roadmap.md`.

- [ ] **Step 1:** `scripts/ue shot -SandboxTeam=Elves:Guards,Warriors,Brute -SandboxOpponent -SandboxSeed=1 -SandboxRevealAll` at two different delays (see `docs/development-workflow.md` for the delay flag). Look at both: the opponent has left its Start area, in march order. Fix what looks wrong before going on.
- [ ] **Step 2:** Update the documents. Include the known weaknesses from the design, and that the opponent plans paths without your standing Characters as obstacles (only two-player work changes that).
- [ ] **Step 3:** Run everything and the grouped `-DisableAdaptiveUnity` build from `docs/development-workflow.md`.
- [ ] **Step 4: Commit** `docs: the computer opponent`.
- [ ] **Step 5:** Ask the owner to play three matches. The design passes when in at least one it punishes a careless move.
