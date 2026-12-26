# New Squads and New Fighting Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The game plays by the new rules: a Team built from the new Unit types fights a random enemy Team to Victory, Defeat or Draw.

**Architecture:** First the pure pieces still missing (data, target choice, random Team). Then the test blocks give way to a real enemy Team, commanded by a second `UGroupCommandComponent`, while old types still run. Then both sides switch to `FArmyTeam` with one health pool per Group, a battle component resolves blows once a second, and the old types are deleted. No translation from new stats to old combat is ever written; between Tasks 5 and 6 nobody can be hurt, which is why the branch merges only at the end.

**Tech Stack:** Unreal Engine C++ (modules `SkirmishSandbox`, `SkirmishSandboxUIGen`), Unreal automation tests, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-26-core-rules-adoption-design.md](../specs/2026-12-26-core-rules-adoption-design.md); rules in [docs/game-rules.md](../../game-rules.md).

## Global Constraints

- Use `FArmyRules` numbers, never literals, for anything a setting holds.
- Numbers: 1.5 m/s a Speed point; figures Guards 4, Warriors 3, Archers 3, Riders 2, Brute 1, Commander 1; contact 1.5 m edge to edge; higher 1.5 m; a pine within 2 m of the target or on the line; stickman Brute drawn 1.5 times; melee Defend steps out 3 m; Attack-move and bodyguards react within 8 m.
- Nothing is hidden yet; no quiet clock, arranging or moving enemy.
- Every task ends with `scripts/ue build` BUILD PASS and `scripts/ue test` passing. A test that loses its subject is rewritten to keep its intent; a test is deleted only when the behaviour it checks is removed by the spec, and the commit message names it.
- Tests use the flat arena unless they are about the map, and each new test is seen to fail first.
- Branch from dev (`git switch -c core-rules-adoption dev`), no worktrees; merge into `dev` only after Task 8, never `main`.
- Other work may be uncommitted in this checkout: stage only your own files.
- `scripts/ue build` and `test` refuse while the Unreal editor is open.

## Review Focus

- A Group's led or possessed figure when health drops: it is the last to go; control never jumps while the Group lives (Task 5).
- A target Group wiped out while ordered, picked, followed against or engaged: every holder lets go, no dangling pointer (Tasks 4, 6).
- A rematch or return to builder: no figure, projectile, order, health or result survives into the next match (Tasks 4, 7).
- A command-line Team that is invalid or over budget: ignored with a logged reason, never a half-spawned Team (Task 5).
- Commander dies on either side: the match goes on, control passes, followers stop following (Tasks 6, 7).

---

### Task 1: The missing data

**Files:** Modify `Public/ArmyRules.h`, `Private/ArmyRules.cpp`; test `Private/Tests/ArmyRulesTests.cpp`, `ArmyTeamTests.cpp`.

**Interfaces (Produces):**

```cpp
USTRUCT() struct FArmyFieldRules   // FArmyRules::Field, every member editable
{
    int32 SpeedCmPerPoint = 150;
    int32 ContactCm = 150;
    int32 HigherGroundCm = 150;
    int32 TreeNearCm = 200;
    int32 ProjectileCmPerSecond = 2500;
};
int32 ArmyFigures(EArmyRole Role);                                   // 4,3,3,2,1,1
int32 ArmySpeedCm(const FArmyStats& Stats, const FArmyFieldRules& Field);
```

- [ ] Failing tests: the five defaults; `ArmyFigures` for all six Roles; `ArmySpeedCm` of Speed 2, 3, 5 = 300, 450, 750; validation rejects each field at 0; Dwarves have `Berserkers` (Role Archers, cost 100, stats 3,3,3,2,1,3,4) and no `Archers`; the other Armies still have `Archers`; `Dwarves:Berserkers` parses.
- [ ] Implement: in the Dwarf list only, replace `Archers` with `Berserkers`. Adjust existing tests that assume identical lists.
- [ ] `scripts/ue build && scripts/ue test SkirmishSandbox.Army`; commit `Add field numbers and the Berserkers`.

### Task 2: Target choice

**Files:** Create `Public/ArmyEngage.h`, `Private/ArmyEngage.cpp`, `Private/Tests/ArmyEngageTests.cpp`.

**Interfaces (Produces):**

```cpp
// One enemy Group as seen from one Group this moment.
struct FArmyCandidate
{
    int32 Id = INDEX_NONE;
    bool bContact = false;
    bool bCanShoot = false;       // in Range and nothing solid in the way
    double AngleDegrees = 0.0;    // from the way the Group faces, 0 to 180
    double DistanceCm = 0.0;
};
struct FArmyEngagement { int32 First = INDEX_NONE; int32 Picked = INDEX_NONE; int32 Reacher = INDEX_NONE; };

// Whom to strike now, INDEX_NONE for nobody. A candidate counts if bContact or bCanShoot.
int32 ArmyChooseTarget(FArmyEngagement& Engagement, TConstArrayView<FArmyCandidate> Candidates);
// Stops at Range on an attack order: it has a Range, and Ranged at least Melee.
bool ArmyPrefersShooting(const FArmyStats& Stats);
```

Order of choice. With anyone in contact, among those in contact: Picked, else First, else the previous Reacher, else the smallest angle (then distance), remembered as Reacher; First is kept for later. With nobody in contact: Picked if it counts, else First if it counts, else the smallest angle (then distance), which becomes First. First is also set when empty at the first choice. A First that no longer counts (dead or gone) is replaced.

- [ ] Failing tests, one assertion each: nothing gives INDEX_NONE; first engaged is kept when a nearer-angle enemy appears; two arriving together take the smaller angle; contact interrupts shooting and First returns when contact ends; a Reacher is kept over a second reacher; Picked beats First; Picked out of reach falls back and is taken again later; Picked far but another in contact takes the other; First gone (absent from candidates) is replaced; `ArmyPrefersShooting` true for Berserkers (3/3), Archers (M1 R4), false for the Dwarf Commander (M4 R2) and Warriors.
- [ ] Implement, build, test, commit `Choose targets under the new rules`.

### Task 3: A random enemy Team

**Files:** Modify `Public/ArmyTeam.h`, `Private/ArmyTeam.cpp`; test `ArmyTeamTests.cpp`.

**Produces:** `FArmyTeam ArmyRandomTeam(const FArmyRules& Rules, FRandomStream& Stream);`

- [ ] Failing tests over 200 seeds: `Validate` passes; no Unit type is affordable with a slot free; the same seed gives the same Team; all three Armies appear.
- [ ] Implement: random Army, then buy a random one of the Unit types that `CheckAdd` allows until none does. Commit `Draw a random enemy Team`.

### Task 4: A real enemy Team replaces the blocks

Old Unit types and old combat still run; the enemy spawns a copy of the player's Team at the far start zone, all on Defend.

**Files:** delete `SandboxEnemy.h/.cpp`; modify `SandboxDummy`, `GroupCommandComponent`, `GroupOrders.h`, `SandboxController`, `SandboxOrders.cpp`, `SandboxGameMode`, `SandboxProjectile`, `SandboxHUD`, `UI/SandboxHudState`, `UI/SandboxHudWidgets`, `SandboxMenu`, `UI/SandboxBuilderWidget`, `UI/SandboxMenuWidgets`, `SandboxUIGenLibrary.cpp` (drop the enemy picker), `SandboxDebug`, `SkirmishRules` (drop enemy fields), `Config/DefaultGame.ini`; tests and `Tests/SandboxOrderTestHelpers.h`.

**Interfaces (Produces):**

```cpp
// ASandboxDummy
void SetSide(int32 InSide);              // 0 the player, 1 the enemy
int32 GetSide() const;
bool IsHostileTo(const ASandboxDummy& Other) const;
float DistanceToSurface2D(const FVector& From) const;
// ASandboxController
UGroupCommandComponent* GetEnemyCommands() const;
// UGroupCommandComponent: with bFollowCommander false every Group starts on Defend
void SetCharacters(const TArray<ASandboxDummy*>& InCharacters, bool bFollowCommander = true);
// FGroupOrder::Target and every former ASandboxEnemy pointer: TWeakObjectPtr<ASandboxDummy>, meaning that figure's Group.
```

An order on a Group moves to another living figure of it when the named one falls, and ends when none is left. Projectiles and sight ignore figures of their own side as before. Enemy figures show the enemy bar colour. The test helper `SpawnEnemy(Sandbox, At, HitPoints)` returns a one-figure side-1 Group that does not fight unless told to.

- [ ] Failing tests: a match has two Teams with equal Group counts, the enemy in the far start zone on Defend; a unit shoots a hostile figure and never a friend; an attack order survives the death of the named figure and ends with the Group; return to builder and a second start leave exactly two Teams.
- [ ] Implement; migrate every block-based test (`Anim`, `Command`, `Hud`, `MapPlay`, `Menu`, `MoveOrder`, `Recipient`, `SandboxPlay`). Enemy-state tests (patrol, hunt, mix) are deleted with the behaviour.
- [ ] Build, full test, commit `Replace the test blocks with a real enemy Team`.

### Task 5: Both sides field the new squads

Old attacking is removed here; nothing deals damage until Task 6.

**Files:** modify `SandboxController`, `SandboxGameMode`, `SandboxDummy`, `GroupCommandComponent`, `SkirmishFormation` users, `SandboxCamera` users, `UI/SandboxBuilderWidget`, `UI/SandboxHudState`, `UI/SandboxHudWidgets`, `SandboxUIGenLibrary.cpp`, `Content/UI/WBP_Builder*` (the script only creates missing widgets: delete the changed ones, then `scripts/ue py scripts/create_hud_assets.py`), `scripts/lib/cmd_run.sh`, `cmd_shot.sh`; tests.

**Interfaces (Produces):**

```cpp
// ASandboxController
const FArmyTeam& GetTeam() const;  void SetTeam(const FArmyTeam&);
bool BuilderAdd(FName Unit);       bool BuilderRemove(FName Unit);
// ASandboxGameMode
void SpawnTeams(ASandboxController* Controller, const FArmyTeam& Player, const FArmyTeam& Enemy);
// ASandboxDummy: movement and look only
void ApplyUnit(const FArmyUnitType& Unit, const FArmyFieldRules& Field);
// UGroupCommandComponent
const FArmyUnitType* GetUnit(int32 Group) const;
int32 GetHealth(int32 Group) const;  int32 GetMaxHealth(int32 Group) const;
void DamageGroup(int32 Group, int32 Damage);   // drops figures as health falls
```

A Group has `ArmyFigures(Role)` figures; `ceil(Health / MaxHealth * Figures)` stay standing, removed from the back of the formation, never the anchor or the possessed figure while another is left. The Berserker class is used for the Unit type `Berserkers`; the stickman Brute is scaled 1.5. `-SandboxTeam=` and `-SandboxEnemyTeam=` use `FArmyTeam::Parse`; without the latter the enemy is `ArmyRandomTeam`. The builder shows the chosen Army's Unit types in a scroll list with add and remove, the Commander as a fixed line, points left out of what the Commander leaves, and keeps mouse, keyboard and pad navigation. Start is enabled when `Validate` passes, after `FArmyRules::Validate`.

- [ ] Failing tests: builder shows the Army's list and the points left (Dwarves 900, others 1,000); changing Army empties the Team; over-budget add refused; spawn has the right figure counts, speeds and Brute scale; Dwarf Berserkers use the Berserker class; `DamageGroup` removes figures at the thresholds and keeps the anchor; 0 health removes the Group and passes control; a bad command-line Team spawns the default and logs why.
- [ ] Implement; replace `SkirmishTeam`-based test spawning in `SpawnSpread` with `FArmyTeam` text. Tests of old damage numbers move to Task 6's subject or are removed.
- [ ] Build, full test, commit `Field the new squads`.

### Task 6: Blows

**Files:** create `Public/ArmyBattleComponent.h`, `Private/ArmyBattleComponent.cpp`, `Private/Tests/ArmyBattleTests.cpp`; modify `SandboxController`, `SandboxDummy` (approach, face, animate), `GroupCommandComponent` (pick, bodyguards, leaving a fight, attack-move), `SandboxOrders.cpp` (click picks), `SandboxProjectile` (picture only), the map's pine collision (`MapMeshComponent`/`GeneratedMap`: block walking, not sight).

**Interfaces:** consumes Tasks 2 and 5, `ArmyResolveBlows`, `ArmySideOf`, `ArmyRangeCm`. Produces:

```cpp
// On the controller; resolves every Group of both sides once per Rules.Combat.SecondsPerBlow.
class UArmyBattleComponent : public UActorComponent
{
    void SetSides(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy);
    void Pick(int32 PlayerGroup, int32 EnemyGroup);
    int32 GetTarget(int32 Side, int32 Group) const;   // whom it struck last, INDEX_NONE
};
```

Each tick, per living Group that stands still: candidates from the other side; contact from the nearest figures, edge to edge; `bCanShoot` when within Range and a line trace ignoring figures finds nothing (pines do not block); trees from the map's pines; higher from ground height; side from the struck Group's facing, which turns to its first target. Hold fire suppresses blows except in contact. All blows resolve together through `ArmyResolveBlows`, then `DamageGroup`; each striking figure plays its swing or throw. Attack orders walk until contact, or until within Range when `ArmyPrefersShooting`. A click on an enemy calls `Pick`; followers of the Commander join `GetTarget` of the Commander; a Group left while it has a pick is ordered to attack it. A Group on Follow or Attack-move that is reached stops until that enemy dies or leaves, then carries on; on Move or Scout it keeps going.

- [ ] Failing world tests: two basic Warrior Groups in contact die together after 30 blows and not after 29; a moving Group strikes nothing; a rear attack does 36 and a side attack 35; Archers reached do 7 and go back to shooting; a wall blocks a shot, a pine cuts it to 21 (generated map or placed tree); a pick is struck when in reach and others meanwhile; followers join the Commander's target within 8 m; hold fire shoots nothing but still fights in contact; a reached follower stops, fights and then rejoins, while a Group on Move does not stop.
- [ ] Implement, build, full test, commit `Resolve blows in the match`.

### Task 7: Winning, losing, giving up

**Files:** modify `SandboxController`, `SandboxMenu`, `UI/SandboxMenuWidgets`, `SandboxUIGenLibrary.cpp` (result panel, Give up button; delete and regenerate the changed widgets as in Task 5); tests `MenuTests.cpp`.

**Produces:** `EArmyOutcome ASandboxController::GetOutcome() const; void GiveUp();` with `ESandboxStep::Result`.

After each resolved moment `ArmyOutcomeOf(living player Groups, living enemy Groups)`; anything but Ongoing opens the result screen (Victory, Defeat, Draw) with Rematch (the player's Team again, a new random enemy unless `-SandboxEnemyTeam=` names one, and a new map) and Main menu, and match input stops. Give up in the match menu is a Defeat.

- [ ] Failing tests: Victory, Defeat and a same-tick Draw; give up; rematch starts clean with full health and `Ongoing`; no result during the builder.
- [ ] Implement, build, full test, commit `End the match with a result`.

### Task 8: Remove the old, record the new

**Files:** delete `SkirmishRules.*`, `SkirmishTeam.*`, `SkirmishTeamSettings.*`, `Tests/SkirmishTeamTests.cpp`, `Config/DefaultGame.ini` sections for them; update `docs/current-state.md`, `architecture.md`, `game-design.md`, `controls-and-camera.md`, `CONTEXT.md` (old Unit types note).

- [ ] Delete and fix what still refers to them (`ESandboxArmy` stays). `grep -rn "FSkirmishRules\|FSkirmishTeam\|ESkirmishSelectionType\|ASandboxEnemy" Source scripts` returns nothing.
- [ ] `scripts/ue build && scripts/ue test`: all pass. `scripts/ue run` then `scripts/ue shot` for the builder, a match and a result, and look at each image.
- [ ] Docs record only what was seen. Commit, then `git switch dev && git merge core-rules-adoption`.
