# Sight and Concealment Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Decide which enemy Groups a Team sees under the new rules, as tested code with no effect on the running game.

**Architecture:** Sight numbers join `FArmyRules`. New `ArmySight.h/.cpp` holds pure functions and one small record per watched enemy Group. The caller measures the map.

**Tech Stack:** Unreal Engine C++ (module `SkirmishSandbox`), Unreal automation tests, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-26-core-rules-sight-design.md](../specs/2026-12-26-core-rules-sight-design.md)

## Global Constraints

- Do not change `SkirmishRules.*`, `SkirmishTeam.*`, any actor, UI or current behaviour. All existing tests stay passing.
- Numbers: Sight 10 m a point; Range 5 m a point; trees −66% spotting distance; higher ground +25%; revealed 3 s after attacking; marker 5 s.
- Trees around the target or in the way cut spotting distance, once.
- A Group sees all around. Higher ground does not lengthen Range.
- Branch from dev (`git switch -c core-rules-sight dev`), no worktrees; merge back into `dev`, never `main`.
- Other work may be uncommitted in this checkout: stage only the files this plan names.
- `scripts/ue build` and `scripts/ue test` refuse while the Unreal editor is open.
- Commit messages end with the attribution line of the session.

## Review Focus

- Close combat with something solid reported in the way: still seen (Task 2).
- A target exactly at the spotting distance: seen (Task 2).
- An enemy that attacks while no Group spots it: visible anyway (Task 3).
- An enemy seen again before its marker expires: the marker goes (Task 3).
- A settings edit hiding Groups in trees completely (100%): validation says so (Task 1).

---

### Task 1: Sight numbers

**Files:**
- Modify: `Source/SkirmishSandbox/Public/ArmyRules.h`, `Private/ArmyRules.cpp`
- Test: `Private/Tests/ArmyRulesTests.cpp`

**Interfaces (Produces):** declared above `FArmyRules`, which gains `UPROPERTY(EditAnywhere, Category = "Rules") FArmySightRules Sight;`.

```cpp
USTRUCT()
struct FArmySightRules   // every member UPROPERTY(EditAnywhere, Category = "Sight")
{
    GENERATED_BODY()
    int32 SightMetresPerPoint = 10;
    int32 RangeMetresPerPoint = 5;
    int32 TreeConcealPercent = 66;
    int32 HigherGroundPercent = 25;
    float RevealSeconds = 3.f;
    float MarkerSeconds = 5.f;
};
```

- [ ] **Step 1: Write the failing test.** Add to `DefaultsMatchTheSpec`:

```cpp
    TestEqual(TEXT("sight scale"), Rules.Sight.SightMetresPerPoint, 10);
    TestEqual(TEXT("range scale"), Rules.Sight.RangeMetresPerPoint, 5);
    TestEqual(TEXT("tree concealment"), Rules.Sight.TreeConcealPercent, 66);
    TestEqual(TEXT("higher sight"), Rules.Sight.HigherGroundPercent, 25);
    TestEqual(TEXT("reveal"), Rules.Sight.RevealSeconds, 3.f);
    TestEqual(TEXT("marker"), Rules.Sight.MarkerSeconds, 5.f);
```

and to `ValidationFindsBadEdits`:

```cpp
    Fails(TEXT("no sight scale"), [](FArmyRules& R) { R.Sight.SightMetresPerPoint = 0; });
    Fails(TEXT("no range scale"), [](FArmyRules& R) { R.Sight.RangeMetresPerPoint = 0; });
    Fails(TEXT("trees hide everything"), [](FArmyRules& R) { R.Sight.TreeConcealPercent = 100; });
    Fails(TEXT("negative sight bonus"), [](FArmyRules& R) { R.Sight.HigherGroundPercent = -1; });
    Fails(TEXT("negative reveal"), [](FArmyRules& R) { R.Sight.RevealSeconds = -1.f; });
    Fails(TEXT("negative marker"), [](FArmyRules& R) { R.Sight.MarkerSeconds = -1.f; });
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, no member named `Sight` in `FArmyRules`.
- [ ] **Step 3:** Add the struct, the member and these checks in `Validate`: both scales 1 to 1000; TreeConcealPercent 0 to 99; HigherGroundPercent 0 to 1000; RevealSeconds and MarkerSeconds 0 or more.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: BUILD PASS, all pass.
- [ ] **Step 5:** Commit: `Add sight numbers`.

### Task 2: Range and spotting

**Files:**
- Create: `Public/ArmySight.h`, `Private/ArmySight.cpp`
- Test: `Private/Tests/ArmySightTests.cpp`

**Interfaces:**
- Consumes: `FArmyStats`, `FArmySightRules`.
- Produces:

```cpp
// What the caller knows about one observer and one enemy Group.
struct FArmySightContext
{
    double DistanceCm = 0.0;
    bool bBlocked = false;        // a wall, rock or hill between them
    bool bTrees = false;          // the target is among trees, or trees are in the way
    bool bObserverHigher = false;
    bool bContact = false;        // close combat
};

SKIRMISHSANDBOX_API double ArmyRangeCm(const FArmyStats& Stats, const FArmySightRules& Rules);
SKIRMISHSANDBOX_API double ArmySpotCm(const FArmyStats& Observer, bool bTrees, bool bObserverHigher,
    const FArmySightRules& Rules);
SKIRMISHSANDBOX_API bool ArmySpots(const FArmyStats& Observer, const FArmySightContext& Context,
    const FArmySightRules& Rules);
```

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Army.Spotting` (define its own test macro, `ARMY_SIGHT_TEST`, as `ArmyCombatTests.cpp` does):

```cpp
    const FArmySightRules R;
    const FArmyStats Archers{ 2, 1, 4, 4, 1, 3, 4 };
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    TestEqual(TEXT("archer range"), ArmyRangeCm(Archers, R), 2000.0);
    TestEqual(TEXT("melee has none"), ArmyRangeCm(Warriors, R), 0.0);
    TestEqual(TEXT("open"), ArmySpotCm(Archers, false, false, R), 4000.0);
    TestEqual(TEXT("trees"), ArmySpotCm(Archers, true, false, R), 1360.0);
    TestEqual(TEXT("higher"), ArmySpotCm(Archers, false, true, R), 5000.0);
    TestEqual(TEXT("higher into trees"), ArmySpotCm(Archers, true, true, R), 1700.0);
    TestEqual(TEXT("warriors into trees"), ArmySpotCm(Warriors, true, false, R), 680.0);

    FArmySightContext C; C.DistanceCm = 4000.0;
    TestTrue(TEXT("at the limit"), ArmySpots(Archers, C, R));
    C.DistanceCm = 4001.0;
    TestFalse(TEXT("beyond"), ArmySpots(Archers, C, R));
    C.bObserverHigher = true;
    TestTrue(TEXT("from above"), ArmySpots(Archers, C, R));
    C.bBlocked = true;
    TestFalse(TEXT("blocked"), ArmySpots(Archers, C, R));
    C.bContact = true;
    TestTrue(TEXT("contact beats all"), ArmySpots(Archers, C, R));
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, `ArmySight.h` file not found.
- [ ] **Step 3:** Implement. Spot distance is `Sight × metres × 100 × (100 − conceal) × (100 + higher) / 10000`, the numerator in `int64`, so the values above are exact. `ArmySpots`: contact, else not blocked and distance within the spot distance.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: all pass.
- [ ] **Step 5:** Commit: `Work out range and spotting under the new rules`.

### Task 3: What a Team knows, and docs

**Files:**
- Modify: `Public/ArmySight.h`, `Private/ArmySight.cpp`, `docs/architecture.md`, `docs/current-state.md`
- Test: `Private/Tests/ArmySightTests.cpp`

**Interfaces (Produces):**

```cpp
// What one Team knows about one enemy Group. The caller keeps one per enemy and drops it when the Group dies.
struct FArmyKnowledge
{
    bool bVisible = false;
    float RevealLeft = 0.f;
    float MarkerLeft = 0.f;
    FVector2D LastSeen = FVector2D::ZeroVector;

    bool HasMarker() const { return !bVisible && MarkerLeft > 0.f; }
    // bSpotted: any Group of the Team spots it now. bAttacked: it struck since the last update.
    void Update(float DeltaSeconds, bool bSpotted, bool bAttacked, const FVector2D& Position, const FArmySightRules& Rules);
};
```

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Army.Knowledge`:

```cpp
    const FArmySightRules R;
    const FVector2D A(100, 0), B(200, 0);
    FArmyKnowledge K;
    K.Update(1.f, false, false, A, R);
    TestFalse(TEXT("unknown is hidden"), K.bVisible);
    TestFalse(TEXT("and unmarked"), K.HasMarker());

    K.Update(1.f, true, false, A, R);
    TestTrue(TEXT("spotted"), K.bVisible);
    K.Update(1.f, false, false, B, R);
    TestFalse(TEXT("lost"), K.bVisible);
    TestTrue(TEXT("marked"), K.HasMarker());
    TestTrue(TEXT("where last seen"), K.LastSeen.Equals(A));
    for (int32 i = 0; i < 4; ++i) { K.Update(1.f, false, false, B, R); }
    TestTrue(TEXT("still marked at 4 s"), K.HasMarker());
    K.Update(1.f, false, false, B, R);
    TestFalse(TEXT("gone at 5 s"), K.HasMarker());

    K.Update(1.f, false, true, B, R);
    TestTrue(TEXT("an attacker is seen unspotted"), K.bVisible);
    K.Update(1.f, false, false, B, R);
    K.Update(1.f, false, false, B, R);
    TestTrue(TEXT("still revealed after 2 s"), K.bVisible);
    K.Update(1.f, false, false, B, R);
    TestFalse(TEXT("hidden after 3 s"), K.bVisible);
    TestTrue(TEXT("leaves a marker"), K.HasMarker() && K.LastSeen.Equals(B));

    K.Update(1.f, true, false, A, R);
    TestFalse(TEXT("seeing it again clears the marker"), K.HasMarker());
    TestTrue(TEXT("and moves the last seen"), K.LastSeen.Equals(A));
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, unknown type `FArmyKnowledge`.
- [ ] **Step 3:** Implement: an attack sets `RevealLeft` to `RevealSeconds`, otherwise it counts down to 0. Visible if spotted, attacked or `RevealLeft > 0`. While visible, store the position and zero the marker; on the update that loses it, set the marker to `MarkerSeconds`; later updates count it down.
- [ ] **Step 4:** Docs: an `ArmySight` row in `docs/architecture.md`; a "New rules, step 3: sight and concealment" section in `docs/current-state.md` recording only results seen.
- [ ] **Step 5:** `scripts/ue build && scripts/ue test`. Expected: BUILD PASS, TESTS PASS, 198 passed (more if other work has added tests).
- [ ] **Step 6:** Commit `Remember what a Team has seen`, then `git switch dev && git merge core-rules-sight`.
