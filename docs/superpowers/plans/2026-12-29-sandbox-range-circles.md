# Sandbox Range Circles Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Show view and weapon range circles around units in the unit sandbox, switched with U, I, O and P.

**Architecture:** `USandboxTestComponent` holds which side's circles are on and returns them as plain data. `ASkirmishHUD` draws that data on the canvas, following the ground. `ASkirmishController` only binds the keys.

**Tech Stack:** Unreal Engine 5.9 C++, canvas HUD, Unreal automation tests, `scripts/ue`.

**Spec:** [Sandbox range circles](../specs/2026-12-29-sandbox-range-circles-design.md)

## Global Constraints

- View is cyan, weapon is orange. Yours are solid, the enemy's dashed.
- View distance: `GetReach().SightCm`. Weapon distance: `GetReach().RangeCm` if `GetReach().bShoots`, else `GetReach().MeleeCm`. Add `SkirmishBodyRadiusCm` of the figure to both.
- U yours, I enemies, O all, P none. Sandbox fights only, the held start included. No gamepad binding.
- A new fight starts with yours on; R keeps the choice.
- Enemy circles include Hidden enemies and never change what is Hidden.
- No new source files. `B` stays unbound (a test checks it).
- Follow `/ponytail:ponytail`. Close the editor before building. Work on `dev`, no worktrees, no push.

## Review Focus

- A Group wiped out or a figure fallen: its circles go at once (Task 1).
- Keys pressed in a normal match or with the match menu open: nothing changes (Task 1).
- Leaving the sandbox for a normal match: no circles there (Task 1).
- Figures standing close together: one merged outline, not a tangle, and another Group's circles are not cut (Task 1).
- View circles that run past the course or behind the camera: no stray lines across the screen (Task 2, by screenshot; `GroundPoint` already clamps heights off the map).

---

### Task 1: The choice, the circles and the keys

**Files:**
- Modify: `Source/SkirmishSandbox/Sandbox/SandboxTestComponent.h`, `.cpp`
- Modify: `Source/SkirmishSandbox/Game/SkirmishController.cpp` (`SetupInputComponent`)
- Modify: `Source/SkirmishSandbox/Player/SkirmishGamepadComponent.cpp` (`ControlHints`)
- Test: `Source/SkirmishSandbox/Sandbox/Tests/UnitFightTests.cpp`

**Interfaces:**
- Consumes: `ASkirmishCharacter::GetReach()`, `SkirmishBodyRadiusCm`, `USkirmishRosterComponent::GetMembers` (living figures only).
- Produces, in `SandboxTestComponent.h`:

```cpp
enum class ESandboxCircles : uint8 { None, Mine, Enemies, All };

// How far one figure sees and strikes, from its middle to the edge of the body it would reach.
struct FSandboxCircle
{
    FVector2D At = FVector2D::ZeroVector;
    double ViewCm = 0.0;
    double WeaponCm = 0.0;
    int32 Side = 0;
    int32 Group = 0;
};

// Whether a point on circle Index lies inside another figure's circle of the same Group and kind.
SKIRMISHSANDBOX_API bool SandboxCircleCovered(const TArray<FSandboxCircle>& Circles, int32 Index, bool bView, const FVector2D& Point);

// On USandboxTestComponent:
void ShowCircles(ESandboxCircles Which);
ESandboxCircles GetCircles() const;
TArray<FSandboxCircle> CirclesToDraw() const;   // empty outside a sandbox fight
```

- [ ] **Step 1: Write the failing tests** in `UnitFightTests.cpp`. The test world uses 10 m per Sight point, 5 m per Range point and 1.5 m contact. The default unit is Dwarf Berserkers (Sight 4, Range 2) and `Setup` fields Orc Warriors (Sight 2, no Range).

```cpp
UNIT_TEST(FUnitCirclesTest, "Circles")
bool FUnitCirclesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    USandboxTestComponent* Sandbox = C->GetSandbox();
    if (!TestNotNull(TEXT("input"), C->InputComponent.Get())) { return false; }
    const auto Press = [C](const FKey& Key)
    {
        int32 Bound = 0;
        for (FInputKeyBinding& Binding : C->InputComponent->KeyBindings)
        {
            if (Binding.Chord.Key == Key && Binding.KeyEvent == IE_Pressed) { Binding.KeyDelegate.Execute(Key); ++Bound; }
        }
        return Bound;
    };
    const auto Count = [Sandbox](int32 Side)
    {
        int32 Found = 0;
        for (const FSandboxCircle& Circle : Sandbox->CirclesToDraw()) { Found += Circle.Side == Side; }
        return Found;
    };

    Press(EKeys::O);
    TestEqual(TEXT("nothing outside the sandbox"), Sandbox->CirclesToDraw().Num(), 0);
    TestTrue(TEXT("and the key is ignored"), Sandbox->GetCircles() != ESandboxCircles::All);

    Sandbox->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    USkirmishRosterComponent* Mine = C->GetMatch()->GetCommands()->GetRoster();
    USkirmishRosterComponent* Theirs = C->GetMatch()->GetEnemyCommands()->GetRoster();
    const int32 MyFigures = Mine->GetMembers(0).Num(), TheirFigures = Theirs->GetMembers(0).Num();
    TestTrue(TEXT("mine at first, while held"), Sandbox->IsSandboxHeld() && Count(0) == MyFigures && Count(1) == 0);

    TestEqual(TEXT("I is bound once"), Press(EKeys::I), 1);
    TestTrue(TEXT("I: enemies"), Count(0) == 0 && Count(1) == TheirFigures);
    TestEqual(TEXT("P is bound once"), Press(EKeys::P), 1);
    TestEqual(TEXT("P: none"), Sandbox->CirclesToDraw().Num(), 0);
    TestEqual(TEXT("U is bound once"), Press(EKeys::U), 1);
    TestTrue(TEXT("U: mine"), Count(0) == MyFigures && Count(1) == 0);
    TestEqual(TEXT("O is bound once"), Press(EKeys::O), 1);
    TestTrue(TEXT("O: all"), Count(0) == MyFigures && Count(1) == TheirFigures);

    const double MyBody = SkirmishBodyRadiusCm(*Mine->GetAnchor(0)), TheirBody = SkirmishBodyRadiusCm(*Theirs->GetAnchor(0));
    for (const FSandboxCircle& Circle : Sandbox->CirclesToDraw())
    {
        TestEqual(TEXT("view"), Circle.ViewCm, Circle.Side == 0 ? 4000.0 + MyBody : 2000.0 + TheirBody, 0.5);
        TestEqual(TEXT("weapon"), Circle.WeaponCm, Circle.Side == 0 ? 1000.0 + MyBody : 150.0 + TheirBody, 0.5);
    }

    Sandbox->RestartSandboxTest();
    Skirmish.Tick(2);
    TestTrue(TEXT("R keeps the choice"), Sandbox->GetCircles() == ESandboxCircles::All);

    Sandbox->BeginSandboxFight();
    C->GamepadMenuPressed();
    Press(EKeys::P);
    TestTrue(TEXT("ignored behind the match menu"), Sandbox->GetCircles() == ESandboxCircles::All);
    C->GamepadMenuPressed();

    Theirs->DamageGroup(0, 100000);
    Skirmish.Tick(2);
    TestTrue(TEXT("the fallen have none"), Count(0) == MyFigures && Count(1) == 0);

    Sandbox->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    TestTrue(TEXT("a new fight starts with mine"), Sandbox->GetCircles() == ESandboxCircles::Mine);
    Sandbox->EndSandboxTest();
    TestEqual(TEXT("none after the sandbox"), Sandbox->CirclesToDraw().Num(), 0);
    TestTrue(TEXT("in the key guide"), USkirmishGamepadComponent::ControlHints(false, true).Contains(TEXT("Range circles: U mine   I enemies   O all   P off")));
    return true;
}

UNIT_TEST(FUnitCircleOutlineTest, "CircleOutline")
bool FUnitCircleOutlineTest::RunTest(const FString&)
{
    // Two of one Group 100 cm apart, and one of another Group on the same spot as the second.
    const TArray<FSandboxCircle> Circles = { { FVector2D(0, 0), 500.0, 200.0, 0, 0 }, { FVector2D(100, 0), 500.0, 200.0, 0, 0 },
        { FVector2D(100, 0), 500.0, 200.0, 1, 0 } };
    TestTrue(TEXT("view, towards its friend"), SandboxCircleCovered(Circles, 0, true, FVector2D(500, 0)));
    TestFalse(TEXT("view, away from it"), SandboxCircleCovered(Circles, 0, true, FVector2D(-500, 0)));
    TestTrue(TEXT("weapon, towards its friend"), SandboxCircleCovered(Circles, 0, false, FVector2D(200, 0)));
    TestFalse(TEXT("weapon, away from it"), SandboxCircleCovered(Circles, 0, false, FVector2D(-200, 0)));
    TestFalse(TEXT("another side does not cut it"), SandboxCircleCovered(Circles, 2, true, FVector2D(-400, 0)));
    return true;
}
```

  Add `#include "Combat/SkirmishFieldQueries.h"` if the test helpers do not bring it in. If the match menu does not close on the second `GamepadMenuPressed`, call `C->GetFlow()->CloseMatchMenu()`.

- [ ] **Step 2: See them fail.** Run `scripts/ue build`. Expected: `BUILD FAIL`, `ESandboxCircles` and the new functions undeclared.

- [ ] **Step 3: Implement the component.**
  - `ShowCircles` returns early unless `IsSandboxTest() && Flow().IsPlaying()`, as `ToggleShowHidden` does. Notices: `Range circles: your unit`, `Range circles: enemies`, `Range circles: all`, `Range circles: off`.
  - `StartSandboxTest` sets `Mine` directly, with no notice, so "Place your unit, then Enter to start" stays. `FieldSandboxTest` and `RestartSandboxTest` do not touch the choice.
  - `CirclesToDraw` walks `GetMembers` of every Group of the chosen sides: side 0 from `Match().GetCommands()`, side 1 from `Match().GetEnemyCommands()`. It does not ask whether an enemy is seen.
  - `SandboxCircleCovered` compares with the other circles of the same `Side` and `Group`, strictly inside. When two circles have the same centre and radius neither covers the other.

- [ ] **Step 4: Bind the keys and add the hint.** `BindKey` cannot carry a value, so bind U, I, O and P in a loop with `FInputKeyBinding` and `GetDelegateForManualSet().BindUObject(Sandbox.Get(), &USandboxTestComponent::ShowCircles, Which)`, as the number keys do. In `ControlHints`, add the line `\nRange circles: U mine   I enemies   O all   P off` to the sandbox hints for both keyboard and gamepad.

- [ ] **Step 5: See them pass.** Run `scripts/ue build && scripts/ue test SkirmishSandbox.Sandbox.Unit.Circle && scripts/ue test --changed`. Expected: `BUILD PASS`, then `TESTS PASS` twice.

- [ ] **Step 6: Commit.** `git add` the four files, then `git commit -m "feat(sandbox): choose view and weapon range circles with U, I, O and P"`.

### Task 2: Draw them

**Files:**
- Modify: `Source/SkirmishSandbox/UI/SkirmishHUD.h`, `.cpp`
- Modify: `Source/SkirmishSandbox/Game/SkirmishGameMode.cpp` (beside `SandboxShowHidden`)
- Modify: `docs/game-design.md`, `docs/development-workflow.md`, `docs/code-map.md`, `docs/current-state.md`, the spec's status line

**Interfaces:**
- Consumes: `CirclesToDraw()`, `SandboxCircleCovered(...)`, `ShowCircles(ESandboxCircles)` from Task 1.
- Produces: `void ASkirmishHUD::DrawSandboxCircles(const APlayerController& Controller)`, private.

- [ ] **Step 1: Draw.** Call `DrawSandboxCircles(*Controller)` in `DrawHUD` just before `DrawOrderMarks`, so order marks stay on top. For each circle and each kind:
  - Walk 128 equal steps round it. Put each point on the ground with `AGeneratedMap::GroundPoint`, 10 cm up, and `Project` it.
  - Skip a step when either end has `Z <= 0`, when `SandboxCircleCovered` is true for its middle, or, for side 1, when `(Step / 2) % 2 == 1` (the dashes).
  - View `FLinearColor(0.f, 0.9f, 1.f, 0.9f)`, weapon `FLinearColor(1.f, 0.5f, 0.f, 0.9f)`, 2 px at 1080p scaled by `Canvas->SizeY / 1080.f`.

- [ ] **Step 2: Add the screenshot flag.** `-SandboxCircles` calls `ShowCircles(ESandboxCircles::All)`, in the same non-shipping block as `-SandboxShowHidden`. Without it a screenshot can only show your own circles. The spec does not mention this flag.

- [ ] **Step 3: Build and look.**

```sh
scripts/ue build && scripts/ue test --changed
scripts/ue shot Saved/circles-mine.png -SandboxUnit=Dwarves:Berserkers -SandboxFoe=Orcs:Warriors -SandboxFoes=1 -SandboxFoeMoves=no -SandboxFoeAttacks=no -SandboxTactical
scripts/ue shot Saved/circles-all.png -SandboxUnit=Dwarves:Berserkers -SandboxFoe=Orcs:Archers -SandboxFoes=2 -SandboxFoeMoves=no -SandboxFoeAttacks=no -SandboxTactical -SandboxCircles
```

  Expected: `BUILD PASS` and `TESTS PASS`. First picture: solid circles round your unit only, one outline per kind. Second: dashed enemy circles too. Both: no lines cut across the screen. In the shipped rules the Berserkers' weapon circle is about 16 m and their view circle about 64 m, so the view circle may lie wholly outside the 50 m course and out of the picture. If no cyan shows, take the first shot again with `-SandboxUnit=Dwarves:Guards` (32 m). If `-SandboxTactical` does not act in the sandbox, leave it out and use the normal camera.

- [ ] **Step 4: Update the docs.** The four keys in the sandbox table of `game-design.md`; `-SandboxCircles` beside `-SandboxShowHidden` in `development-workflow.md`; the circles in the `SandboxTestComponent` and `SkirmishHUD` rows of `code-map.md`; the spec's "not yet built"; and what was run and seen in `current-state.md`.

- [ ] **Step 5: Final checks.** Run the full `scripts/ue test` once, then the grouped build:

```sh
ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
"$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex -DisableAdaptiveUnity
```

  Expected: `TESTS PASS` and a successful build. Add both results to `current-state.md`.

- [ ] **Step 6: Commit.** `git add` the changed files, then `git commit -m "feat(sandbox): draw view and weapon range circles"`. Ask the owner to press U, I, O and P in a sandbox fight; report that as not done until they have.
