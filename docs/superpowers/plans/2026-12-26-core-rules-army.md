# Army Data Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The new army rules (Roles, Unit types per Army, stats, points, Army Commanders) and team composing, as tested data with no effect on the running game.

**Architecture:** Plain structs beside the current `FSkirmishRules` / `FSkirmishTeam`, which stay untouched and keep running the game. A `UDeveloperSettings` page holds the numbers, as `USkirmishTeamSettings` does today.

**Tech Stack:** Unreal Engine C++ (module `SkirmishSandbox`), Unreal automation tests, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-26-core-rules-army-design.md](../specs/2026-12-26-core-rules-army-design.md)

## Global Constraints

- Do not change `SkirmishRules.*`, `SkirmishTeam.*` or any current behaviour. All existing tests stay passing.
- No world, actors or UI in the new code.
- 1,200 points per Army, Commander included; a Team may spend less, never more. At most 8 Groups, the Commander being one.
- Each Army has its own list of Unit types; the three start identical. No limit on copies. No basic or elite tiers.
- Use the words in `CONTEXT.md`: Army, Team, Group, Role, Unit type.
- Seven stats in this order: Health, Melee, Ranged, Range, Defense, Speed, Sight; each 0 to 5.
- Numbers are editable in Project Settings, without code changes.
- Branch from dev (`git switch -c core-rules-army dev`), no worktrees; merge back into `dev`, never `main`. Leave the uncommitted `.claude/settings.json` and `unreal-engine-skills/` alone.
- `scripts/ue build` and `scripts/ue test` refuse while the Unreal editor is open.
- Commit messages end with the attribution line of the session.

## Review Focus

- Changing Army with Groups already bought: the Team is emptied, not carried over (Task 2).
- A settings edit that leaves an Army without a list, a Commander or one of the five Roles: rules validation says so (Task 1).
- A Team holding a Unit type id that no longer exists (renamed in settings): reported invalid, no crash (Task 2).
- An attempt to add or remove the Commander: refused (Task 2).
- Team text with an unknown Army or Unit type, a Commander id or an overspend: rejected, output empty (Task 3).

---

### Task 1: Army rules and settings

**Files:**
- Create: `Source/SkirmishSandbox/Public/ArmyRules.h`, `Private/ArmyRules.cpp`, `Public/ArmyRulesSettings.h`, `Private/ArmyRulesSettings.cpp`
- Modify: `Source/SkirmishSandbox/Public/SandboxMenu.h` (make `ESandboxArmy` a `UENUM`, adding `SandboxMenu.generated.h`)
- Test: `Source/SkirmishSandbox/Private/Tests/ArmyRulesTests.cpp`

**Interfaces (Produces):**

```cpp
UENUM() enum class EArmyRole : uint8 { Guards, Warriors, Archers, Riders, Brute, Commander };
USTRUCT() struct FArmyStats { int32 Health, Melee, Ranged, Range, Defense, Speed, Sight; };
USTRUCT() struct FArmyUnitType { FName Id; FString Name; EArmyRole Role; int32 Cost; FArmyStats Stats; };
USTRUCT() struct FArmyList
{
    ESandboxArmy Army;
    TArray<FArmyUnitType> Units;          // what can be bought; never Role Commander
    TArray<FArmyUnitType> Commanders;     // the first is the Army's Commander
};
USTRUCT() struct SKIRMISHSANDBOX_API FArmyRules
{
    int32 TotalPoints = 1200;
    int32 MaxGroups = 8;
    TArray<FArmyList> Armies;             // one per Army
    FArmyRules();                         // fills the defaults below
    const FArmyList* FindList(ESandboxArmy Army) const;
    const FArmyUnitType* FindUnit(ESandboxArmy Army, FName Id) const;     // Units only
    const FArmyUnitType* FindCommander(ESandboxArmy Army) const;
    static bool Weakens(EArmyRole Role);  // false for Brute and Commander
    bool Validate(TArray<FString>* OutProblems = nullptr) const;
};
class UArmyRulesSettings : public UDeveloperSettings  // Category "Game", section "Army Rules"
{ UPROPERTY(EditAnywhere, Config) FArmyRules Rules; static const FArmyRules& GetRules(); };
```

All struct fields are `UPROPERTY(EditAnywhere)`. `UArmyRulesSettings` follows `SkirmishTeamSettings.cpp`, including the warning on a bad edit.

**Defaults:** all three lists hold these (stats as Health/Melee/Ranged/Range/Defense/Speed/Sight):

| Id | Name | Role | Cost | Stats |
| --- | --- | --- | ---: | --- |
| `Guards` | Guards | Guards | 100 | 4/3/0/0/5/2/2 |
| `EliteGuards` | Elite Guards | Guards | 200 | 5/4/0/0/5/2/2 |
| `Warriors` | Warriors | Warriors | 100 | 3/4/0/0/3/3/2 |
| `EliteWarriors` | Elite Warriors | Warriors | 200 | 4/5/0/0/3/3/2 |
| `Archers` | Archers | Archers | 100 | 2/1/4/4/1/3/4 |
| `Marksmen` | Marksmen | Archers | 200 | 2/1/5/5/1/3/2 |
| `Pathfinders` | Pathfinders | Archers | 200 | 3/2/4/4/1/4/5 |
| `Riders` | Riders | Riders | 100 | 3/3/0/0/2/5/4 |
| `EliteRiders` | Elite Riders | Riders | 200 | 4/4/0/0/2/5/4 |
| `Brute` | Brute | Brute | 200 | 5/5/0/0/3/2/1 |
| `EliteBrute` | Elite Brute | Brute | 300 | 5/5/0/0/4/3/1 |

Commanders, each with id `Commander`:

| Army | Name | Cost | Stats |
| --- | --- | ---: | --- |
| Dwarves | Dwarf Commander | 300 | 5/4/2/2/5/2/3 |
| Orcs & Goblins | Orc Commander | 200 | 4/5/0/0/3/3/2 |
| Elves | Elf Commander | 200 | 3/3/4/4/2/4/4 |

**Validate reports:** total or max groups not positive; an Army with no list or more than one; within a list, an id that is `None`, repeated, or containing `,` `:` or a space; cost not positive; a stat outside 0 to 5, or Health or Speed below 1; a Commander Role in `Units`, or another Role in `Commanders`; a list without a Commander, or whose Commander costs the total or more; one of the five other Roles with no Unit type.

- [ ] **Step 1: Write the failing tests** (`SkirmishSandbox.Army.*`, with the same flags macro as `SkirmishTeamTests.cpp`)

```cpp
ARMY_TEST(FArmyDefaultsTest, "DefaultsMatchTheSpec")
bool FArmyDefaultsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    TestTrue(TEXT("valid"), Rules.Validate());
    TestEqual(TEXT("total"), Rules.TotalPoints, 1200);
    TestEqual(TEXT("groups"), Rules.MaxGroups, 8);
    for (const ESandboxArmy Army : { ESandboxArmy::Dwarves, ESandboxArmy::OrcsAndGoblins, ESandboxArmy::Elves })
    {
        TestEqual(TEXT("unit types"), Rules.FindList(Army)->Units.Num(), 11);
        TestEqual(TEXT("marksmen cost"), Rules.FindUnit(Army, "Marksmen")->Cost, 200);
        TestEqual(TEXT("marksmen range"), Rules.FindUnit(Army, "Marksmen")->Stats.Range, 5);
        TestEqual(TEXT("marksmen sight"), Rules.FindUnit(Army, "Marksmen")->Stats.Sight, 2);
        TestEqual(TEXT("elite brute"), Rules.FindUnit(Army, "EliteBrute")->Cost, 300);
        TestNull(TEXT("commander is not bought"), Rules.FindUnit(Army, "Commander"));
    }
    TestEqual(TEXT("dwarf commander"), Rules.FindCommander(ESandboxArmy::Dwarves)->Cost, 300);
    TestEqual(TEXT("orc commander"), Rules.FindCommander(ESandboxArmy::OrcsAndGoblins)->Cost, 200);
    TestEqual(TEXT("elf commander sight"), Rules.FindCommander(ESandboxArmy::Elves)->Stats.Sight, 4);
    TestTrue(TEXT("guards weaken"), FArmyRules::Weakens(EArmyRole::Guards));
    TestFalse(TEXT("brute does not"), FArmyRules::Weakens(EArmyRole::Brute));
    TestFalse(TEXT("commander does not"), FArmyRules::Weakens(EArmyRole::Commander));
    return true;
}

ARMY_TEST(FArmyBadRulesTest, "ValidationFindsBadEdits")
bool FArmyBadRulesTest::RunTest(const FString&)
{
    auto Fails = [this](const TCHAR* What, TFunctionRef<void(FArmyRules&)> Edit)
    {
        FArmyRules Rules;
        Edit(Rules);
        TArray<FString> Problems;
        TestFalse(What, Rules.Validate(&Problems));
        TestTrue(What, Problems.Num() > 0);
    };
    Fails(TEXT("stat over 5"), [](FArmyRules& R) { R.Armies[0].Units[0].Stats.Melee = 6; });
    Fails(TEXT("free unit"), [](FArmyRules& R) { R.Armies[0].Units[0].Cost = 0; });
    Fails(TEXT("repeated id"), [](FArmyRules& R) { R.Armies[0].Units[1].Id = R.Armies[0].Units[0].Id; });
    Fails(TEXT("no commander"), [](FArmyRules& R) { R.Armies[0].Commanders.Empty(); });
    Fails(TEXT("army without a list"), [](FArmyRules& R) { R.Armies.RemoveAt(2); });
    Fails(TEXT("role with nothing to buy"), [](FArmyRules& R)
    {
        R.Armies[0].Units.RemoveAll([](const FArmyUnitType& U) { return U.Role == EArmyRole::Riders; });
    });
    FArmyRules Changed;
    Changed.Armies[0].Units[0].Cost = 150;
    TestTrue(TEXT("a 150 price is allowed"), Changed.Validate());
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue build`. Expected: `BUILD FAIL`, `ArmyRules.h` not found.
- [ ] **Step 3:** Implement the files above.
- [ ] **Step 4:** Run `scripts/ue build` (expected `BUILD PASS`), then `scripts/ue test SkirmishSandbox.Army` (expected `TESTS PASS: 2 passed`).
- [ ] **Step 5:** Commit: `Add the new army rules data`.

### Task 2: Composing a team

**Files:**
- Create: `Source/SkirmishSandbox/Public/ArmyTeam.h`, `Private/ArmyTeam.cpp`
- Test: `Source/SkirmishSandbox/Private/Tests/ArmyTeamTests.cpp`

**Interfaces:**
- Consumes: Task 1.
- Produces:

```cpp
enum class EArmyAddResult : uint8 { Ok, UnknownUnit, NoFreeSlot, OverBudget };
USTRUCT() struct SKIRMISHSANDBOX_API FArmyTeam
{
    ESandboxArmy Army = ESandboxArmy::Dwarves;
    TArray<FName> Units;                                   // bought Unit type ids in order; never the Commander
    void SetArmy(ESandboxArmy InArmy);                     // empties Units if the Army changes
    int32 NumGroups() const;                               // Units + the Commander
    int32 Allowance(const FArmyRules&) const;              // total less Commander: the number the player sees
    int32 Spent(const FArmyRules&) const;                  // bought units only
    int32 Remaining(const FArmyRules&) const;              // Allowance - Spent, negative when over
    EArmyAddResult CheckAdd(const FArmyRules&, FName Id) const;   // checked in the enum's order
    bool TryAdd(const FArmyRules&, FName Id, EArmyAddResult* OutResult = nullptr);
    bool Remove(FName Id);                                 // the last one of that id
    bool Validate(const FArmyRules&, TArray<FString>* OutProblems = nullptr) const;
    TArray<FArmyUnitType> BuildGroups(const FArmyRules&) const;   // Commander first, then Units; unknown ids skipped
};
```

`Validate` reports unusable rules, an id not in the Army's list, more than `MaxGroups` Groups and overspending. Unspent points and empty slots are fine.

- [ ] **Step 1: Write the failing tests**

```cpp
ARMY_TEST(FArmyComposeTest, "ComposingSpendsTheAllowance")
bool FArmyComposeTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;                                        // Dwarves
    TestEqual(TEXT("dwarves see"), Team.Allowance(Rules), 900);
    TestEqual(TEXT("commander already there"), Team.NumGroups(), 1);
    TestTrue(TEXT("commander alone is valid"), Team.Validate(Rules));
    for (int32 i = 0; i < 2; ++i) { TestTrue(TEXT("add brute"), Team.TryAdd(Rules, "EliteBrute")); }
    TestEqual(TEXT("left unspent"), Team.Remaining(Rules), 300);
    TestTrue(TEXT("unspent points are fine"), Team.Validate(Rules));
    TestTrue(TEXT("any number of copies"), Team.TryAdd(Rules, "EliteBrute"));
    TestTrue(TEXT("over"), Team.CheckAdd(Rules, "Guards") == EArmyAddResult::OverBudget);
    const TArray<FArmyUnitType> Groups = Team.BuildGroups(Rules);
    TestEqual(TEXT("groups"), Groups.Num(), 4);
    TestTrue(TEXT("commander first"), Groups[0].Role == EArmyRole::Commander);
    TestTrue(TEXT("remove"), Team.Remove("EliteBrute"));
    TestEqual(TEXT("300 back"), Team.Remaining(Rules), 300);
    return true;
}

ARMY_TEST(FArmySlotsTest, "EightGroupsAtMost")
bool FArmySlotsTest::RunTest(const FString&)
{
    FArmyRules Rules;
    Rules.TotalPoints = 2000;
    FArmyTeam Team;
    for (int32 i = 0; i < 7; ++i) { TestTrue(TEXT("add"), Team.TryAdd(Rules, "Guards")); }
    TestTrue(TEXT("full"), Team.CheckAdd(Rules, "Guards") == EArmyAddResult::NoFreeSlot);
    return true;
}

ARMY_TEST(FArmyRefusalsTest, "RefusesWhatItCannotField")
bool FArmyRefusalsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;
    TestFalse(TEXT("commander cannot be bought"), Team.TryAdd(Rules, "Commander"));
    TestFalse(TEXT("commander cannot be removed"), Team.Remove("Commander"));
    TestTrue(TEXT("unknown"), Team.CheckAdd(Rules, "Dragons") == EArmyAddResult::UnknownUnit);

    TestTrue(TEXT("add"), Team.TryAdd(Rules, "Guards"));
    Team.SetArmy(ESandboxArmy::Dwarves);
    TestEqual(TEXT("same army keeps them"), Team.Units.Num(), 1);
    Team.SetArmy(ESandboxArmy::Elves);
    TestEqual(TEXT("new army starts empty"), Team.Units.Num(), 0);

    FArmyTeam Stale;
    Stale.Units.Add("OldGuards");
    TestFalse(TEXT("stale id invalid"), Stale.Validate(Rules));
    TestEqual(TEXT("stale id costs nothing"), Stale.Spent(Rules), 0);
    TestEqual(TEXT("stale id not fielded"), Stale.BuildGroups(Rules).Num(), 1);
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue build`. Expected: `BUILD FAIL`, `ArmyTeam.h` not found.
- [ ] **Step 3:** Implement `FArmyTeam`.
- [ ] **Step 4:** Run `scripts/ue build`, then `scripts/ue test SkirmishSandbox.Army`. Expected: `BUILD PASS`, `TESTS PASS: 5 passed`.
- [ ] **Step 5:** Commit: `Compose teams under the new army rules`.

### Task 3: Team text and documentation

**Files:**
- Modify: `ArmyTeam.h`, `ArmyTeam.cpp`, `ArmyTeamTests.cpp`, `docs/architecture.md`, `docs/current-state.md`, the spec's status line

**Interfaces (Produces):** `FString FArmyTeam::ToString() const;` and `static bool FArmyTeam::Parse(const FString& Text, const FArmyRules& Rules, FArmyTeam& OutTeam);`

Text is `<Army>:<id>,<id>` in buying order, `<Army>` being `Dwarves`, `Orcs` or `Elves` (case ignored), for example `Elves:Marksmen,Guards`. `Dwarves:` is a team with only the Commander. `Parse` builds through `TryAdd`; on failure `OutTeam` is a default `FArmyTeam`.

- [ ] **Step 1: Write the failing test**

```cpp
ARMY_TEST(FArmyTextTest, "TeamTextRoundTrips")
bool FArmyTextTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;
    TestTrue(TEXT("parse"), FArmyTeam::Parse(TEXT("elves:Marksmen, Guards"), Rules, Team));
    TestTrue(TEXT("army"), Team.Army == ESandboxArmy::Elves);
    TestEqual(TEXT("round trip"), Team.ToString(), FString(TEXT("Elves:Marksmen,Guards")));
    TestTrue(TEXT("commander only"), FArmyTeam::Parse(TEXT("Orcs:"), Rules, Team));
    TestEqual(TEXT("one group"), Team.NumGroups(), 1);
    for (const TCHAR* Bad : { TEXT(""), TEXT("Guards"), TEXT("Humans:Guards"), TEXT("Elves:Dragons"),
        TEXT("Elves:Commander"), TEXT("Dwarves:EliteBrute,EliteBrute,EliteBrute,Guards") })
    {
        Team.Army = ESandboxArmy::Elves;
        Team.Units.Add("Guards");
        TestFalse(Bad, FArmyTeam::Parse(Bad, Rules, Team));
        TestEqual(Bad, Team.Units.Num(), 0);
    }
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue build`. Expected: `BUILD FAIL`, `Parse` is not a member of `FArmyTeam`.
- [ ] **Step 3:** Implement `ToString` and `Parse`.
- [ ] **Step 4:** Run `scripts/ue build`, then `scripts/ue test` with no filter. Expected: `BUILD PASS`, `TESTS PASS` with 6 more than on `dev` before this work. If `MoveOrder.GeneratedMapArrivalAndCost` fails, it is a known intermittent failure: report it and rerun.
- [ ] **Step 5:** In `docs/architecture.md`, add table rows for `FArmyRules` / `FArmyTeam` / `UArmyRulesSettings`, saying the game does not use them yet. In `docs/current-state.md`, record the commands and their observed output. Set the spec's status to **approved** (2026-12-26) and **built**.
- [ ] **Step 6:** Commit: `Read and write team text for the new rules`. Then `git switch dev && git merge core-rules-army`.
