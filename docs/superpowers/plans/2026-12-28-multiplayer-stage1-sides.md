# Multiplayer Stage 1: Separate the Sides Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The match no longer belongs to the player's controller, and the game can be played from side 1 as well as side 0. No networking; a normal solo match (side 0) plays as before.

**Architecture:** The two rosters, the two order components, battle, sight and match move to a new `ASkirmishGameState`, which stage 2 will replicate. `USkirmishMatchComponent` gets a *local side*: `GetCommands()` keeps meaning "mine" and `GetEnemyCommands()` "theirs", so most callers do not change; only code that hard-codes side 0 does.

**Tech Stack:** Unreal 5.9, C++, Unreal automation tests run by `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-28-multiplayer-network-design.md](../specs/2026-12-28-multiplayer-network-design.md), "Order of work", stage 1.

## Global Constraints

- No networking code: no replication, RPCs or Steam.
- Passes when all existing tests pass and a solo match plays as before. Do not change existing test assertions.
- Reading may say "mine" (`GetCommands()`, `GetEnemyCommands()`); anything that changes the match names the side: `GetSideCommands(GetLocalSide())` for orders, hold fire, the controlled Group, placement and `SetCharacters`, and the side argument of `Pick`. Task 2 changes those calls in order input, selection and arranging.
- Side 0 is the default. Sides are absolute (0, 1) in rosters, battle, sight and figures; "mine/theirs" exists only through the match component's local side.
- Layering (`docs/architecture.md`): `Player` must not include `Game`. `check_boundaries.py` runs in every test run and needs `docs/code-map.md` updated for new files.
- Use `/ponytail:ponytail` for every code change (AGENTS.md).
- Commit only the files a task names; the working tree holds unrelated art and doc changes.
- Close the editor before `scripts/ue test`. All paths below are under `Source/SkirmishSandbox/`.

## Review Focus

- Going back to side 0 after playing side 1 (or entering the sandbox): no figure stays wrongly hidden or wrongly drawn. Test in Task 3.
- Rematch from side 1: the kept layout lands in side 1's start area. Test in Task 5.
- Giving up from side 1: it is a defeat for side 1. Test in Task 4.
- A target picked by click from side 1 is the one struck. Test in Task 2.
- A wiped-out own Group on side 1 is reported as lost, not as "enemy destroyed". Test in Task 4.

## Not in this stage

The team builder, map choice and `-SandboxEnemyTeam` still serve one player. `Match->Advance` stays in the controller's tick. Stage 2 handles all three, plus a second played side.

---

### Task 1: Move the match to the game state

**Files:**
- Create: `Game/SkirmishGameState.h`, `Game/SkirmishGameState.cpp`, `Match/Tests/MatchSidesTests.cpp`
- Modify: `Game/SkirmishController.{h,cpp}`, `Game/SkirmishGameMode.cpp`, `Match/SkirmishMatchComponent.{h,cpp}`, `docs/code-map.md`
- Modify (lookup only): every `FindComponentByClass<USkirmishMatchComponent>` in `Player/`, `Sandbox/SandboxTestComponent.cpp`, `UI/SkirmishHudState.cpp`, `UI/SkirmishMenuWidgets.cpp`

**Interfaces:**
- Produces: `class ASkirmishGameState : public AGameStateBase` with `USkirmishMatchComponent* GetMatch() const`. It creates and wires `Roster`, `EnemyRoster`, `Commands`, `EnemyCommands`, `Battle`, `Sight`, `Match` (the `Setup` calls move from the controller's `PostInitializeComponents`).
- Produces: `static USkirmishMatchComponent* USkirmishMatchComponent::Find(const UWorld* World)` (game state's component, or nullptr).
- Unchanged: `ASkirmishController::GetMatch()`, which now returns the game state's match.

- [ ] **Step 1: Write the failing test** in `Match/Tests/MatchSidesTests.cpp` (include `TestSupport/SkirmishOrderTestHelpers.h`; `#define SIDES_TEST(Class, Name) ORDER_TEST(Class, "Match.Sides." Name)`)

```cpp
SIDES_TEST(FSidesOwnerTest, "MatchLivesOnTheGameState")
bool FSidesOwnerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    TestTrue(TEXT("found from the world"), Match && Match == USkirmishMatchComponent::Find(Skirmish.World));
    TestTrue(TEXT("owned by the game state"), Match && Match->GetOwner() == Skirmish.World->GetGameState());
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue test SkirmishSandbox.Match.Sides`. Expected: `BUILD FAIL` (`Find` is not a member).
- [ ] **Step 3: Implement.** Set `GameStateClass = ASkirmishGameState::StaticClass()` in the game mode. The controller keeps its own `Match` pointer, taken from the game state in `PostInitializeComponents` before the delegate bindings, which stay on the controller in their current order (`Sandbox` before `Flow` on `OnOver`). `Posts` stays on the controller.
- [ ] **Step 4:** Run `scripts/ue test`. Expected: `TESTS PASS`, including the new test.
- [ ] **Step 5:** Commit: `refactor: move the match from the controller to the game state`.

### Task 2: A local side in the match

**Files:**
- Modify: `Match/SkirmishMatchComponent.{h,cpp}`, `Match/SkirmishFieldComponent.cpp`, `Combat/SkirmishBattleComponent.{h,cpp}`, `Game/SkirmishController.cpp`, `Player/SkirmishOrderInputComponent.cpp`, `Player/SkirmishSelectionComponent.cpp`, `Player/SkirmishArrangeComponent.cpp`, `Sandbox/SandboxTestComponent.cpp`, `Sandbox/SandboxCombatLog.cpp`
- Test: `Match/Tests/MatchSidesTests.cpp`

**Interfaces:**
- Produces on `USkirmishMatchComponent`: `void SetLocalSide(int32 Side)` (call before Teams are spawned), `int32 GetLocalSide() const`, `UGroupCommandComponent* GetSideCommands(int32 Side) const`. `GetCommands()` returns the local side's, `GetEnemyCommands()` the other's. `void ResetSight()` calls `Sight->SetSides(side 0, side 1)`.
- `Field(const TArray<ASkirmishCharacter*>& First, const TArray<ASkirmishCharacter*>& Second, const FArmyTeam* FirstTeam, const FArmyTeam* SecondTeam)`: arguments by side. The side that is not local gets `SetCharacters(..., false)`; `OnSidesChanged` carries the local side's figures and Team.
- `SetEnemySquad(Squad)` keeps its meaning: the non-local side.
- `USkirmishFieldComponent::SpawnTeams(Match, Mine, Theirs)`: side `s` gets `s == local ? Mine : Theirs`; zone, facing and packing already follow `s`. `ClearMatchActors` destroys figures not on the local side.
- Battle: `void Pick(int32 Side, int32 Group, int32 EnemyGroup)`, `int32 GetPick(int32 Side, int32 Group) const`.

- [ ] **Step 1: Write the failing tests**

```cpp
// The sandbox squad's world, then a real Team each side with this machine on side 1.
static void PlayAsSecond(FSkirmishTestWorld& Skirmish)
{
    Skirmish.Controller->GetMatch()->SetLocalSide(1);
    SpawnCodes(Skirmish, TEXT("C1S1M1"));
}

SIDES_TEST(FSidesSecondTest, "PlaysAsTheSecondSide")
bool FSidesSecondTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    ASkirmishController* C = Skirmish.Controller;
    const ASkirmishCharacter* Me = Cast<ASkirmishCharacter>(C->GetPawn());
    if (!TestNotNull(TEXT("possessed"), Me)) { return false; }
    TestEqual(TEXT("my side"), Me->GetSide(), 1);
    TestTrue(TEXT("at the +X end"), Me->GetActorLocation().X > 0.0);
    TestTrue(TEXT("facing the enemy"), FMath::IsNearlyEqual(FMath::Abs(FRotator::NormalizeAxis(C->GetControlRotation().Yaw)), 180.0, 1.0));
    TestTrue(TEXT("mine are side 1"), C->GetMatch()->GetCommands() == C->GetMatch()->GetSideCommands(1));
    TestTrue(TEXT("mine follow"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Follow);
    TestTrue(TEXT("theirs defend"), C->GetMatch()->GetEnemyCommands()->GetOrder(1).Kind == EGroupOrder::Defend);
    return true;
}

SIDES_TEST(FSidesPickTest, "PickIsPerSide")
bool FSidesPickTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    USkirmishBattleComponent* Battle = Skirmish.Controller->GetMatch()->GetBattle();
    Battle->Pick(1, 1, 2);
    TestEqual(TEXT("side 1's pick"), Battle->GetPick(1, 1), 2);
    TestEqual(TEXT("side 0 untouched"), Battle->GetPick(0, 1), static_cast<int32>(INDEX_NONE));
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue test SkirmishSandbox.Match.Sides`. Expected: `BUILD FAIL`.
- [ ] **Step 3: Implement.** Replace each absolute use of `Commands`/`EnemyCommands` with a side-indexed one: the `OnSpotted` lambda, `OnStruck`, `SetSides`, `UpdateOutcome` (first = side 0), and `Arrange`'s `Sight->SetSides` call (use `ResetSight()`). In `SandboxCombatLog.cpp:30` use `GetSideCommands(Side)`. In the controller bind `OnWiped` through `GetSideCommands(0/1)->GetRoster()`, and set control yaw to 180 in `TakeSides` on side 1. `USandboxTestComponent` sets the local side to 0 before it fields a fight. Order input and selection pass the local side to `Pick`/`GetPick`.
- [ ] **Step 4:** Run `scripts/ue test`. Expected: `TESTS PASS`. Existing calls to `Pick`/`GetPick`/`Field` in tests may gain arguments; assertions do not change.
- [ ] **Step 5:** Commit: `refactor: give the match a local side`.

### Task 3: Sight, visibility and paths follow the local side

**Files:**
- Modify: `Sight/SkirmishSightComponent.{h,cpp}`, `Characters/SkirmishCharacter.{h,cpp}`, `Map/MapBlocker.h`, `Map/GeneratedMap.{h,cpp}`, `Match/SkirmishMatchComponent.cpp`, `Player/SkirmishOrderInputComponent.cpp:398`, `Player/SkirmishArrangeComponent.cpp:111,137,366`
- Test: `Match/Tests/MatchSidesTests.cpp`

**Interfaces:**
- Consumes: `GetLocalSide()`, `ResetSight()`.
- Produces: `int32 USkirmishSightComponent::ViewSide` (default 0): whose minimap ground is scouted, whose first sightings raise `OnNewEnemy`, and what `HasEverSeen(Group)` refers to (groups of `1 - ViewSide`).
- `void ASkirmishCharacter::SetViewerSide(int32)` (default 0); `ApplyVisibility` never hides the viewer's own side.
- `void AGeneratedMap::SetViewerSide(int32)` (default 0): `GetPathfinder(ViewerSide)` has blocks, the other side plans on the bare grid as today. `IMapBlocker::MapBlock(int32 ForSide)` returns a block only for a seen, living figure not on `ForSide`.
- `USkirmishMatchComponent::SetSides` and `ResetSight` hand the local side to sight, map and every figure.

- [ ] **Step 1: Write the failing test**

```cpp
SIDES_TEST(FSidesSightTest, "SeesFromTheLocalSide")
bool FSidesSightTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    for (int32 Group = 0; Group < 3; ++Group)
    {
        MoveGroupTo(Match->GetCommands(), Group, FVector2D(1900.0, -600.0 + 600.0 * Group));
        MoveGroupTo(Match->GetEnemyCommands(), Group, FVector2D(-1900.0, -600.0 + 600.0 * Group));
    }
    Match->GetSight()->bRevealAll = false;
    Match->ResetSight();
    const ASkirmishCharacter* Mine = Match->GetCommands()->GetRoster()->GetAnchor(0);
    const ASkirmishCharacter* Theirs = Match->GetEnemyCommands()->GetRoster()->GetAnchor(0);
    TestFalse(TEXT("mine drawn though unseen"), Mine->IsHidden());
    TestTrue(TEXT("theirs not drawn at 38 m"), Theirs->IsHidden());

    // Back on side 0 the same figures swap.
    Match->SetLocalSide(0);
    Match->ResetSight();
    TestFalse(TEXT("side 0 drawn"), Theirs->IsHidden());
    TestTrue(TEXT("side 1 not drawn"), Mine->IsHidden());
    return true;
}
```

Also add `SIDES_TEST(FSidesPathTest, "WalksRoundSeenEnemies")`, modelled on `Sight/Tests/SkirmishSightPlayTests.cpp:250-270` with local side 1 and the roles swapped: `TestTrue` that `GetPathfinder(1).IsWayOpen` is true through a hidden side-0 figure, false once it is seen.

- [ ] **Step 2:** Run `scripts/ue test SkirmishSandbox.Match.Sides`. Expected: `BUILD FAIL`.
- [ ] **Step 3: Implement** as in Interfaces. Replace `Side == 1` / `Sides[0]` in the sight component with `1 - ViewSide` / `Sides[ViewSide]`; `bEnemiesChanged` covers both sides. Leave `FMapPathfinder`'s own `Side` member alone: it is the grid width, not a team.
- [ ] **Step 4:** Run `scripts/ue test`. Expected: `TESTS PASS`.
- [ ] **Step 5:** Commit: `refactor: sight, visibility and paths follow the local side`.

### Task 4: Result, alerts, targeting and HUD follow the local side

**Files:**
- Modify: `Match/SkirmishMatch.{h,cpp}`, `Player/SkirmishFlowComponent.cpp:63,70`, `UI/SkirmishMenuWidgets.cpp:567`, `Player/SkirmishAlertComponent.cpp:31,62`, `Player/SkirmishOrderInputComponent.cpp:107,404`, `Player/SkirmishDebug.cpp:156`, `UI/SkirmishHudState.cpp:116,310,318`
- Test: `Match/Tests/MatchSidesTests.cpp`

**Interfaces:**
- Produces: `ESkirmishOutcome SkirmishOutcomeFor(ESkirmishOutcome Outcome, int32 Side)`: unchanged for side 0; swaps `FirstWins`/`SecondWins` for side 1. `GetOutcome()` stays absolute (first = side 0); the result heading and the `SANDBOX_MATCH` log pass it through this.
- `GiveUp` ends with the other side winning. `NoteBlow` alerts for blows from `1 - local`; `NoteWiped(Side, Group)` treats `Side == local` as a loss.

- [ ] **Step 1: Write the failing tests**

```cpp
SIDES_TEST(FSidesResultTest, "GivingUpOnSideOneIsADefeat")
bool FSidesResultTest::RunTest(const FString&)
{
    TestTrue(TEXT("swapped"), SkirmishOutcomeFor(ESkirmishOutcome::FirstWins, 1) == ESkirmishOutcome::SecondWins);
    TestTrue(TEXT("draw stays"), SkirmishOutcomeFor(ESkirmishOutcome::Draw, 1) == ESkirmishOutcome::Draw);
    TestTrue(TEXT("side 0 unchanged"), SkirmishOutcomeFor(ESkirmishOutcome::FirstWins, 0) == ESkirmishOutcome::FirstWins);
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    Skirmish.Controller->GetFlow()->GiveUp();
    TestTrue(TEXT("side 0 won"), Skirmish.Controller->GetMatch()->GetOutcome() == ESkirmishOutcome::FirstWins);
    return true;
}

SIDES_TEST(FSidesAlertTest, "OwnWipeOnSideOneIsALoss")
bool FSidesAlertTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 100000);
    const TArray<FSkirmishAlertEntry> Alerts = C->GetAlerts()->GetAlerts();
    TestTrue(TEXT("lost"), Alerts.ContainsByPredicate([](const FSkirmishAlertEntry& A) { return A.Kind == ESkirmishAlert::Lost; }));
    TestFalse(TEXT("not an enemy"), Alerts.ContainsByPredicate([](const FSkirmishAlertEntry& A) { return A.Kind == ESkirmishAlert::EnemyDestroyed; }));
    return true;
}
```

Add `SIDES_TEST(FSidesHudTest, "HudShowsSideZeroAsTheEnemy")`: after `PlayAsSecond`, build the HUD state the way `UI/Tests/HudStateTests.cpp` does, and assert `State.Enemies.Num() == 3` and every `State.SeenEnemies` point has `X < 0`. `bRevealAll` is on in the test world, so all side-0 figures count as seen.

- [ ] **Step 2:** Run `scripts/ue test SkirmishSandbox.Match.Sides`. Expected: `BUILD FAIL`.
- [ ] **Step 3: Implement** as in Interfaces; in the listed files replace literal `0`/`1` side tests with the local side.
- [ ] **Step 4:** Run `scripts/ue test`. Expected: `TESTS PASS`.
- [ ] **Step 5:** Commit: `refactor: result, alerts, targeting and HUD follow the local side`.

### Task 5: Arranging, cameras and minimap from side 1

**Files:**
- Modify: `Player/SkirmishArrangeComponent.cpp`, `Match/SkirmishFieldComponent.cpp` (`FocusBuilderCamera`), `Game/SkirmishLaunchOptions.cpp`, `UI/SkirmishHudState.{h,cpp}`, `UI/SkirmishHudWidgets.cpp`, `docs/development-workflow.md`
- Test: `Match/Tests/MatchSidesTests.cpp`

**Interfaces:**
- On side 1: `StartZones[1]` replaces `StartZones[0]` everywhere in arranging (drop check, camera, pan, kept layout); the top-down camera has yaw 180; `ViewLeadCm` and the pan input are negated. The builder camera is mirrored in X with yaw 180.
- Minimap turned half a circle on side 1, so your start is at the bottom: `FSkirmishHudState` gains `bool bMapTurned`; `FVector2D WorldToMinimap(const FVector2D& World, float SizeCm, bool bTurned = false)` negates `World` when turned (every call in the minimap widget passes the state's flag); the widget reverses the picture's pixel array after `GrayUnseen`, and remakes it when the flag changes.
- Produces: launch flag `-SandboxSide=1` (non-shipping), applied before the menus or Teams.

- [ ] **Step 1: Write the failing test.** `OpenArranging` ends on the builder's start, so set the side first.

```cpp
SIDES_TEST(FSidesArrangeTest, "ArrangesInItsOwnArea")
bool FSidesArrangeTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);   // generated map
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->SetLocalSide(1);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("C1S1M1")))) { return false; }
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FBox2D Zone = Map->GetPlan().StartZones[1];
    const auto AllInZone = [&]()
    {
        for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
        {
            if (!Zone.IsInside(FVector2D(C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation()))) { return false; }
        }
        return true;
    };
    TestTrue(TEXT("placed in zone 1"), AllInZone());
    const AActor* View = C->GetViewTarget();
    TestTrue(TEXT("camera over zone 1"), View->GetActorLocation().X > 0.0);
    TestTrue(TEXT("enemy end up"), FMath::IsNearlyEqual(FMath::Abs(FRotator::NormalizeAxis(View->GetActorRotation().Yaw)), 180.0, 1.0));
    C->GetArrange()->BeginMatch();
    C->GetFlow()->GiveUp();
    C->GetFlow()->Rematch();
    TestTrue(TEXT("rematch keeps zone 1"), C->GetFlow()->IsArranging() && AllInZone());
    return true;
}
```

(Match the test world's constructor argument for a generated map; see `TestSupport/SkirmishTestWorld.h:60-90`. Rematch builds a new map: take `Zone` again if the start zones differ between seeds.)

Also:

```cpp
SIDES_TEST(FSidesMinimapTest, "MinimapTurnsForSideOne")
bool FSidesMinimapTest::RunTest(const FString&)
{
    const FVector2D At(1000.0, 500.0);
    TestTrue(TEXT("turned is the opposite point"), WorldToMinimap(At, 4000.f, true).Equals(FVector2D(1.0, 1.0) - WorldToMinimap(At, 4000.f), 1e-6));
    return true;
}
```

- [ ] **Step 2:** Run `scripts/ue test SkirmishSandbox.Match.Sides`. Expected: `BUILD FAIL` (`WorldToMinimap` takes two arguments).
- [ ] **Step 3: Implement** as in Interfaces; document the flag in `docs/development-workflow.md` next to the other sandbox flags.
- [ ] **Step 4:** Run `scripts/ue test`. Expected: `TESTS PASS`.
- [ ] **Step 5:** Commit: `feat: arrange and view from the second side`.

### Task 6: Verify and record

**Files:**
- Modify: `docs/architecture.md`, `docs/code-map.md`, `docs/current-state.md`

- [ ] **Step 1:** Run the editor build with `-DisableAdaptiveUnity` (command in `docs/development-workflow.md`). Expected: success.
- [ ] **Step 2:** Run `scripts/ue test`. Expected: `TESTS PASS`.
- [ ] **Step 3:** Ask the owner to play one match normally and one with `-SandboxSide=1`: menu, builder, arrange, fight, result, rematch. Record only what was observed.
- [ ] **Step 4:** In `docs/architecture.md`, move match, sight, battle and orders from the controller to the game state, describe the local side, and replace the "Boundaries" note with a link to the design. Record the verification in `docs/current-state.md` (keep the owner's uncommitted lines there).
- [ ] **Step 5:** Commit only the hunks this stage wrote: `docs: record the separation of sides`.
