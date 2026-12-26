# Squad Health and Damage Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Work out fights under the new rules (health, blows, bonuses, simultaneous resolution) as tested code with no effect on the running game.

**Architecture:** Combat numbers join `FArmyRules`. New `ArmyCombat.h/.cpp` holds pure functions with no world or actors. Damage is computed in integers so every machine gets the same result.

**Tech Stack:** Unreal Engine C++ (module `SkirmishSandbox`), Unreal automation tests, `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-26-core-rules-damage-design.md](../specs/2026-12-26-core-rules-damage-design.md)

## Global Constraints

- Do not change `SkirmishRules.*`, `SkirmishTeam.*`, any actor, UI or current behaviour. All existing tests stay passing.
- Every Group fights at full strength until it dies; no weakening; no luck.
- Numbers: health = Health × 280; blow = Melee or Ranged × 10; Defense −10% per point; side +25%; behind +30%; higher ground +25%; trees −25% ranged; one blow per second.
- Branch from dev (`git switch -c core-rules-damage dev`), no worktrees; merge back into `dev`, never `main`. Leave `.claude/settings.json` and `unreal-engine-skills/` alone.
- `scripts/ue build` and `scripts/ue test` refuse while the Unreal editor is open.
- Commit messages end with the attribution line of the session.

## Review Focus

- A blow naming a Group that does not exist, or a Group striking itself: ignored, no crash (Task 3).
- A dead Group: deals nothing and takes nothing (Task 3).
- Two blows from one Group in the same moment: only the first counts (Task 3).
- A Ranged Group whose target is out of range, or behind a wall: no damage, while close combat ignores both (Task 2).
- A settings edit that makes Defense cut 100% or more: validation says so (Task 1).

---

### Task 1: Combat numbers, and remove weakening

**Files:**
- Modify: `Source/SkirmishSandbox/Public/ArmyRules.h`, `Private/ArmyRules.cpp`
- Test: `Private/Tests/ArmyRulesTests.cpp`

**Interfaces (Produces):** declared above `FArmyRules`, which gains `UPROPERTY(EditAnywhere, Category = "Rules") FArmyCombatRules Combat;`. `FArmyRules::Weakens` is deleted.

```cpp
USTRUCT()
struct FArmyCombatRules   // every member UPROPERTY(EditAnywhere, Category = "Combat")
{
    GENERATED_BODY()
    int32 HealthPerPoint = 280;
    int32 DamagePerPoint = 10;
    int32 DefensePercentPerPoint = 10;
    int32 SidePercent = 25;
    int32 RearPercent = 30;
    int32 HigherGroundPercent = 25;
    int32 TreeCoverPercent = 25;
    float SecondsPerBlow = 1.f;   // used when the game adopts these rules (step 5)
};
```

- [ ] **Step 1: Write the failing test.** Delete the three `Weakens` assertions. Add to `DefaultsMatchTheSpec`:

```cpp
    TestEqual(TEXT("health per point"), Rules.Combat.HealthPerPoint, 280);
    TestEqual(TEXT("damage per point"), Rules.Combat.DamagePerPoint, 10);
    TestEqual(TEXT("defense"), Rules.Combat.DefensePercentPerPoint, 10);
    TestEqual(TEXT("side"), Rules.Combat.SidePercent, 25);
    TestEqual(TEXT("rear"), Rules.Combat.RearPercent, 30);
    TestEqual(TEXT("higher"), Rules.Combat.HigherGroundPercent, 25);
    TestEqual(TEXT("trees"), Rules.Combat.TreeCoverPercent, 25);
    TestEqual(TEXT("seconds per blow"), Rules.Combat.SecondsPerBlow, 1.f);
```

and to `ValidationFindsBadEdits`:

```cpp
    Fails(TEXT("no health"), [](FArmyRules& R) { R.Combat.HealthPerPoint = 0; });
    Fails(TEXT("no damage"), [](FArmyRules& R) { R.Combat.DamagePerPoint = 0; });
    Fails(TEXT("defense blocks everything"), [](FArmyRules& R) { R.Combat.DefensePercentPerPoint = 20; });
    Fails(TEXT("negative bonus"), [](FArmyRules& R) { R.Combat.RearPercent = -1; });
    Fails(TEXT("trees block everything"), [](FArmyRules& R) { R.Combat.TreeCoverPercent = 100; });
    Fails(TEXT("no time between blows"), [](FArmyRules& R) { R.Combat.SecondsPerBlow = 0.f; });
```

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, `Combat` is not a member of `FArmyRules`.
- [ ] **Step 3:** Add the struct, the member and these checks in `Validate`: HealthPerPoint and DamagePerPoint 1 to 10000; DefensePercentPerPoint 0 to 19; SidePercent, RearPercent, HigherGroundPercent 0 to 1000; TreeCoverPercent 0 to 99; SecondsPerBlow above 0. Delete `Weakens`.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: BUILD PASS, all Army tests pass.
- [ ] **Step 5:** Commit: `Add combat numbers and drop weakening`.

### Task 2: Health, side and one blow

**Files:**
- Create: `Public/ArmyCombat.h`, `Private/ArmyCombat.cpp`
- Test: `Private/Tests/ArmyCombatTests.cpp`

**Interfaces:**
- Consumes: `FArmyStats`, `FArmyCombatRules`, `FArmyRules`.
- Produces:

```cpp
enum class EArmySide : uint8 { Front, Side, Behind };

// What the caller knows about one blow; the map is measured elsewhere.
struct FArmyBlowContext
{
    bool bContact = false;      // close combat
    bool bInRange = false;      // within weapon Range, for a shot
    EArmySide Side = EArmySide::Front;
    bool bHigherGround = false; // the attacker stands higher
    bool bTargetInTrees = false;
    bool bShotBlocked = false;  // a wall or rock in the way
};

SKIRMISHSANDBOX_API int32 ArmyMaxHealth(const FArmyStats& Stats, const FArmyCombatRules& Rules);
SKIRMISHSANDBOX_API EArmySide ArmySideOf(const FVector2D& TargetFacing, const FVector2D& TargetToAttacker);
// 0 means no blow can be struck.
SKIRMISHSANDBOX_API int32 ArmyBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target,
    const FArmyBlowContext& Context, const FArmyCombatRules& Rules);
```

- [ ] **Step 1: Write the failing tests** (`ARMY_TEST` macro as in `ArmyRulesTests.cpp`, under a different macro name to survive unity builds). `FArmyStats` order is Health, Melee, Ranged, Range, Defense, Speed, Sight:

```cpp
    const FArmyCombatRules R;
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    const FArmyStats Archers{ 2, 1, 4, 4, 1, 3, 4 };
    FArmyBlowContext Melee; Melee.bContact = true;
    FArmyBlowContext Shot; Shot.bInRange = true;

    // BlowDamage
    TestEqual(TEXT("health"), ArmyMaxHealth(Warriors, R), 840);
    TestEqual(TEXT("front"), ArmyBlowDamage(Warriors, Warriors, Melee, R), 28);
    FArmyBlowContext C = Melee; C.Side = EArmySide::Side;
    TestEqual(TEXT("side"), ArmyBlowDamage(Warriors, Warriors, C, R), 35);
    C.Side = EArmySide::Behind;
    TestEqual(TEXT("behind"), ArmyBlowDamage(Warriors, Warriors, C, R), 36);
    C.bHigherGround = true;
    TestEqual(TEXT("behind and higher"), ArmyBlowDamage(Warriors, Warriors, C, R), 46);
    TestEqual(TEXT("melee cannot shoot"), ArmyBlowDamage(Warriors, Warriors, Shot, R), 0);
    TestEqual(TEXT("shot"), ArmyBlowDamage(Archers, Warriors, Shot, R), 28);
    TestEqual(TEXT("caught archers use melee"), ArmyBlowDamage(Archers, Warriors, Melee, R), 7);
    C = Shot; C.bTargetInTrees = true;
    TestEqual(TEXT("shot into trees"), ArmyBlowDamage(Archers, Warriors, C, R), 21);
    C = Melee; C.bTargetInTrees = true; C.bShotBlocked = true;
    TestEqual(TEXT("trees and walls ignore melee"), ArmyBlowDamage(Archers, Warriors, C, R), 7);
    C = Shot; C.bShotBlocked = true;
    TestEqual(TEXT("blocked"), ArmyBlowDamage(Archers, Warriors, C, R), 0);
    TestEqual(TEXT("out of range"), ArmyBlowDamage(Archers, Warriors, FArmyBlowContext(), R), 0);

    // SideOf, facing +X
    const FVector2D F(1, 0);
    auto At = [](double Degrees) { return FVector2D(FMath::Cos(FMath::DegreesToRadians(Degrees)), FMath::Sin(FMath::DegreesToRadians(Degrees))); };
    TestTrue(TEXT("ahead"), ArmySideOf(F, At(0)) == EArmySide::Front);
    TestTrue(TEXT("45 is front"), ArmySideOf(F, At(45)) == EArmySide::Front);
    TestTrue(TEXT("46 is side"), ArmySideOf(F, At(46)) == EArmySide::Side);
    TestTrue(TEXT("other side"), ArmySideOf(F, At(-90)) == EArmySide::Side);
    TestTrue(TEXT("135 is side"), ArmySideOf(F, At(135)) == EArmySide::Side);
    TestTrue(TEXT("136 is behind"), ArmySideOf(F, At(136)) == EArmySide::Behind);
    TestTrue(TEXT("length ignored"), ArmySideOf(F * 500, At(180) * 3) == EArmySide::Behind);
    TestTrue(TEXT("no direction"), ArmySideOf(F, FVector2D::ZeroVector) == EArmySide::Front);
```

Split into tests `SkirmishSandbox.Army.BlowDamage` and `.SideOf`.

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, cannot open `ArmyCombat.h`.
- [ ] **Step 3:** Implement. Side: cosine of the normalised vectors against ±√½ with a small tolerance so 45° and 135° stay as tested. Damage in `int64`, rounding half up once, and at least 1 for a blow that lands:

```cpp
    const int64 Base = int64(Rating) * Rules.DamagePerPoint;
    const int64 Num = Base * (100 - Target.Defense * Rules.DefensePercentPerPoint)
        * (100 + SidePercent) * (100 + HeightPercent) * (100 - TreePercent);
    constexpr int64 Den = 100LL * 100 * 100 * 100;
    return FMath::Max<int64>(1, (Num + Den / 2) / Den);
```

`Rating` is Melee in contact, else Ranged if Range > 0, bInRange and not bShotBlocked, else 0; a zero Rating returns 0.

- [ ] **Step 4:** `scripts/ue build && scripts/ue test SkirmishSandbox.Army`. Expected: all pass.
- [ ] **Step 5:** Commit: `Work out one blow under the new rules`.

### Task 3: Resolve a moment's blows, and docs

**Files:**
- Modify: `Public/ArmyCombat.h`, `Private/ArmyCombat.cpp`, `docs/architecture.md`, `docs/current-state.md`
- Test: `Private/Tests/ArmyCombatTests.cpp`

**Interfaces (Produces):**

```cpp
struct FArmyFighter { FArmyStats Stats; int32 Health = 0; };
struct FArmyBlow { int32 Attacker = INDEX_NONE; int32 Target = INDEX_NONE; FArmyBlowContext Context; };

// All blows land together: who can strike is decided by health before any of them.
SKIRMISHSANDBOX_API void ArmyResolveBlows(TArray<FArmyFighter>& Fighters, TConstArrayView<FArmyBlow> Blows,
    const FArmyCombatRules& Rules);
```

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Army.ResolveBlows`:

```cpp
    const FArmyCombatRules R;
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    FArmyBlowContext Melee; Melee.bContact = true;
    TArray<FArmyFighter> F = { { Warriors, 840 }, { Warriors, 840 } };
    const TArray<FArmyBlow> Both = { { 0, 1, Melee }, { 1, 0, Melee } };
    for (int32 i = 0; i < 29; ++i) { ArmyResolveBlows(F, Both, R); }
    TestEqual(TEXT("alive after 29"), F[0].Health, 28);
    TestEqual(TEXT("both alike"), F[1].Health, 28);
    ArmyResolveBlows(F, Both, R);
    TestEqual(TEXT("first dies at 30"), F[0].Health, 0);
    TestEqual(TEXT("second dies with it"), F[1].Health, 0);

    F = { { Warriors, 0 }, { Warriors, 10 } };
    ArmyResolveBlows(F, Both, R);
    TestEqual(TEXT("the dead do not strike"), F[1].Health, 10);
    TestEqual(TEXT("nor fall below zero"), F[0].Health, 0);

    F = { { Warriors, 100 }, { Warriors, 100 }, { Warriors, 10 } };
    ArmyResolveBlows(F, { { 0, 1, Melee }, { 0, 2, Melee }, { 1, 1, Melee }, { 2, 7, Melee }, { -1, 0, Melee } }, R);
    TestEqual(TEXT("one blow each"), F[1].Health, 72);
    TestEqual(TEXT("second blow ignored"), F[2].Health, 10);
    TestEqual(TEXT("bad attacker ignored"), F[0].Health, 100);

    F = { { Warriors, 100 }, { Warriors, 100 }, { Warriors, 40 } };
    ArmyResolveBlows(F, { { 0, 2, Melee }, { 1, 2, Melee } }, R);
    TestEqual(TEXT("two on one, floored"), F[2].Health, 0);
```

(A braced list may need a named `TArray<FArmyBlow>` to bind to the view.)

- [ ] **Step 2:** `scripts/ue build`. Expected: FAIL, `ArmyResolveBlows` not declared.
- [ ] **Step 3:** Implement: collect each target's total from blows whose attacker and target are valid, different, alive at the start, and whose attacker has not struck yet; then subtract, flooring at 0. A blow that does no damage (cannot be struck) does not use up the attacker's turn.
- [ ] **Step 4:** Docs: an `ArmyCombat` row in `docs/architecture.md`; a "New rules, step 2: squad health and damage" section in `docs/current-state.md` recording only results seen.
- [ ] **Step 5:** `scripts/ue build && scripts/ue test`. Expected: BUILD PASS, TESTS PASS, 196 passed.
- [ ] **Step 6:** Commit `Resolve blows that land together`, then `git switch dev && git merge core-rules-damage`.
