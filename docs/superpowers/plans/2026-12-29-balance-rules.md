# Balance Rules Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Tune units and Armies from Project Settings > Army Rules without recompiling: new distances and speeds, a Rate of fire stat, and one list of special rules any Army, Role or Unit type can use.

**Architecture:** The rules stay data in `FArmyRules`. Pure functions in `Army` total an effect for a unit and turn its ratings into numbers. Each figure keeps those numbers in its `FSkirmishReach`, which movement, sight, attack, HUD and battle read. The battle gives each Group its own timer, counted in 0.05 s steps.

**Tech Stack:** Unreal Engine 5.9 C++, `UDeveloperSettings`, Unreal automation tests, `scripts/ue`.

**Spec:** [Balance rules](../specs/2026-12-29-balance-rules-design.md)

## Global Constraints

- Range 5 m and Sight 6 m per point. Speed by rating: 200, 400, 600, 1000, 1250 cm/s. Contact stays 150 cm.
- Seconds between blows by rating: 1.5, 1.25, 1.0, 0.85, 0.7. One step is 0.05 s; round to the nearest step, at least 1.
- Amounts of one effect add. The totals of damage dealt and of damage taken are each held to -90..+200 and multiply with the existing factors. Whole numbers, rounded once, half up, minimum 1.
- `DamagePerPoint` is at most 1000, so the 64-bit product cannot overflow.
- The rule list has at most 64 rows: a row's index is its bit in a Group's `Help` mask.
- No code outside `Army` tests for a Role or an Army to give a bonus.
- No luck. Equal Groups that meet still fall together.
- Follow `/ponytail:ponytail`. Close the editor before building. Work on `dev`, no worktrees, no push. Commits are signed through 1Password: if one times out, stop and ask, never bypass signing.
- After each task: `scripts/ue build && scripts/ue test --changed`. The full `scripts/ue test` runs once, in Task 8.
- Add each new file's row to `docs/code-map.md` in the task that creates it.

## Review Focus

- A slow frame or a hitch: no Group gets extra blows, and the fight ends the same at 20, 30 and 60 frames a second (Task 4).
- A Group stepping in and out of contact to strike more often: its wait still runs (Task 4).
- An owner of a nearby rule dies while helping: the help ends, and speed goes back to normal (Task 6).
- A Brute at the edge of water inside brush: water wins (Task 5).
- Someone deletes every special rule, or leaves a table one value short: no crash, and a warning for the short table (Tasks 1 and 2).

## File Structure

| File | Job |
| --- | --- |
| `Army/ArmyRules.h/.cpp` (modify) | The stat, the tables, `FArmySpecialRule`, the starting list, validation |
| `Army/ArmySpecialRules.h/.cpp` (create) | Who a rule fits, the total of an effect, a unit's numbers |
| `Combat/SkirmishNearbyRulesComponent.h/.cpp` (create) | Which friendly Groups are helped by nearby rules |
| `Army/Tests/ArmySpecialRulesTests.cpp`, `Combat/Tests/BlowTimerTests.cpp`, `Combat/Tests/NearbyRulesTests.cpp` (create) | Tests |

---

### Task 1: The rule list and its totals

**Files:**
- Modify: `Army/ArmyRules.h`, `Army/ArmyRules.cpp`, `TestSupport/SkirmishTestWorld.h`
- Create: `Army/ArmySpecialRules.h`, `Army/ArmySpecialRules.cpp`
- Test: `Army/Tests/ArmySpecialRulesTests.cpp`

**Interfaces:**
- Produces, in `ArmyRules.h`:

```cpp
UENUM() enum class EArmyRuleArmy : uint8 { Any, Dwarves, OrcsAndGoblins, Elves };
UENUM() enum class EArmyRuleRole : uint8 { Any, Guards, Warriors, Archers, Riders, Brute, Commander };
UENUM() enum class EArmyRuleAttack : uint8 { Any, Melee, Shooting };
UENUM() enum class EArmyRuleEffect : uint8 { DamageDealt, DamageTaken, SightPerPoint, RangePerPoint, Speed, RateOfFire, IgnoresSlowGround };

USTRUCT()
struct FArmySpecialRule   // every member UPROPERTY(EditAnywhere)
{
    EArmyRuleArmy Army = EArmyRuleArmy::Any;
    EArmyRuleRole Role = EArmyRuleRole::Any;
    FName Unit;                                   // none: any
    EArmyRuleRole Against = EArmyRuleRole::Any;   // damage only
    EArmyRuleAttack When = EArmyRuleAttack::Any;  // damage only
    EArmyRuleEffect Effect = EArmyRuleEffect::DamageDealt;
    int32 Amount = 0;                             // percent, or cm per point
    int32 NearbyMetres = 0;                       // above 0: helps other friendly Groups this near
};
// in FArmyRules:
TArray<FArmySpecialRule> SpecialRules;
```

- Produces, in `ArmySpecialRules.h`:

```cpp
// Who a unit is to the rules, and which nearby rules help it now (bit = row in SpecialRules).
struct FArmyWho { ESkirmishArmy Army; EArmyRole Role; FName Unit; uint64 Help = 0; };

// The sum of the rules with this Effect that count for Who. Against and Attack matter to damage only.
int32 ArmyRuleTotal(const FArmyRules& Rules, const FArmyWho& Who, EArmyRuleEffect Effect,
    EArmyRole Against = EArmyRole::Guards, EArmyRuleAttack Attack = EArmyRuleAttack::Any);
bool ArmyIgnoresSlowGround(const FArmyRules& Rules, const FArmyWho& Who);
// The nearby rules Owner has that reach a friend GapCm away.
uint64 ArmyHelpFrom(const FArmyRules& Rules, const FArmyWho& Owner, double GapCm);
```

A row with `NearbyMetres == 0` counts if it fits Who. A row above 0 counts only if its bit is in `Who.Help`. Percent totals are held to -90..+200; centimetre totals are not.

- [ ] **Step 1: Write the failing tests** `SkirmishSandbox.Army.SpecialRules.*`, with `Who(Role, Army = Dwarves)` as a local helper and `Dealt(A, B, Attack)` for the damage-dealt total:

```cpp
// Matchups
TestEqual(TEXT("guards on riders"), Dealt(R::Guards, R::Riders, Melee), 15);
TestEqual(TEXT("riders on guards"), Dealt(R::Riders, R::Guards, Melee), -15);
TestEqual(TEXT("warriors on guards"), Dealt(R::Warriors, R::Guards, Melee), 15);
TestEqual(TEXT("brute on guards"), Dealt(R::Brute, R::Guards, Melee), 15);
TestEqual(TEXT("archers shoot warriors"), Dealt(R::Archers, R::Warriors, Shooting), 15);
TestEqual(TEXT("archers in melee"), Dealt(R::Archers, R::Warriors, Melee), 0);
TestEqual(TEXT("riders on archers"), Dealt(R::Riders, R::Archers, Melee), 0);
TestEqual(TEXT("archers take more in melee"), ArmyRuleTotal(Rules, Who(R::Archers), DamageTaken, R::Riders, Melee), 15);
TestEqual(TEXT("and not from shots"), ArmyRuleTotal(Rules, Who(R::Archers), DamageTaken, R::Archers, Shooting), 0);
TestTrue(TEXT("brutes wade"), ArmyIgnoresSlowGround(Rules, Who(R::Brute)));
TestEqual(TEXT("elves see"), ArmyRuleTotal(Rules, Who(R::Guards, ESkirmishArmy::Elves), SightPerPoint), 30);
TestEqual(TEXT("dwarves do not"), ArmyRuleTotal(Rules, Who(R::Guards), SightPerPoint), 0);
```

  - `AnyoneCanHaveOne`: a row for Role Commander, `DamageTaken`, -10 gives -10 for the Commander and 0 for Warriors; a row for Unit `Marksmen` counts for Marksmen and not for `Archers`.
  - `AddAndHold`: two +15 rows give 30; rows of -80 and -80 give -90; +150 and +150 give 200; an empty list gives 0.
  - `Nearby`: a 10 m row on the Commander: `ArmyHelpFrom` has its bit at 1000 cm and not at 1001; it does not count for the Commander itself; it counts once for a unit with the bit.
  - `BadRows` (validation fails): an unknown Unit id; `Against` or `When` set on Speed; a percent outside -90..200; centimetres outside -1000..1000; `NearbyMetres` outside 0..200; 65 rows; `DamagePerPoint` 1001. An empty list is valid.
- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, the new names are unknown.
- [ ] **Step 3: Implement.** Fill `SpecialRules` in `FArmyRules::FArmyRules()` with the 11 rows of the spec's "Starting rules", in that order. In `FTestNumbers`, add `Rules.SpecialRules.Reset();` so behaviour tests stay about behaviour.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: all pass.
- [ ] **Step 5:** Run the global check, then commit `feat(army): one list of special rules for any Army, Role or Unit type`.

---

### Task 2: Distances, speeds and the Rate of fire stat

**Files:**
- Modify: `Army/ArmyRules.h/.cpp`, `Army/ArmySpecialRules.h/.cpp`, `Characters/SkirmishCharacter.h/.cpp`, `Sight/SkirmishSight.h/.cpp`, `Sight/SkirmishSightComponent.cpp`, `Combat/SkirmishBattleComponent.cpp`, `UI/SkirmishHudState.cpp`, `UI/SkirmishBuilderDetails.h/.cpp`, `UI/SkirmishBuilderWidget.cpp`, `TestSupport/SkirmishTestWorld.h`
- Test: `Army/Tests/ArmyRulesTests.cpp`, `Army/Tests/ArmySpecialRulesTests.cpp`, `Sight/Tests/SkirmishSightTests.cpp`, `UI/Tests/BuilderTests.cpp`, `Characters/Tests/SkirmishNetFigureTests.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces:

```cpp
// FArmyStats, last member, so existing seven-number initialisers still work:
int32 RateOfFire = 3;
// FArmyCombatRules:
TArray<float> SecondsBetweenBlows = { 1.5f, 1.25f, 1.f, .85f, .7f };
// FArmyFieldRules, replacing SpeedCmPerPoint:
TArray<int32> SpeedCm = { 200, 400, 600, 1000, 1250 };

// ArmySpecialRules.h
constexpr double ArmyStepSeconds = 0.05;
struct FArmyNumbers { int32 SpeedCm = 0; double RangeCm = 0, SightCm = 0; int32 BlowSteps = 20; bool bIgnoresSlow = false; };
// A unit's ratings as the game plays them, its special rules included.
FArmyNumbers ArmyNumbersOf(const FArmyStats& Stats, const FArmyWho& Who, const FArmyRules& Rules);

// Changed: the open-ground distance comes in ready.
double SkirmishSpotCm(double SightCm, bool bTrees, bool bObserverHigher, const FArmySightRules& Rules);
bool SkirmishSpots(double SightCm, const FSkirmishSightContext& Context, const FArmySightRules& Rules);

// FSkirmishReach gains:
int32 BlowSteps = 20;
bool bIgnoresSlow = false;
// ASkirmishCharacter gains:
FArmyWho GetWho() const;   // NetArmy, Unit.Role, Unit.Id, Help (0 until Task 6)
// FSkirmishUnitFacts gains, and UnitFacts takes the Army:
double BlowSeconds = 1.0;
FSkirmishUnitFacts UnitFacts(const FArmyUnitType& Unit, ESkirmishArmy Army, const FArmyRules& Rules);
```

- Removes: `ArmySpeedCm`, `SkirmishRangeCm`, `SpeedCmPerPoint`. `SecondsPerBlow` stays until Task 4.

- [ ] **Step 1: Write the failing tests.**
  - `DefaultsMatchTheSpec`: sight 6, range 5, both tables value by value, and the Rate of fire of every Unit type and Commander from the spec's table (Elites as their basic type; Elf Archers 3).
  - `Numbers`:

```cpp
// rating -> speed, range, sight, steps, for a Dwarf Warrior with every rating set to it
const int32 Speed[] = { 200, 400, 600, 1000, 1250 }, Steps[] = { 30, 25, 20, 17, 14 };
TestEqual(TEXT("range"), N.RangeCm, 500.0 * Rating);
TestEqual(TEXT("sight"), N.SightCm, 600.0 * Rating);
// rules applied
TestEqual(TEXT("elf sight 4"), ElfSight4.SightCm, 2520.0);
TestEqual(TEXT("+25% rate of fire"), Faster.BlowSteps, 16);
TestEqual(TEXT("+10% speed at 3"), Quicker.SpeedCm, 660);
TestEqual(TEXT("a range rule gives no weapon to a unit without one"), Unarmed.RangeCm, 0.0);
```

  - `BadRules` additions: either table with 4 values, with 6, or with a 0; Rate of fire 0 or 6. `ArmyNumbersOf` on a table with 4 values and rating 5 uses the last value; on an empty table, 1 cm/s and 20 steps.
  - `Facts` in `BuilderTests`: Gate Wardens 4 m/s, 12 m sight, 1.25 s; Marksmen "Shoots 25 m but sees 12 m: a spotter helps."; Pathfinders range 20, sight 30; Berserkers range 10, 0.85 s.
- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement.** `ReachOf` in `SkirmishCharacter.cpp` takes the `FArmyWho` and fills everything from `ArmyNumbersOf`. Add a private `RefreshReach()` that redoes `Reach` and calls `Mover->SetSpeed`; `ApplyUnit` and `SetNetIdentity` call it, since either may come first. `AnySpots`, `FScoutEye`, the battle's `RangeCm` and `BuildForecast` read `GetReach()` of the figure in place of the stats. The builder's detail text pairs `"{0} s a blow"` with the defense line and moves melee to the shot's line, so the panel keeps its four lines.
- [ ] **Step 4:** Pin the old numbers in `FTestNumbers`, so behaviour tests keep their distances: `Rules.Field.SpeedCm = { 150, 300, 450, 600, 750 }` and `Rules.Combat.SecondsBetweenBlows` five times 1. Give the pure sight tests a local helper that turns their stats into centimetres.
- [ ] **Step 5:** `scripts/ue build && scripts/ue test --changed`. Expected: all pass. Fix a test that read a shipped number by updating the number, not the code.
- [ ] **Step 6:** Commit `feat(army): new range, sight and speed scales and a Rate of fire stat`.

---

### Task 3: Special rules in damage

**Files:**
- Modify: `Combat/SkirmishCombat.h/.cpp`, `Combat/SkirmishForecast.h/.cpp`, `Combat/SkirmishBattleComponent.cpp`, `UI/SkirmishHudState.cpp`
- Test: `Combat/Tests/SkirmishCombatTests.cpp`, `Combat/Tests/ForecastTests.cpp`, `Combat/Tests/SkirmishBattleTests.cpp`

**Interfaces:**
- Consumes: `FArmyWho`, `ArmyRuleTotal`, `ASkirmishCharacter::GetWho()`.
- Produces:

```cpp
struct FSkirmishBonus { int32 Dealt = 0, Taken = 0; };   // percent
FSkirmishBonus SkirmishBonusFor(const FArmyRules& Rules, const FArmyWho& Attacker, const FArmyWho& Target, bool bContact);
int32 SkirmishBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target, const FSkirmishBlowContext& Context,
    const FArmyCombatRules& Rules, FSkirmishBonus Bonus = {});
// FSkirmishBlow gains: FSkirmishBonus Bonus;

// The forecast takes one of these for each side.
struct FSkirmishForecastSide { FArmyStats Stats; int32 Health = 0; FSkirmishBlowContext Blow; FSkirmishBonus Bonus; int32 BlowSteps = 20; };
FSkirmishForecast SkirmishForecastFight(const FSkirmishForecastSide& Mine, const FSkirmishForecastSide& Theirs, const FArmyCombatRules& Rules);
```

- [ ] **Step 1: Write the failing tests** `Combat.SpecialRules` with the shipped `FArmyRules`, from the front on level ground:

| Attacker | Target | Attack | Damage |
| --- | --- | --- | --- |
| Guards | Riders | melee | 41 |
| Riders | Guards | melee | 19 |
| Warriors | Guards | melee | 35 |
| Orc Archers | Warriors | shot | 48 |
| Warriors | Orc Archers | melee | 62 |
| Brute | Orc Archers | melee | 78 |
| Warriors | Warriors | melee | 42 |

  - `NoOverflow`: rating 5, `DamagePerPoint` 1000, side and height 1000%, both bonuses 200, no Defense gives 5,445,000.
  - In `SkirmishBattleTests`: restore the shipped rule list for one test, field Warriors against Guards, `Resolve()` once, and check that the health lost equals `SkirmishBlowDamage` with the bonus and differs from it without.
  - Port the forecast tests to the new struct with unchanged expectations.
- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement.** `SkirmishBlowDamage` multiplies by `(100 + Dealt) * (100 + Taken)` and widens `Den` by 10,000. The battle fills `Bonus` as it builds `Blows`, and uses it again for the reported damage.
- [ ] **Step 4:** Run the global check. Expected: all pass.
- [ ] **Step 5:** Commit `feat(combat): special rules change damage and the forecast`.

---

### Task 4: Each Group strikes at its own rate

**Files:**
- Modify: `Combat/SkirmishBattleComponent.h/.cpp`, `Combat/SkirmishForecast.cpp`, `Characters/SkirmishCharacter.cpp` (`MulticastStrikes`), `UI/SkirmishHudState.cpp` (`ReadFight`), `Army/ArmyRules.h/.cpp` (remove `SecondsPerBlow`)
- Test: `Combat/Tests/BlowTimerTests.cpp`, `Combat/Tests/ForecastTests.cpp`, `Combat/Tests/SkirmishBattleTests.cpp`

**Interfaces:**
- Consumes: `FSkirmishReach::BlowSteps`, `ArmyStepSeconds`.
- Produces: `Resolve()` still strikes once with every Group that can, timers untouched (tests use it). `Advance` calls a private `ResolveStep(int64 Step)`. `FGroupFight` gains `int64 ReadyAt = 0`.

The timer, which the signatures do not settle:

```cpp
Clock += DeltaSeconds;
const int64 Now = FMath::FloorToInt64(Clock / ArmyStepSeconds + 1e-4);
// shortcut: after a hitch the missed steps are dropped, so nobody strikes twice in one frame.
if (Now - LastStep > 5) { LastStep = Now - 1; }
while (LastStep < Now) { ResolveStep(++LastStep); }
// In ResolveStep, a Group looks for a target only if ReadyAt <= Step. One that strikes: ReadyAt = Step + BlowSteps.
```

A Group on the move or passive still drops its engagement every step. One that is waiting keeps its engagement, so it goes on facing its enemy. A step with no Group ready returns before gathering trees.

- [ ] **Step 1: Write the failing tests** `Combat.BlowTimer.*`. Each sets the shipped `SecondsBetweenBlows`, then gives the figures their Unit type again so they take it:
  - `OwnRate`: rating 5 against rating 1, 5.5 s: 8 blows and 4 blows.
  - `SameAtAnyFrameRate`: the same fight advanced by 1/60, 1/30 and 1/20 s for 6 s leaves the same health on both sides.
  - `Hitch`: one `Advance(3.f)` lands exactly one blow a Group.
  - `NoResetByLeaving`: a Group strikes, is given a velocity for 0.3 s, stops: the next blow comes one full interval after the first.
  - `ReadyStrikesAtOnce`: idle for 5 s, then an enemy is put in contact: the first blow lands within 0.1 s, and only one.
  - `EqualFallTogether`: equal Warriors at rating 4 are both gone in the same frame.
  - Forecast: Warriors at 14 steps against Warriors at 20, 840 health each: Win, not barely. Equal steps: BothFall. A loop that strikes by the two step counts agrees on the winner and the health left.
- [ ] **Step 2:** `scripts/ue build && scripts/ue test SkirmishSandbox.Combat`. Expected: the new tests FAIL.
- [ ] **Step 3: Implement.** In the forecast, side X needs `n` blows and is done at step `(n - 1) * BlowSteps`; the earlier one wins, equal steps are BothFall, and the winner has taken `EndStep / TheirSteps + 1` blows. `MulticastStrikes` fits the swing to `Reach.BlowSteps * ArmyStepSeconds`, and `ReadFight` looks back 1.5 times that for the Group. Remove `SecondsPerBlow` and its test lines.
- [ ] **Step 4:** Update `OneBlowASecond` to six blows in five and a half seconds, because a ready Group no longer waits for the first. Adjust other tick-counting tests only where that first blow explains the difference.
- [ ] **Step 5:** Run the global check. Expected: all pass.
- [ ] **Step 6:** Commit `feat(combat): each Group strikes at its own rate of fire`.

---

### Task 5: Ignoring slow ground

**Files:**
- Modify: `Map/MapPath.h/.cpp`, `Map/GeneratedMap.h/.cpp`, `Movement/SkirmishMoveComponent.h/.cpp`, `Movement/SkirmishPlacement.h/.cpp`, `Characters/SkirmishCharacter.cpp`, `Player/SkirmishOrderInputComponent.cpp`
- Test: `Map/Tests/MapPlanTests.cpp`, `Movement/Tests/MapMovementTests.cpp`, `Movement/Tests/PlacementTests.cpp`

**Interfaces:**
- Produces:

```cpp
FMapPathfinder(const FMapPlan& Plan, float SlowSpeedFactor, bool bIgnoresSlow = false);   // water still costs
const FMapPathfinder& AGeneratedMap::GetPathfinder(int32 Side = 0, bool bIgnoresSlow = false) const;
float AGeneratedMap::SpeedFactorAt(const FVector& P, bool bIgnoresSlow = false) const;
bool USkirmishMoveComponent::bIgnoresSlow = false;   // told to it by the owner, as Side is
bool FPlacementGroup::bIgnoresSlow = false;
const FMapPathfinder* FPlacementWorld::FreePaths = nullptr;   // for Groups that ignore slow ground
```

- [ ] **Step 1: Write the failing tests.**
  - `MapPlanTests`: across a band of `Cell_Slow` with a way round, the normal finder goes round and the new one straight; across `Cell_Water` both go round.
  - `MapMovementTests`: `SpeedFactorAt` with `true` gives 1 in brush, 0.5 in water, and 0.5 on a cell with both flags. A Brute given the shipped rules walks at full speed in brush; Guards at half.
  - `PlacementTests`: a spot in brush is `Penalty` for a normal Group and `Valid` for one that ignores it; in water it is `Penalty` for both.
- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement.** The finder keeps which flags are slow in a member that `IsSlow` tests. The map holds two finders per side, and `SetBlocks` and `ResetBlocks` reach all four; their grids are only built when asked for. `RefreshReach` sets the mover's flag, and `SteerPoint` picks its finder by it. The preview's cache key includes the Groups' flag.
- [ ] **Step 4:** Run the global check. Expected: all pass.
- [ ] **Step 5:** Commit `feat(movement): units that ignore slow ground, except water`.

---

### Task 6: Nearby rules

**Files:**
- Create: `Combat/SkirmishNearbyRulesComponent.h/.cpp`
- Modify: `Characters/SkirmishCharacter.h/.cpp`, `Match/SkirmishMatchComponent.h/.cpp`, `Game/SkirmishGameState.h/.cpp`
- Test: `Combat/Tests/NearbyRulesTests.cpp`, `Characters/Tests/SkirmishNetFigureTests.cpp`

**Interfaces:**
- Consumes: `ArmyHelpFrom`, `SkirmishGapCm`.
- Produces:

```cpp
// On the game state. Four times a second, on the host: which nearby rules help each Group.
class USkirmishNearbyRulesComponent : public UActorComponent
{
    void SetSides(USkirmishRosterComponent* First, USkirmishRosterComponent* Second);   // refreshes at once
    void Advance(float DeltaSeconds);
    void Refresh();
};
// ASkirmishCharacter: replicated, OnRep and SetHelp both call RefreshReach.
void SetHelp(uint64 InHelp);
```

`USkirmishMatchComponent::Setup` takes the component as its last argument, hands it both rosters in `SetSides`, and calls `Advance` just before the battle's.

- [ ] **Step 1: Write the failing tests** `Combat.NearbyRules.*`, with one rule on the Commander, 10 m:
  - `HelpsNear`: +50% speed: a Group with an edge 9 m away is faster after `Refresh()`; at 11 m it is not; the Commander is not; an enemy beside it is not.
  - `EndsWithItsOwner`: the owner falls: speed is back to normal after the next refresh.
  - `CountsOnce`: two Groups own the same row: +50%, not +100%. Two different rows: both.
  - `Damage`: +50% damage dealt raises the damage of a helped Group's next blow.
  - `SkirmishNetFigureTests`: `Help` is replicated, and a copy that receives it has the same speed as the host's figure.
- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement.** For each living Group, OR together `ArmyHelpFrom` of every other living Group of its side at the gap between their nearest figures. With no nearby rule in the list, every mask is 0 and no gap is measured.
- [ ] **Step 4:** Run the global check. Expected: all pass.
- [ ] **Step 5:** Commit `feat(combat): special rules can help friendly Groups nearby`.

---

### Task 7: Two machines must have the same rules

**Files:**
- Modify: `Match/SkirmishVersusComponent.h/.cpp`, `Player/SkirmishLinkComponent.h/.cpp`, `Game/SkirmishGameMode.cpp`
- Test: `Match/Tests/MatchVersusTests.cpp`, `Player/Tests/LinkTests.cpp`

**Interfaces:**
- Produces:

```cpp
uint32 SkirmishRulesChecksum();        // Army Rules and SlowSpeedFactor of this machine
FString SkirmishRulesDifferText();     // "The two games have different balance rules."
bool USkirmishVersusComponent::CheckRules(int32 Player, uint32 Checksum);   // false: the guest is put out
const FString& USkirmishVersusComponent::GetRefusal() const;                // why the last guest was put out; cleared by the next Join
void ServerMapReady(uint32 Checksum, uint32 RulesChecksum);
```

- [ ] **Step 1: Write the failing tests.**
  - `RulesChecksum`: the same twice; different after changing one special rule's Amount, one Speed table value, or `SlowSpeedFactor`.
  - `RulesDiffer`: with a guest in Choosing, `CheckRules(1, Right)` is true and the phase stays; `CheckRules(1, Right + 1)` is false, the phase is Waiting, and `GetRefusal()` gives the text; after `Join(1)` it is empty.
  - `LinkTests`: after a refusal the host is back on the waiting screen, and its farewell text is the rules text, not "The other player left."
- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement.** The checksum is `FCrc::StrCrc32` of `FArmyRules::StaticStruct()->ExportText`, with the factor appended. Rules are checked before the map. The refusal is set before `Leave(1)`: the kick message and the host's farewell both use it when it is not empty.
- [ ] **Step 4:** Run the global check. Expected: all pass.
- [ ] **Step 5:** Commit `feat(match): refuse a guest whose balance rules differ`.

---

### Task 8: Whole check and documents

**Files:**
- Modify: `docs/game-rules.md`, `docs/game-design.md`, `docs/architecture.md`, `docs/code-map.md`, `docs/decisions.md`, `docs/current-state.md`, `docs/development-workflow.md` (play check step 8: a Group strikes at its own rate)

- [ ] **Step 1:** Build as committed code is built: the `Build.sh` command in `docs/development-workflow.md` with `-DisableAdaptiveUnity`. Expected: success.
- [ ] **Step 2:** `scripts/ue test`. Expected: all pass, and every listed test ran.
- [ ] **Step 3:** `scripts/ue net 240`. Expected: pass. Compare the traffic with the last result in `docs/current-state.md`.
- [ ] **Step 4:** Take sandbox shots with range circles: Marksmen (25 m weapon outside 12 m view) and a Brute on the course. Look at each picture.
- [ ] **Step 5:** Change one number in Project Settings, start a match without building, and confirm it took effect. Put it back, and check that `Config/DefaultGame.ini` has no leftover change.
- [ ] **Step 6:** Update the documents. `game-rules.md` gets the new scales, the Rate of fire column, the matchups and the special rules; `development-workflow.md` or `game-design.md` gets a short "how to change the balance" with one example row. Record what was observed, and list the owner's hand checks from the spec as still open.
- [ ] **Step 7:** Commit `docs: balance rules, rate of fire and special rules`. Report any touched source file over 600 lines.
