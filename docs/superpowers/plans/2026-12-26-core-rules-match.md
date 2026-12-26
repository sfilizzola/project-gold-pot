# Match Rules Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Start-area placement, match outcome and the quiet-spell reveal under the new rules, as tested code with no effect on the running game.

**Architecture:** One number joins `FArmyRules`. New `ArmyMatch.h/.cpp` holds pure functions and one small clock. The caller supplies the area, footprints, Groups left and whether anything was hit.

**Tech Stack:** Unreal Engine C++ (module `SkirmishSandbox`), Unreal automation tests, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-26-core-rules-match-design.md](../specs/2026-12-26-core-rules-match-design.md)

## Global Constraints

- Do not change `SkirmishRules.*`, `SkirmishTeam.*`, `MapPlan`/`MapTerrain`, any actor, UI or current behaviour. All existing tests stay passing.
- Reveal after 120 s with no blow landed, until the next one. Both sides gone together is a draw. No time limit.
- Branch from dev (`git switch -c core-rules-match dev`), no worktrees; merge back into `dev`, never `main`.
- Other work may be uncommitted in this checkout: stage only the files this plan names.
- `scripts/ue build` and `scripts/ue test` refuse while the Unreal editor is open.
- Commit messages end with the attribution line of the session.

## Review Focus

- A footprint touching the area's edge or a neighbour: allowed (Task 2).
- An area too small for the footprint, or an index that does not exist: Outside, no crash (Task 2).
- A negative time step: the clock does not run backwards (Task 3).
- A blow during a reveal: the reveal ends at once (Task 3).
- A settings edit with a quiet time of zero, which would show everyone always: validation says so (Task 1).

---

### Task 1: The quiet time

**Files:**
- Modify: `Source/SkirmishSandbox/Public/ArmyRules.h`, `Private/ArmyRules.cpp`
- Test: `Private/Tests/ArmyRulesTests.cpp`

**Interfaces (Produces):** declared above `FArmyRules`, which gains `UPROPERTY(EditAnywhere, Category = "Rules") FArmyMatchRules Match;`.

```cpp
USTRUCT()
struct FArmyMatchRules
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category = "Match") float QuietRevealSeconds = 120.f;
};
```

- [ ] **Step 1: Write the failing test.** Add to `DefaultsMatchTheSpec`:

```cpp
    TestEqual(TEXT("quiet reveal"), Rules.Match.QuietRevealSeconds, 120.f);
```

and to `ValidationFindsBadEdits`:

```cpp
    Fails(TEXT("no quiet time"), [](FArmyRules& R) { R.Match.QuietRevealSeconds = 0.f; });
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, no member named `Match` in `FArmyRules`.
- [ ] **Step 3:** Add the struct, the member, and in `Validate` require QuietRevealSeconds above 0.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: BUILD PASS, all pass.
- [ ] **Step 5:** Commit: `Add the quiet time`.

### Task 2: Start spots and outcome

**Files:**
- Create: `Public/ArmyMatch.h`, `Private/ArmyMatch.cpp`
- Test: `Private/Tests/ArmyMatchTests.cpp`

**Interfaces (Produces):**

```cpp
// A Group's footprint while arranging.
struct FArmySpot
{
    FVector2D Position = FVector2D::ZeroVector;
    double RadiusCm = 0.0;
};

enum class EArmySpotResult : uint8 { Ok, Outside, Overlaps };
enum class EArmyOutcome : uint8 { Ongoing, FirstWins, SecondWins, Draw };

// Whether the Group at Index fits the start area among the others. Outside is reported before Overlaps.
SKIRMISHSANDBOX_API EArmySpotResult ArmyCheckSpot(const FBox2D& Area, TConstArrayView<FArmySpot> Spots, int32 Index);
SKIRMISHSANDBOX_API EArmyOutcome ArmyOutcomeOf(int32 FirstGroupsLeft, int32 SecondGroupsLeft);
```

- [ ] **Step 1: Write the failing tests** `SkirmishSandbox.Army.StartSpot` and `.Outcome` (define a test macro `ARMY_MATCH_TEST`, as `ArmySightTests.cpp` does):

```cpp
    const FBox2D Area(FVector2D(0, 0), FVector2D(2000, 4000));
    TArray<FArmySpot> S = { { FVector2D(100, 100), 100 }, { FVector2D(300, 100), 100 } };
    TestTrue(TEXT("touching edge and neighbour"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Ok);
    S[1].Position.X = 299;
    TestTrue(TEXT("overlap"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Overlaps);
    TestTrue(TEXT("both report it"), ArmyCheckSpot(Area, S, 1) == EArmySpotResult::Overlaps);
    S[0].Position.X = 99;
    TestTrue(TEXT("outside first"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Outside);
    S[0].Position = FVector2D(1901, 100);
    TestTrue(TEXT("past the far edge"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Outside);
    TestTrue(TEXT("no such Group"), ArmyCheckSpot(Area, S, 2) == EArmySpotResult::Outside);
    TestTrue(TEXT("negative index"), ArmyCheckSpot(Area, S, -1) == EArmySpotResult::Outside);
    S[0].RadiusCm = 3000;
    TestTrue(TEXT("too big for the area"), ArmyCheckSpot(Area, S, 0) == EArmySpotResult::Outside);

    TestTrue(TEXT("both fight"), ArmyOutcomeOf(3, 1) == EArmyOutcome::Ongoing);
    TestTrue(TEXT("first wins"), ArmyOutcomeOf(1, 0) == EArmyOutcome::FirstWins);
    TestTrue(TEXT("second wins"), ArmyOutcomeOf(0, 8) == EArmyOutcome::SecondWins);
    TestTrue(TEXT("draw"), ArmyOutcomeOf(0, 0) == EArmyOutcome::Draw);
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, `ArmyMatch.h` file not found.
- [ ] **Step 3:** Implement. Outside unless the whole circle is within the box; overlap when the distance between centres is below the sum of radii. A count of 0 or less means that side is gone.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: all pass.
- [ ] **Step 5:** Commit: `Check start spots and the outcome`.

### Task 3: The quiet clock, and docs

**Files:**
- Modify: `Public/ArmyMatch.h`, `Private/ArmyMatch.cpp`, `docs/architecture.md`, `docs/current-state.md`
- Test: `Private/Tests/ArmyMatchTests.cpp`

**Interfaces:**
- Consumes: `FArmyMatchRules`.
- Produces:

```cpp
// Time since any blow landed, on either side. While revealing, the caller treats every enemy as spotted.
struct FArmyQuietClock
{
    float QuietSeconds = 0.f;

    bool IsRevealing(const FArmyMatchRules& Rules) const;
    void Update(float DeltaSeconds, bool bAnyBlowLanded);
};
```

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Army.QuietClock`:

```cpp
    const FArmyMatchRules R;
    FArmyQuietClock C;
    TestFalse(TEXT("not at the start"), C.IsRevealing(R));
    for (int32 i = 0; i < 119; ++i) { C.Update(1.f, false); }
    TestFalse(TEXT("not at 119 s"), C.IsRevealing(R));
    C.Update(1.f, false);
    TestTrue(TEXT("at 120 s"), C.IsRevealing(R));
    C.Update(-500.f, false);
    TestTrue(TEXT("never runs backwards"), C.IsRevealing(R));
    C.Update(1.f, true);
    TestFalse(TEXT("a blow ends it"), C.IsRevealing(R));
    TestEqual(TEXT("and restarts"), C.QuietSeconds, 0.f);
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, unknown type `FArmyQuietClock`.
- [ ] **Step 3:** Implement: a blow zeroes the clock; otherwise add the time step, ignoring negative ones. Revealing at or past `QuietRevealSeconds`.
- [ ] **Step 4:** Docs: an `ArmyMatch` row in `docs/architecture.md`; a "New rules, step 4: the match" section in `docs/current-state.md` recording only results seen.
- [ ] **Step 5:** `scripts/ue build && scripts/ue test`. Expected: BUILD PASS, TESTS PASS, 202 passed (more if other work has added tests).
- [ ] **Step 6:** Commit `Reveal everyone after a quiet spell`, then `git switch dev && git merge core-rules-match`.
