# Army Data Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The new army rules (roles, versions, stats, points, army Commanders) and team composing, as tested data with no effect on the running game.

**Architecture:** Plain structs beside the current `FSkirmishRules` / `FSkirmishTeam`, which stay untouched and keep running the game. A `UDeveloperSettings` page holds the numbers, as `USkirmishTeamSettings` does today.

**Tech Stack:** Unreal Engine C++ (module `SkirmishSandbox`), Unreal automation tests, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-26-core-rules-army-design.md](../specs/2026-12-26-core-rules-army-design.md)

## Global Constraints

- Do not change `SkirmishRules.*`, `SkirmishTeam.*` or any current behaviour. All existing tests stay passing.
- No world, actors or UI in the new code.
- Total 1,200 per army, Commander included. At most 8 Groups, the Commander being one.
- Seven stats in this order: Health, Melee, Ranged, Range, Defense, Speed, Sight; each 0 to 5.
- Numbers are editable in Project Settings, without code changes.
- Branch from dev (`git switch -c core-rules-army dev`), no worktrees; merge back into `dev`, never `main`. Leave the uncommitted `.claude/settings.json` and `unreal-engine-skills/` alone.
- `scripts/ue build` and `scripts/ue test` refuse while the Unreal editor is open.
- Commit messages end with the attribution line of the session.

## Review Focus

- Army changed after composing (Elves 1,000 to Dwarves 900): the team is reported over, nothing is removed on its own (Task 2).
- A price edit that makes spending exactly the total impossible: rules validation says so (Task 1).
- A team holding a unit id that no longer exists (renamed in settings): reported invalid, no crash (Task 2).
- An attempt to add or remove the Commander: refused (Task 2).
- Team text with an unknown army or unit, a Commander id or an overspend: rejected, output empty (Task 3).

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
USTRUCT() struct FArmyCommander { ESandboxArmy Army; FArmyUnitType Unit; };
USTRUCT() struct SKIRMISHSANDBOX_API FArmyRules
{
    int32 TotalPoints = 1200;
    int32 MaxGroups = 8;
    TArray<FArmyUnitType> Units;          // never role Commander
    TArray<FArmyCommander> Commanders;    // the first entry for an army is its Commander
    FArmyRules();                         // fills the defaults below
    const FArmyUnitType* FindUnit(FName Id) const;                 // Units only
    const FArmyUnitType* FindCommander(ESandboxArmy Army) const;
    static bool Weakens(EArmyRole Role);  // false for Brute and Commander
    bool Validate(TArray<FString>* OutProblems = nullptr) const;
};
class UArmyRulesSettings : public UDeveloperSettings  // Category "Game", section "Army Rules"
{ UPROPERTY(EditAnywhere, Config) FArmyRules Rules; static const FArmyRules& GetRules(); };
```

All struct fields are `UPROPERTY(EditAnywhere)`. `UArmyRulesSettings` follows `SkirmishTeamSettings.cpp`, including the warning on a bad edit.

**Defaults** (stats as Health/Melee/Ranged/Range/Defense/Speed/Sight):

| Id | Name | Cost | Stats |
| --- | --- | ---: | --- |
| `Guards.Basic` | Guards | 100 | 4/3/0/0/5/2/2 |
| `Guards.Elite` | Elite Guards | 200 | 5/4/0/0/5/2/2 |
| `Warriors.Basic` | Warriors | 100 | 3/4/0/0/3/3/2 |
| `Warriors.Elite` | Elite Warriors | 200 | 4/5/0/0/3/3/2 |
| `Archers.Basic` | Archers | 100 | 2/1/4/4/1/3/4 |
| `Archers.Marksmen` | Marksmen | 200 | 2/1/5/5/1/3/2 |
| `Archers.Pathfinders` | Pathfinders | 200 | 3/2/4/4/1/4/5 |
| `Riders.Basic` | Riders | 100 | 3/3/0/0/2/5/4 |
| `Riders.Elite` | Elite Riders | 200 | 4/4/0/0/2/5/4 |
| `Brute.Basic` | Brute | 200 | 5/5/0/0/3/2/1 |
| `Brute.Elite` | Elite Brute | 300 | 5/5/0/0/4/3/1 |
| `Commander.Dwarves` | Dwarf Commander | 300 | 5/4/2/2/5/2/3 |
| `Commander.Orcs` | Orc Commander | 200 | 4/5/0/0/3/3/2 |
| `Commander.Elves` | Elf Commander | 200 | 3/3/4/4/2/4/4 |

**Validate reports:** total or max groups not positive; an id that is `None`, repeated, or containing `,` `:` or a space; cost not positive; a stat outside 0 to 5, or Health or Speed below 1; a Commander role in `Units`, or another role in `Commanders`; an army without a Commander, or whose Commander costs the total or more; one of the five other roles with no version; an army for which no choice of at most `MaxGroups - 1` units costs exactly the total less its Commander.

- [ ] **Step 1: Write the failing tests** (`SkirmishSandbox.Army.*`, with the same flags macro as `SkirmishTeamTests.cpp`)

```cpp
ARMY_TEST(FArmyDefaultsTest, "DefaultsMatchTheSpec")
bool FArmyDefaultsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    TestTrue(TEXT("valid"), Rules.Validate());
    TestEqual(TEXT("total"), Rules.TotalPoints, 1200);
    TestEqual(TEXT("groups"), Rules.MaxGroups, 8);
    TestEqual(TEXT("unit types"), Rules.Units.Num(), 11);
    TestEqual(TEXT("marksmen cost"), Rules.FindUnit("Archers.Marksmen")->Cost, 200);
    TestEqual(TEXT("marksmen range"), Rules.FindUnit("Archers.Marksmen")->Stats.Range, 5);
    TestEqual(TEXT("marksmen sight"), Rules.FindUnit("Archers.Marksmen")->Stats.Sight, 2);
    TestEqual(TEXT("elite brute"), Rules.FindUnit("Brute.Elite")->Cost, 300);
    TestEqual(TEXT("dwarf commander"), Rules.FindCommander(ESandboxArmy::Dwarves)->Cost, 300);
    TestEqual(TEXT("orc commander"), Rules.FindCommander(ESandboxArmy::OrcsAndGoblins)->Cost, 200);
    TestEqual(TEXT("elf commander sight"), Rules.FindCommander(ESandboxArmy::Elves)->Stats.Sight, 4);
    TestNull(TEXT("commander is not a unit"), Rules.FindUnit("Commander.Dwarves"));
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
    Fails(TEXT("stat over 5"), [](FArmyRules& R) { R.Units[0].Stats.Melee = 6; });
    Fails(TEXT("free unit"), [](FArmyRules& R) { R.Units[0].Cost = 0; });
    Fails(TEXT("repeated id"), [](FArmyRules& R) { R.Units[1].Id = R.Units[0].Id; });
    Fails(TEXT("no commander"), [](FArmyRules& R) { R.Commanders.RemoveAt(0); });
    Fails(TEXT("total cannot be spent exactly"), [](FArmyRules& R) { R.TotalPoints = 1250; });
    Fails(TEXT("too few groups to spend it"), [](FArmyRules& R) { R.MaxGroups = 3; });
    FArmyRules Cheap;
    Cheap.Units[0].Cost = 150;
    TestTrue(TEXT("a 150 price is allowed"), Cheap.Validate());
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue build`. Expected: `BUILD FAIL`, `ArmyRules.h` not found.
- [ ] **Step 3:** Implement the files above. The exact-total check is a reachable-sums pass over `Units`, repeated `MaxGroups - 1` times.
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
    TArray<FName> Units;                                   // bought units in order; never the Commander
    int32 NumGroups() const;                               // Units + the Commander
    int32 Allowance(const FArmyRules&) const;              // total less Commander: the number the player sees
    int32 Spent(const FArmyRules&) const;                  // bought units only
    int32 Remaining(const FArmyRules&) const;              // Allowance - Spent, negative when over
    EArmyAddResult CheckAdd(const FArmyRules&, FName Id) const;   // checked in the enum's order
    bool TryAdd(const FArmyRules&, FName Id, EArmyAddResult* OutResult = nullptr);
    bool Remove(FName Id);                                 // the last one of that id
    bool Validate(const FArmyRules&, TArray<FString>* OutProblems = nullptr) const;
    bool IsComplete(const FArmyRules&) const;              // valid and Remaining == 0
    TArray<FArmyUnitType> BuildGroups(const FArmyRules&) const;   // Commander first, then Units; unknown ids skipped
};
```

`Validate` reports unusable rules, an unknown id, more than `MaxGroups` Groups and overspending. Incomplete teams pass.

- [ ] **Step 1: Write the failing tests**

```cpp
ARMY_TEST(FArmyComposeTest, "ComposingSpendsTheAllowance")
bool FArmyComposeTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;                                        // Dwarves
    TestEqual(TEXT("dwarves see"), Team.Allowance(Rules), 900);
    TestEqual(TEXT("commander already there"), Team.NumGroups(), 1);
    TestTrue(TEXT("empty is valid"), Team.Validate(Rules));
    TestFalse(TEXT("empty is not complete"), Team.IsComplete(Rules));
    for (int32 i = 0; i < 3; ++i) { TestTrue(TEXT("add brute"), Team.TryAdd(Rules, "Brute.Elite")); }
    TestEqual(TEXT("nothing left"), Team.Remaining(Rules), 0);
    TestTrue(TEXT("complete with 4 groups"), Team.IsComplete(Rules));
    TestTrue(TEXT("over"), Team.CheckAdd(Rules, "Guards.Basic") == EArmyAddResult::OverBudget);
    const TArray<FArmyUnitType> Groups = Team.BuildGroups(Rules);
    TestEqual(TEXT("groups"), Groups.Num(), 4);
    TestTrue(TEXT("commander first"), Groups[0].Role == EArmyRole::Commander);
    TestTrue(TEXT("remove"), Team.Remove("Brute.Elite"));
    TestEqual(TEXT("300 back"), Team.Remaining(Rules), 300);
    return true;
}

ARMY_TEST(FArmySlotsTest, "EightGroupsAtMost")
bool FArmySlotsTest::RunTest(const FString&)
{
    FArmyRules Rules;
    Rules.TotalPoints = 2000;
    FArmyTeam Team;
    for (int32 i = 0; i < 7; ++i) { TestTrue(TEXT("add"), Team.TryAdd(Rules, "Guards.Basic")); }
    TestTrue(TEXT("full"), Team.CheckAdd(Rules, "Guards.Basic") == EArmyAddResult::NoFreeSlot);
    return true;
}

ARMY_TEST(FArmyRefusalsTest, "RefusesWhatItCannotField")
bool FArmyRefusalsTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;
    TestFalse(TEXT("commander cannot be bought"), Team.TryAdd(Rules, "Commander.Dwarves"));
    TestFalse(TEXT("commander cannot be removed"), Team.Remove("Commander.Dwarves"));
    TestTrue(TEXT("unknown"), Team.CheckAdd(Rules, "Dragons.Basic") == EArmyAddResult::UnknownUnit);

    Team.Army = ESandboxArmy::Elves;
    for (int32 i = 0; i < 5; ++i) { Team.TryAdd(Rules, "Guards.Elite"); }
    TestTrue(TEXT("elves complete"), Team.IsComplete(Rules));
    Team.Army = ESandboxArmy::Dwarves;
    TestEqual(TEXT("over by 100"), Team.Remaining(Rules), -100);
    TestFalse(TEXT("over is invalid"), Team.Validate(Rules));
    TestEqual(TEXT("nothing removed"), Team.Units.Num(), 5);

    FArmyTeam Stale;
    Stale.Units.Add("Guards.Old");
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

Text is `<Army>:<id>,<id>` in buying order, `<Army>` being `Dwarves`, `Orcs` or `Elves` (case ignored), for example `Elves:Archers.Marksmen,Guards.Basic`. `Dwarves:` is a team with only the Commander. `Parse` builds through `TryAdd`, so incomplete teams parse; on failure `OutTeam` is a default `FArmyTeam`.

- [ ] **Step 1: Write the failing test**

```cpp
ARMY_TEST(FArmyTextTest, "TeamTextRoundTrips")
bool FArmyTextTest::RunTest(const FString&)
{
    const FArmyRules Rules;
    FArmyTeam Team;
    TestTrue(TEXT("parse"), FArmyTeam::Parse(TEXT("elves:Archers.Marksmen, Guards.Basic"), Rules, Team));
    TestTrue(TEXT("army"), Team.Army == ESandboxArmy::Elves);
    TestEqual(TEXT("round trip"), Team.ToString(), FString(TEXT("Elves:Archers.Marksmen,Guards.Basic")));
    TestTrue(TEXT("commander only"), FArmyTeam::Parse(TEXT("Orcs:"), Rules, Team));
    TestEqual(TEXT("one group"), Team.NumGroups(), 1);
    for (const TCHAR* Bad : { TEXT(""), TEXT("Guards.Basic"), TEXT("Humans:Guards.Basic"), TEXT("Elves:Dragons.Basic"),
        TEXT("Elves:Commander.Elves"), TEXT("Dwarves:Brute.Elite,Brute.Elite,Brute.Elite,Guards.Basic") })
    {
        Team.Army = ESandboxArmy::Elves;
        Team.Units.Add("Guards.Basic");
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
