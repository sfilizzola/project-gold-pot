# Order Flag and Command Line Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A planted flag marks where each ordered Group is headed, and the route to it is a painted band on the ground that fades after 3 seconds.

**Architecture:** A new controller component remembers what the player ordered (when, and which spots); `BuildHudState` turns that into line opacity and flag positions; two procedural mesh components draw them in the world from the HUD. Nothing new is replicated: each machine remembers its own player's orders.

**Tech Stack:** Unreal 5.9 C++, `ProceduralMeshComponent` (already a dependency), materials built by a Python script.

**Spec:** [order flag and command line design](../specs/2026-12-30-order-ribbon-design.md). Read it first.

## Global Constraints

- Line: fully visible 3 s, then fades over 0.5 s; about 60 cm wide; Group colour; rounded corners; fades in over the first 200 cm; no outline.
- Flag: Group colour and number, `C` for the Commander; hidden while stopped within 200 cm of its spot; only spots the player chose; faint where scenery covers it.
- No preview from selection alone.
- Neither mesh may have collision: order aim traces `ECC_Visibility`.
- Use the `/ponytail:ponytail` skill for every code change.
- After each task: `scripts/ue build && scripts/ue test --changed`. Never the full suite.
- Includes as `"Area/File.h"`; an area includes only itself and earlier ones; new files get a row in `docs/code-map.md`.
- Tests use `ORDER_TEST` from `TestSupport/SkirmishOrderTestHelpers.h`.

## Review Focus

- The anchor dies after the Group arrives: no flag should appear for a Group standing where it was sent (Task 1).
- A refused order (no room): the earlier line and flag stay as they were (Task 1).
- A Group that cannot reach its spot and settles elsewhere: the flag goes; it must not point somewhere the player never chose (covered by the goal match, check by eye).
- Hilly ground: the line must not sink into slopes between its 100 cm samples (owner check).
- Tactical view: the flag and its number must read from 45–60 degrees above (owner check).

## Setup

```bash
git worktree add worktrees/order-flag -b feature/order-flag dev
git -C worktrees/order-flag lfs pull
```

Run every command below inside `worktrees/order-flag`.

---

### Task 1: Remember what the player ordered

**Files:**
- Create: `Source/SkirmishSandbox/Player/SkirmishGivenOrdersComponent.{h,cpp}`
- Create: `Source/SkirmishSandbox/Player/Tests/GivenOrderTests.cpp`
- Modify: `Player/SkirmishOrderInputComponent.{h,cpp}`, `Player/SkirmishSelectionComponent.cpp` (`SetSquad`), `Player/SkirmishArrangeComponent.cpp` (`EnterMatch`), `Game/SkirmishController.cpp`, `docs/code-map.md`

**Produces:**

```cpp
class USkirmishGivenOrdersComponent : public UActorComponent
{
public:
    static constexpr double AtSpotCm = 200.0;
    // Move, AttackMove or Scout to a spot the player chose. Flag is the middle of the formation, on the ground.
    void Went(int32 Group, EGroupOrder Kind, const FVector2D& Goal, const FVector& Flag);
    void Aimed(int32 Group);    // at an enemy: a line, no flag
    void Left(int32 Group);     // Follow, Stop, Charge: neither
    void Replay();              // the match begins: every line shown again
    void Reset();
    TOptional<float> LineAge(int32 Group) const;   // seconds; unset without a line
    TOptional<FVector> FlagFor(int32 Group, const FGroupOrder& Order, const FVector& AnchorAt, bool bMoving) const;
};
```

Rules: `Went` replaces the remembered spots, except `Scout`, which keeps the one before it (at most two). `FlagFor` answers only for `Defend`, `Move`, `AttackMove`, `Scout` and `Attack`, only when `Order.Goal` is within `AtSpotCm` of a remembered spot, and not when the anchor is stopped within `AtSpotCm` of that spot.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Player.GivenOrders`

```cpp
ORDER_TEST(FGivenOrderTest, "Player.GivenOrders")
bool FGivenOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishGivenOrdersComponent& Given = *C->FindComponentByClass<USkirmishGivenOrdersComponent>();
    const UGroupCommandComponent& Commands = *C->GetMatch()->GetCommands();
    const auto Flag = [&](int32 Group)
    {
        const ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(Group);
        return Given.FlagFor(Group, Commands.GetOrder(Group), Anchor->GetActorLocation(), Anchor->GetMover()->HasMoveOrder());
    };

    TestFalse(TEXT("setup is nobody's order"), Given.LineAge(1).IsSet() || Flag(1).IsSet());
    C->GetSelection()->SelectAllForCommand();
    TestEqual(TEXT("ordered"), C->GetOrderInput()->OrderMoveTo(FVector(1500.f, 0.f, 0.f)), 2);
    TestTrue(TEXT("a line, just now"), Given.LineAge(1).IsSet() && *Given.LineAge(1) < 0.1f);
    if (!TestTrue(TEXT("a flag"), Flag(1).IsSet())) { return false; }
    const FVector Planted = *Flag(1);

    C->GetSelection()->SelectAllForCommand();
    TestEqual(TEXT("no room there"), C->GetOrderInput()->OrderMoveTo(FVector(50000.f, 0.f, 0.f)), 0);
    TestTrue(TEXT("refused: the flag stays put"), Flag(1).IsSet() && Flag(1)->Equals(Planted, 1.0));

    Skirmish.Tick(900);
    TestFalse(TEXT("there: no flag"), Flag(1).IsSet());
    FVector Centre = FVector::ZeroVector;
    const auto Members = C->GetSelection()->GetGroupMembers(1);
    for (const ASkirmishCharacter* Member : Members) { Centre += Member->GetActorLocation() / Members.Num(); }
    TestTrue(TEXT("it stood in the middle of the group"), FVector::Dist2D(Centre, Planted) < 100.0);

    C->GetSelection()->GetGroupAnchor(1)->Destroy();
    Skirmish.Tick(300);
    TestFalse(TEXT("a new anchor, still there: no flag"), Flag(1).IsSet());

    MoveGroupTo(C->GetMatch()->GetCommands(), 1, FVector2D(-600.f, 0.f));
    TestTrue(TEXT("away from it: back"), Flag(1).IsSet() && Flag(1)->Equals(Planted, 1.0));

    // A scout keeps the spot it will go back to.
    FGroupOrder Before = Commands.GetOrder(2);
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->OrderMoveTo(FVector(0.f, 900.f, 0.f), TOptional<float>(), EGroupOrder::Scout);
    TestTrue(TEXT("the earlier spot is remembered"), Given.FlagFor(2, Before, FVector(-600.f, 0.f, 0.f), false).IsSet());

    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->StopSelected();
    MoveGroupTo(C->GetMatch()->GetCommands(), 1, FVector2D(-600.f, -900.f));
    TestFalse(TEXT("stopped: neither line nor flag"), Given.LineAge(1).IsSet() || Flag(1).IsSet());

    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(1500.f, 1500.f));
    Skirmish.Tick(1);
    C->GetSelection()->SelectAllForCommand();
    FSkirmishAim Aim;
    Aim.Kind = ESkirmishAim::Enemy;
    Aim.Enemy = Enemy;
    Aim.Point = Enemy->GetActorLocation();
    TestTrue(TEXT("attack"), C->GetOrderInput()->OrderContext(Aim));
    TestTrue(TEXT("an attack: a line, no flag"), Given.LineAge(2).IsSet() && !Flag(2).IsSet());

    Skirmish.Tick(300);
    Given.Replay();
    TestTrue(TEXT("shown again"), Given.LineAge(2).IsSet() && *Given.LineAge(2) < 0.1f);
    SpawnCodes(Skirmish, TEXT("C1,M1,M1"));
    TestFalse(TEXT("a new squad forgets"), Given.LineAge(2).IsSet());
    return true;
}
```

- [ ] **Step 2: Run it**: `scripts/ue build`. Expected: `BUILD FAIL`, the component does not exist.
- [ ] **Step 3: Write the component** to the signatures above (state: `TMap<int32, {TOptional<double> At; TArray<spot> Spots;}>`, times from `GetWorld()->GetTimeSeconds()`), and create it in `ASkirmishController` beside `OrderInput`.
- [ ] **Step 4: Call it.** In the order input component, only for Groups whose `Issue` returned true: `OrderMoveTo` → `Went` with the mean of `FPlacedGroup::Members` on the ground; `OrderPriorityAttack` → `Aimed`; `OrderFollow`, `FollowCommander`, `ChargeSelected`, both paths of `StopSelected` → `Left`. `SetSquad` → `Reset`. `EnterMatch` → `Replay`.
- [ ] **Step 5: Run** `scripts/ue build && scripts/ue test SkirmishSandbox.Player.GivenOrders`. Expected: PASS. If an assertion about the world is wrong (distances, timings), measure and fix the setup, not the rule.
- [ ] **Step 6: Commit** `feat(player): remember what the player ordered, for lines and flags`

---

### Task 2: No preview from selection alone

**Files:**
- Modify: `Player/SkirmishOrderInputComponent.{h,cpp}` (`UpdateOrderPreview`), `UI/SkirmishHUD.cpp` (`DrawPlacement`)
- Test: `Player/Tests/GivenOrderTests.cpp`

**Produces:** `bool WantsPreview() const;` — ordering allowed, someone to order, and an order armed or being placed.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.Player.PreviewOnlyWhenPlacing`

```cpp
C->GetSelection()->SelectAllForCommand();
TestFalse(TEXT("chosen alone"), Input.WantsPreview());
Input.ArmOrder(EKeys::T, EOrderVerb::Move);
TestTrue(TEXT("T waits"), Input.WantsPreview());
Input.Disarm();
TestFalse(TEXT("put away"), Input.WantsPreview());
FSkirmishAim Ground;
Ground.Kind = ESkirmishAim::Ground;
Ground.Point = FVector(600.f, 0.f, 0.f);
Input.BeginOrder(Ground);
TestTrue(TEXT("button held"), Input.WantsPreview());
```

- [ ] **Step 2: Run** `scripts/ue build`. Expected: FAIL, no `WantsPreview`.
- [ ] **Step 3: Implement** it from the existing condition in `UpdateOrderPreview`, replacing `Selection().GetRecipients().Num() == 0 && !IsArmed() && !IsPlacing()` with `!IsArmed() && !IsPlacing()`.
- [ ] **Step 4: In `DrawPlacement`** delete the thin path block ("The way there") and draw the label only when the state is not `Valid`.
- [ ] **Step 5: Run** `scripts/ue build && scripts/ue test --changed`. Expected: PASS.
- [ ] **Step 6: Commit** `feat(input): show the order preview only while placing`

---

### Task 3: Line opacity and flags in the HUD state

**Files:**
- Modify: `UI/SkirmishHudState.{h,cpp}`, `UI/SkirmishHudWidgets.cpp` (`RefreshPlaces`)
- Test: `UI/Tests/HudStateTests.cpp`

**Consumes:** `LineAge`, `FlagFor` (Task 1).

**Produces:**

```cpp
struct FSkirmishFlagView { int32 Number = 0; FLinearColor Color = FLinearColor::White; FVector At = FVector::ZeroVector; };
// FSkirmishGroupView: float LineAlpha = 0.f; TOptional<FVector> Flag;
// FSkirmishHudState:  static constexpr float LineSeconds = 3.f, LineFadeSeconds = 0.5f; TArray<FSkirmishFlagView> Flags;
SKIRMISHSANDBOX_API bool NeedsDestinationPlate(const FSkirmishGroupView& Group);   // only an attack on one enemy
```

`Flags` holds one per planted flag, plus one per Group of the preview at the mean of its spots; a previewed Group's planted flag is left out *(call)*.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.UI.Hud.OrderMarks`

```cpp
C->GetSelection()->SelectAllForCommand();
C->GetOrderInput()->OrderMoveTo(FVector(1800.f, 0.f, 0.f));
const auto Group1 = [&]() { return *BuildHudState(*C).Groups.FindByPredicate([](const FSkirmishGroupView& G) { return G.Number == 1; }); };
TestEqual(TEXT("full"), Group1().LineAlpha, 1.f);
TestEqual(TEXT("two flags"), BuildHudState(*C).Flags.Num(), 2);
TestTrue(TEXT("no plate for a place"), !NeedsDestinationPlate(Group1()));
Skirmish.Tick(195);   // 3.25 s
TestEqual(TEXT("half faded"), Group1().LineAlpha, 0.5f, 0.05f);
Skirmish.Tick(30);
TestEqual(TEXT("gone"), Group1().LineAlpha, 0.f);
TestEqual(TEXT("flags stay"), BuildHudState(*C).Flags.Num(), 2);
C->GetSelection()->SelectAllForCommand();
C->GetOrderInput()->OrderMoveTo(FVector(1800.f, 0.f, 0.f));
TestEqual(TEXT("the same order again shows it again"), Group1().LineAlpha, 1.f);
C->GetSelection()->SelectAllForCommand();
C->GetOrderInput()->PreviewPlacement(FVector(1000.f, 900.f, 0.f), 0.f);
TestEqual(TEXT("the preview's flags replace them"), BuildHudState(*C).Flags.Num(), 2);
```

- [ ] **Step 2: Run** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement.** `LineAlpha = clamp(1 - (age - LineSeconds) / LineFadeSeconds, 0, 1)`, 0 without an age. `RefreshPlaces` stands the plate only when `NeedsDestinationPlate` (the `Helping` and sighting plates and the off-screen arrows stay).
- [ ] **Step 4: Run** `scripts/ue build && scripts/ue test --changed`. Expected: PASS. A test that expected a ground plate is updated to expect a flag.
- [ ] **Step 5: Commit** `feat(ui): line fade and order flags in the HUD state`

---

### Task 4: Materials

**Files:**
- Create: `scripts/create_order_materials.py` (pattern: `scripts/create_ghost_material.py`), `Content/UI/Materials/M_OrderLine.uasset`, `M_OrderFlag.uasset`
- Test: `UI/Tests/OrderMarkTests.cpp`
- Modify: `docs/development-workflow.md` (how to rebuild them)

Both: translucent, unlit, two sided, `VertexColor` RGB → emissive, vertex alpha → opacity. `M_OrderFlag` also sets `disable_depth_test` and multiplies opacity by `lerp(0.35, 1.0, saturate((SceneDepth - PixelDepth) * 0.1))`, so covered parts are faint.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.UI.OrderMarks.Materials`: both load from `/Game/UI/Materials/`, are `BLEND_Translucent`; only the flag has `bDisableDepthTest`.
- [ ] **Step 2: Run** `scripts/ue build && scripts/ue test SkirmishSandbox.UI.OrderMarks`. Expected: FAIL, no assets.
- [ ] **Step 3: Write the script and run** `scripts/ue py scripts/create_order_materials.py`. Expected: two `saved` lines.
- [ ] **Step 4: Run** the test again. Expected: PASS.
- [ ] **Step 5: Commit** `feat(ui): materials for order lines and flags` (the assets go through Git LFS).

---

### Task 5: The painted line

**Files:**
- Create: `UI/SkirmishRouteRibbon.{h,cpp}`
- Modify: `UI/SkirmishHUD.{h,cpp}` (`DrawRoutes` removed), `UI/Tests/OrderMarkTests.cpp`, `docs/code-map.md`

**Produces:**

```cpp
struct FSkirmishShape { TArray<FVector> Vertices; TArray<int32> Triangles; TArray<FLinearColor> Colors; };
SKIRMISHSANDBOX_API FSkirmishShape BuildRouteStrip(TConstArrayView<FVector> Route, TFunctionRef<double(const FVector2D&)> HeightAt,
    const FLinearColor& Color, float Alpha);
class USkirmishRouteRibbon : public UProceduralMeshComponent { public: void Show(TConstArrayView<FSkirmishGroupView> Groups, const AGeneratedMap* Map); };
```

Shape: each inner corner cut back `min(200 cm, half the leg)` and bridged with a quadratic curve; samples at most 100 cm apart, 6 cm above `HeightAt`; four vertices across at -30, -18, +18, +30 cm with alpha 0, a, a, 0, where `a = 0.75 * Alpha`, scaled by `min(1, distance from start / 200)`. The end is the Group's `Flag` when set, else the last route point. Flat arena height is 0.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.UI.OrderMarks.Line`

```cpp
const auto Height = [](const FVector2D& P) { return 0.1 * P.X; };
const TArray<FVector> Route = { FVector(0, 0, 96), FVector(1000, 0, 0), FVector(1000, 1000, 0) };
const FSkirmishShape Line = BuildRouteStrip(Route, Height, FLinearColor::Red, 1.f);
if (!TestTrue(TEXT("built"), Line.Vertices.Num() > 8 && Line.Colors.Num() == Line.Vertices.Num())) { return false; }
double Corner = TNumericLimits<double>::Max(), Start = Corner, End = Corner;
float Strongest = 0.f;
for (int32 i = 0; i < Line.Vertices.Num(); ++i)
{
    const FVector& V = Line.Vertices[i];
    TestEqual(TEXT("on the ground"), V.Z, Height(FVector2D(V)) + 6.0, 0.1);
    Corner = FMath::Min(Corner, FVector::Dist2D(V, Route[1]));
    Start = FMath::Min(Start, FVector::Dist2D(V, Route[0]));
    End = FMath::Min(End, FVector::Dist2D(V, Route[2]));
    Strongest = FMath::Max(Strongest, Line.Colors[i].A);
}
TestTrue(TEXT("the corner is rounded"), Corner > 20.0);
TestTrue(TEXT("from the group to the goal"), Start < 40.0 && End < 40.0);
TestEqual(TEXT("see-through"), Strongest, 0.75f, 0.01f);
TestEqual(TEXT("fades in"), Line.Colors[1].A, 0.f);
TestEqual(TEXT("faded away"), BuildRouteStrip(Route, Height, FLinearColor::Red, 0.f).Vertices.Num(), 0);
TestEqual(TEXT("no way, no line"), BuildRouteStrip({ Route[0] }, Height, FLinearColor::Red, 1.f).Vertices.Num(), 0);
```

- [ ] **Step 2: Run** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement** the function and component: one mesh section per Group, rebuilt each frame, no collision, no shadow; a missing material logs one warning and draws nothing.
- [ ] **Step 4: Host it.** The HUD actor is hidden in game, so spawn a plain actor from `ASkirmishHUD` to hold the component; feed it in the match and while arranging, hide it otherwise. Delete `DrawRoutes`.
- [ ] **Step 5: Run** `scripts/ue build && scripts/ue test --changed`. Expected: PASS.
- [ ] **Step 6: Commit** `feat(ui): order routes as a fading line painted on the ground`

---

### Task 6: The flag

**Files:**
- Create: `UI/SkirmishOrderFlag.{h,cpp}`
- Modify: `UI/SkirmishHUD.{h,cpp}`, `UI/Tests/OrderMarkTests.cpp`, `docs/code-map.md`

**Consumes:** `FSkirmishShape` (Task 5), `FSkirmishHudState::Flags` (Task 3), `M_OrderFlag` (Task 4).

**Produces:**

```cpp
SKIRMISHSANDBOX_API FSkirmishShape BuildOrderFlag(int32 Number, const FLinearColor& Color);   // pole up +Z, face +X
class USkirmishOrderFlag : public UProceduralMeshComponent { public: void Plant(const FSkirmishFlagView& Flag, const FVector& Eye, const FRotator& Look); };
```

Shape: pole 250 × 6 cm; cloth 110 × 70 cm from the top, toward -Y (the viewer's right); the number as seven-segment strokes 30 × 50 cm, 8 cm thick, cream, one quad each, appended last so they paint on top. `0` draws `C`.
`shortcut: seven-segment digits, replace with drawn numerals if the owner dislikes the look`.

`Plant` turns the face and up axes to the camera (`MakeFromXZ(-Look.Vector(), camera up)`) and scales by `max(1, distance / 2000)`.

- [ ] **Step 1: Write the failing test** `SkirmishSandbox.UI.OrderMarks.Flag`

```cpp
const FSkirmishShape One = BuildOrderFlag(1, FLinearColor::Blue);
TestEqual(TEXT("8 has five strokes more than 1"), BuildOrderFlag(8, FLinearColor::Blue).Vertices.Num() - One.Vertices.Num(), 20);
TestEqual(TEXT("C two more"), BuildOrderFlag(0, FLinearColor::Blue).Vertices.Num() - One.Vertices.Num(), 8);
TestTrue(TEXT("in the group's colour"), One.Colors.Contains(FLinearColor::Blue));
const FBox Box(One.Vertices);
TestTrue(TEXT("stands on the ground, over heads"), FMath::IsNearlyZero(Box.Min.Z) && Box.Max.Z >= 250.0);
for (const int32 Index : One.Triangles) { TestTrue(TEXT("index in range"), One.Vertices.IsValidIndex(Index)); }
```

- [ ] **Step 2: Run** `scripts/ue build`. Expected: FAIL.
- [ ] **Step 3: Implement**; the HUD keeps one component per entry of `State.Flags` and hides the spares.
- [ ] **Step 4: Run** `scripts/ue build && scripts/ue test --changed`. Expected: PASS.
- [ ] **Step 5: Commit** `feat(ui): planted order flags`

---

### Task 7: Documents and hand-over

**Files:** `docs/architecture.md`, `docs/decisions.md`, `docs/current-state.md`, `docs/game-design.md` (the "command line to its destination" sentence)

- [ ] **Step 1:** Update the four pages. In current-state, record only what was observed.
- [ ] **Step 2:** Commit, merge the latest `dev` into the branch.
- [ ] **Step 3:** Run `scripts/ue test --changed`, then the build with `-DisableAdaptiveUnity` (command in `docs/development-workflow.md`). Expected: PASS both.
- [ ] **Step 4:** Give the owner the `.uproject` path for the play check: line width, colour and timing; flag size and number at distance; faint show-through behind trees and hills; both views; an order given while arranging. Report files left for the full run and any over 600 lines (`SkirmishOrderInputComponent.cpp` already is).
- [ ] **Step 5:** Merge into `dev` only after the owner approves.
