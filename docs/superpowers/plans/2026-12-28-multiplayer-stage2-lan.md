# Multiplayer stage 2 (two players on a local network) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

> Rechecked against the code on 2026-12-28, after the [computer opponent](2026-12-28-computer-opponent.md) was built.

**Goal:** Two machines on a local network play a whole match, and the guest never receives an enemy it cannot see.

**Architecture:** A listen server owns the one real match (stage 1's `ASkirmishGameState`). Figures replicate with per-viewer relevancy; each player's private data (orders, Group health, markers) travels on their own player controller, which only they receive. The guest fills the same roster, command, sight and battle components from that data, so the HUD reads them unchanged; its changes to them are sent to the host as requests.

**Tech Stack:** Unreal 5.9 C++, one module (`SkirmishSandbox`), legacy (non-Iris) replication, automation tests through `scripts/ue`. No new engine plugins or modules.

**Spec:** [docs/superpowers/specs/2026-12-28-multiplayer-network-design.md](../specs/2026-12-28-multiplayer-network-design.md), stage 2.

## Global Constraints

- The computer opponent plays solo matches only, a listen host with no guest included. A two-player match has none: `USkirmishMatchComponent::GetOpponentSide()` is unset.
- "A guest's machine never receives an enemy it cannot see." Sending hidden information and merely not drawing it is an anti-goal.
- "The same build still plays alone ... through the same code, as a host with no guest." Standalone behaviour does not change; all existing tests keep passing.
- "Playable at 150 ms round trip with 1% packet loss."
- "Host to guest under 20 KB/s averaged over a match, under 40 KB/s in the worst second." Over that after tuning update rates: stop and ask (approach B is a redesign).
- Arranging limit 90 s, "then the layout as it stands".
- The match menu does not pause.
- Neither player chooses the map: a random one is picked when the guest joins, both see the same preview, and neither can regenerate it.
- Building the Team has no time limit and shows "Waiting for the other player". Arranging shows the 90 s countdown and when the other player is ready.
- A player who leaves or drops ends the match with no result, and the one remaining reads "The other player left. No result": the host on its waiting screen, the guest on its main menu. Giving up is a loss with the result screen.
- A friend elsewhere joins over a virtual private network (Tailscale); there is no code for it.
- No Steam, lobby, invite or rejoin: stage 3. A plain Windows package for a friend is part of stage 2, as are Host and Join buttons in the main menu; Windows setup comes after the networking (owner, 2026-12-28). Join is `?listen` and an IP address on the command line. A guest who drops ends the match with no result.
- Area layering (`scripts/lib/check_boundaries.py`): Army, Map, Movement, Characters, Combat, Sight, Orders, Match, Player, Sandbox, UI, Game. An area includes only itself and earlier ones. Every new source file gets a row in `docs/code-map.md`.
- Tests are named `SkirmishSandbox.<Area>.<Name>` and live in `<Area>/Tests/`.
- Work on `dev`, commit per task, never push or merge `main`, no worktrees. Leave any uncommitted work of the owner's alone.
- `Player/SkirmishOrderInputComponent.cpp` is 630 lines and `UI/SkirmishMenuWidgets.cpp` 576: do not grow the first; warn the owner if the second passes 600. `Match/Tests/MatchOpponentTests.cpp` is 568: new tests go in other files.

"Run the area" below means `scripts/ue build && scripts/ue test SkirmishSandbox.<Area>` (a filtered run does not build). "Run everything" means `scripts/ue test`.

## Review Focus

- A stale or dishonest request (dead Group, unseen or friendly target, goal off the map, arrange spot outside the start area): refused, nothing changes. Task 4.
- A guest joining after the host has played the computer: the computer gives no orders to either side. Task 5.
- A third player, or a guest joining while the host is already in a solo match: turned away, the running game unaffected. Task 5.
- A player leaving while arranging or while a rematch vote waits: the other is not left hanging. Task 5.
- An enemy Group that leaves the guest's machine and comes back: same Group index, right health, no stale order or selection. Task 3.
- Rematch with ends swapped: each kept layout comes back mirrored into the other start area. Task 8.

## Files

| File | Holds |
| --- | --- |
| `Characters/SkirmishViewer.h` (new) | `ISkirmishViewer`: which side a connection watches |
| `Match/SkirmishSideView.{h,cpp}` (new) | One side's private data: export on the host, apply on the guest |
| `Match/SkirmishRequests.{h,cpp}` (new) | The host's checks on what a player asks for |
| `Match/SkirmishVersusComponent.{h,cpp}` (new) | Two-player phases, on the game state, replicated |
| `Player/SkirmishLinkComponent.{h,cpp}` (new) | RPCs and owner-only replication, on the controller |
| `scripts/lib/cmd_net.sh`, `scripts/lib/check_net.py` (new) | Two processes, then judge their logs |

---

### Task 1: Figures replicate, and only to whoever may see them

**Files:** Create `Characters/SkirmishViewer.h`. Modify `Characters/SkirmishCharacter.{h,cpp}`, `Characters/SkirmishRosterComponent.cpp`, `Game/SkirmishController.{h,cpp}`, `Match/SkirmishFieldComponent.cpp` (`SpawnGroup`), `Config/DefaultEngine.ini`, the existing tests that use `IsHidden()` on figures (`SkirmishSightPlayTests.cpp`, `MatchSidesTests.cpp`). Test `Characters/Tests/SkirmishNetFigureTests.cpp`.

**Interfaces:**
- Produces: `class ISkirmishViewer { virtual int32 GetViewSide() const = 0; }` (UINTERFACE; `ASkirmishController` implements it, returning its link's side, 0 until Task 6).
- Produces on `ASkirmishCharacter`: `bool IsDrawn() const`; `void SetNetIdentity(ESkirmishArmy Army, int32 SpawnIndex)`; `int32 GetSpawnIndex() const`; `int32 GroupHealth, GroupMaxHealth` (replicated, written by the roster in `SetCharacters` and `DamageGroup`); `IsNetRelevantFor` override.

- [ ] **Step 1: Failing tests**

```cpp
// Characters.HidingIsNotReplicated: an unseen enemy of the viewer
TestFalse(TEXT("not drawn here"), Enemy->IsDrawn());
TestFalse(TEXT("the replicated hidden flag stays off"), Enemy->IsHidden());
// Characters.RelevantOnlyToWhoMaySee: Side0/Side1 are two ISkirmishViewer controllers
Enemy->SetSeen(false);   // Enemy is side 1
TestFalse(TEXT("side 0 does not get it"), Enemy->IsNetRelevantFor(Side0, Side0, FVector::ZeroVector));
TestTrue(TEXT("its own side does, however far"), Enemy->IsNetRelevantFor(Side1, Side1, FVector(1.e7)));
Enemy->SetSeen(true);
TestTrue(TEXT("side 0 once seen"), Enemy->IsNetRelevantFor(Side0, Side0, FVector::ZeroVector));
```

- [ ] **Step 2: Run the area (Characters).** Expected: compile failure (`IsDrawn` undefined).
- [ ] **Step 3: Implement.** `ApplyVisibility` sets `GetRootComponent()->SetHiddenInGame(bOut && !bGhost, true)` instead of `SetActorHiddenInGame`; `IsDrawn` reads it. Relevant means: viewer's side equals `Side`, or `bSeenByFoe`; no distance test, do not call `Super`. Constructor: `bReplicates = true`, `SetReplicateMovement(true)`, `SetNetUpdateFrequency(20.f)`.
  Replicate `Side`, `Slot`, `GroupId`, army, unit id, spawn index, `GroupHealth`, `GroupMaxHealth`, and the mover's group speed cap (the guest's lead figure must cap speed as the host does). On a client, `BeginPlay` looks the unit id up in the rules and calls `ApplyUnit`, then updates the map blocks.
  On a non-authority copy `Tick` does only the drawing work (walking flag, attack anim timer, terrain factor): no posture, attack or mover steps.
  `Strikes` on the authority also sends `UFUNCTION(NetMulticast, Unreliable) MulticastStrikes(ASkirmishCharacter* Target, bool bMelee, float ShotCmPerSecond)`; a client plays it through the same body (the shot is then spawned there). Unreliable multicasts reach only connections the figure is relevant to, which is what hides an unseen shooter.
  `DefaultEngine.ini`: `[/Script/OnlineSubsystemUtils.IpNetDriver]` `RelevantTimeout=0.2` (engine default 5 s would leave a lost enemy on the guest's screen).
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: figures replicate only to the sides that may see them`.

### Task 2: Each side walks round only what it sees

**Files:** Modify `Map/GeneratedMap.{h,cpp}`. Test `Map/Tests/MapNetPathTests.cpp`.

**Interfaces:**
- Produces: `void AGeneratedMap::SetTwoViewers(bool bBoth)`; `GetPathfinder(int32 Side)` returns that side's own blocks when both are on; unchanged otherwise (other side plans on the bare map).

- [ ] **Step 1: Failing test** `Map.TwoViewersEachBlockedByWhatTheySee`: one figure per side, both seen. With `SetTwoViewers(true)`, side 0's pathfinder is not open at the side 1 figure, side 1's is not open at the side 0 figure; `SetSeen(false)` on the side 0 figure and `UpdateBlocks` opens it for side 1 only.
- [ ] **Step 2: Run the area (Map).** Expected: compile failure.
- [ ] **Step 3: Implement.** Keep two pathfinders indexed by side; `UpdateBlocks` fills the viewer's, and both when `bBoth`, via the existing `MapBlock(ForSide)`. In `USkirmishSightComponent::Refresh` a change on either side updates blocks when both are on.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: the second player gets its own path blocks`.

### Task 3: One side's private data, out of the host and into the guest

**Files:** Create `Match/SkirmishSideView.{h,cpp}`. Modify `Characters/SkirmishRosterComponent.{h,cpp}`, `Orders/GroupCommandComponent.{h,cpp}`, `Sight/SkirmishSightComponent.{h,cpp}`, `Combat/SkirmishBattleComponent.{h,cpp}`, `Movement/SkirmishMoveComponent.h`, `Match/SkirmishMatchComponent.{h,cpp}`, `Game/SkirmishController.cpp` (the `OnNewEnemy` subscriber). Test `Match/Tests/MatchSideViewTests.cpp`.

**Interfaces:**
- Consumes: `GetSpawnIndex()`, `GroupHealth`, `GroupMaxHealth` (Task 1).
- Produces: `USTRUCT FSkirmishSideView { TArray<FSkirmishOwnGroup> Groups; int32 Controlled; TArray<FSkirmishMarkerView> Markers; uint8 EverSeen; }`, where a group has unit id, health, max health, figure count, order kind, goal, optional yaw, leader, target figure, hold fire, pick, route corners and the battle record (`FSkirmishBlowContext` flags packed in a `uint8`). All `UPROPERTY`, so it replicates.
- Produces: `FSkirmishSideView SkirmishExportSide(const USkirmishMatchComponent&, int32 Side)`; `void SkirmishApplySide(USkirmishMatchComponent&, int32 Side, const FSkirmishSideView&)`.
- Produces: `void USkirmishRosterComponent::Mirror(const TArray<ASkirmishCharacter*>& Figures)` (members grouped by `GroupId` as index, ordered by spawn index, health read from the figures; 8 slots for the enemy, empty ones at health 0; `HurtAt` set when health drops); `void USkirmishMatchComponent::MirrorFigures()`.
- Changes: `USkirmishSightComponent::OnNewEnemy` becomes `(int32 ViewerSide, int32 Spotter)` and first sightings are tracked for both sides; add `void AdvanceScouting()`. Subscribers filter on their own side.
- Changes: `USkirmishMatchComponent::Advance` without authority does only `MirrorFigures()` and, with `bFight`, `Sight->AdvanceScouting()`: no computer opponent, orders, blows or outcome.

- [ ] **Step 1: Failing tests**

```cpp
// Match.SideViewRoundTrip: side 1 gets a Move order, hold fire, a damaged Group and a lost enemy marker
const FSkirmishSideView View = SkirmishExportSide(*Match, 1);
Match->GetSideCommands(1)->SetCharacters({});        // as on a machine that has only the figures
Match->MirrorFigures();
SkirmishApplySide(*Match, 1, View);
TestEqual(TEXT("order"), Match->GetSideCommands(1)->GetOrder(1).Kind, EGroupOrder::Move);
TestEqual(TEXT("health"), Match->GetSideCommands(1)->GetRoster()->GetHealth(1), DamagedHealth);
TestTrue(TEXT("hold fire"), Match->GetSideCommands(1)->IsHoldingFire(1));
TestEqual(TEXT("markers"), Match->GetSight()->GetMarkers(1).Num(), 1);
// Match.EnemyGroupComesBack: mirror with enemy Group 2's figures, without them, then with them again
TestEqual(TEXT("gone"), Enemy->GetMembers(2).Num(), 0);
TestTrue(TEXT("same Group, same anchor"), Enemy->GetAnchor(2) == AnchorBefore);
TestEqual(TEXT("health from the figure"), Enemy->GetHealth(2), AnchorBefore->GroupHealth);
```

Also assert that `BuildHudState` for side 1 gives the same `Groups` (name, order, hit points, hold fire, destination) before and after the round trip.

- [ ] **Step 2: Run the area (Match).** Expected: compile failure.
- [ ] **Step 3: Implement.** `SkirmishApplySide` writes through new plain setters on each component (order without applying it, markers, ever-seen bits, record, pick, mirrored route); no setter runs game logic.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: export and mirror one side's private data`.

### Task 4: Requests the host checks

**Files:** Create `Match/SkirmishRequests.{h,cpp}`. Modify `Orders/GroupCommandComponent.{h,cpp}`, `Combat/SkirmishBattleComponent.{h,cpp}`, `Player/SkirmishArrangeComponent.cpp` (move its drop and facing checks into the new file and call them). Test `Match/Tests/MatchRequestTests.cpp`.

**Interfaces:**
- Produces: `USTRUCT FSkirmishRequest { uint8 Kind /*Order, HoldFire, Pick, Place*/; int32 Group; uint8 Order; FVector Goal; bool bHasYaw; float Yaw; int32 Leader; ASkirmishCharacter* Target; int32 EnemyGroup; bool bOn; }`
- Produces: `bool SkirmishApplyRequest(USkirmishMatchComponent&, int32 Side, const FSkirmishRequest&, bool bArranging)`. `Side` comes from the sending connection, never from the request.
- Produces: `TFunction<void(const FSkirmishRequest&)> Send` on the command and battle components. When set (guest), `Issue`, `SetHoldFire` and `Pick` record the change locally at once (the order marker shows) and send it; the host's next side view overwrites it, which drops a refused one.

- [ ] **Step 1: Failing test** `Match.BadRequestsAreRefused`. Each returns false and leaves `GetOrder` and positions as they were: a wiped or out-of-range Group; `AttackTarget` on a friendly figure, on a dead one, on an enemy with `IsSeen() == false`; `Follow` a leader that would close a ring; a non-finite goal; `Place` outside side 1's start area, on another Group, or with `bArranging` false. A legal `Move` for side 1 returns true and a goal beyond the map edge is clamped to it. Also `Match.GuestOrderIsSentNotCarriedOut`: with `Send` set, `Issue` calls it once, `GetOrder` shows the order, and no figure has a move order.
- [ ] **Step 2: Run the area (Match).** Expected: compile failure.
- [ ] **Step 3: Implement** as above. Every existing caller keeps calling `Issue`/`SetHoldFire`/`Pick`; no order-input code changes.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: the host validates every player request`.

### Task 5: The two-player match on the host

**Files:** Create `Match/SkirmishVersusComponent.{h,cpp}`. Modify `Game/SkirmishGameState.{h,cpp}`, `Game/SkirmishGameMode.{h,cpp}` (`PreLogin`, `PostLogin`, `Logout`), `Match/SkirmishFieldComponent.{h,cpp}` (map creation usable without a game mode), `Match/SkirmishMatchComponent.cpp`. Test `Match/Tests/MatchVersusTests.cpp`.

**Interfaces:**
- Produces: `enum class ESkirmishPhase : uint8 { Solo, Waiting, Choosing, Arranging, Fighting, Result }`.
- Produces on the component (replicated: `Phase`, `MapSeed`, `ArrangeEndsAt`, `Outcome`, the two Armies, which side each player has, who has submitted and who is ready): `void Join(int32 Player)` / `void Leave(int32 Player)` (player 0 host, 1 guest); `bool SubmitTeam(int32 Player, const FString& Team)`; `void Ready(int32 Player)`; `void GiveUp(int32 Player)`; `void Tick(float Now)`; `bool CheckMap(int32 Player, uint32 Checksum)`; `int32 SideOf(int32 Player) const`; `OnPhaseChanged`.
- Produces: `uint32 SkirmishPlanChecksum(const FMapPlan&)`; `static AGeneratedMap* USkirmishFieldComponent::EnsureMapIn(UWorld*)` (also removes `EditorLineup` actors, which a client loads with the level).

Rules: both Teams legal (`FArmyTeam::Parse`) → spawn both, `Hold` both, all figures `SetSeen(false)`, `Arranging`. Both ready, or 90 s → `Release` both, `ResetSight`, `Fighting`. `OnOver` or give up → `Result`. The versus component calls `SetOpponent({})` before it spawns and never goes through `USkirmishFlowComponent::StartMatch`, which would turn the computer on. Guest leaves → `Outcome` stays `Ongoing` ("no result"), figures cleared, `Waiting`. Host leaving needs nothing here: the engine returns the guest to its own main menu.

- [ ] **Step 1: Failing tests** `Match.VersusFlow` (phases in the order above; `MapSeed` is set when the guest joins; an over-budget Team is refused and the phase stays `Choosing`; one Ready stays `Arranging`, `Tick(start + 90.f)` begins), `Match.VersusLeaver` (leave while `Arranging` and while `Result` → `Waiting`, no figures), `Match.VersusThirdPlayer` (`PreLogin` returns an error when two have joined or a solo match is running), `Match.VersusHasNoComputer` (with `SetOpponentEnabled(true)` and a stale `SetOpponent(1)`: two join and submit, `GetOpponentSide()` is unset; the guest leaves and the host starts a solo match, it is set again), `Match.MapChecksum` (same seed equal, next seed differs; `CheckMap` with a wrong value returns false and goes to `Waiting`).
- [ ] **Step 2: Run the area (Match).** Expected: compile failure.
- [ ] **Step 3: Implement.** Spawning reuses `Field->SpawnTeams`; call `Map->SetTwoViewers(true)` while two players are in.
- [ ] **Step 4: Run everything.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: host side of the two-player match`.

### Task 6: Connect the guest, and prove it with two processes

**Files:** Create `Player/SkirmishLinkComponent.{h,cpp}`, `scripts/lib/cmd_net.sh`, `scripts/lib/check_net.py` (+ its self-test beside the others in `scripts/lib`). Modify `Game/SkirmishController.{h,cpp}`, `Game/SkirmishGameMode.cpp`, `Game/SkirmishLaunchOptions.cpp`, `Player/SkirmishFlowComponent.{h,cpp}`, `Player/SkirmishTeamBuilderComponent.cpp`, `Player/SkirmishArrangeComponent.cpp`, `Player/SkirmishSelectionComponent.cpp`, `Player/SkirmishAlertComponent.cpp`, `scripts/ue` (usage line).

**Interfaces:**
- Consumes: Tasks 1-5.
- Produces on `USkirmishLinkComponent` (replicated by default): `UPROPERTY(Replicated) int32 Player, Side`; `UPROPERTY(ReplicatedUsing=OnRep_View) FSkirmishSideView View`; server RPCs `ServerSubmitTeam(FString)`, `ServerReady()`, `ServerGiveUp()`, `ServerMapReady(uint32)`, `ServerRequest(FSkirmishRequest)`, `ServerControl(int32 Group)`; client RPCs `ClientPlaced(int32 Group, FVector2D Anchor, float Yaw)`, `ClientBlow(FSkirmishBlowReport)`, `ClientWiped(int32 Side, int32 Group)`, `ClientSighting(FScoutSighting)`, `ClientSpotted(int32 Spotter)` (make those structs `USTRUCT`s).

Behaviour:
- The controller binds itself to the match only when `IsLocalController()` and the game state exists (move the block out of `PostInitializeComponents`; retry from `PlayerTick`). The host's copy of the guest's controller binds nothing and shows nothing.
- The guest follows `Phase`: on a new `MapSeed` it generates the map and sends the checksum; `Choosing` → New game screen (army choice; Regenerate unavailable to both players, the host too) → builder, whose Start submits the Team; `Arranging` → once its own figure counts match the view, `TakeSides` and `Arrange->Open()`; Enter sends ready; `Fighting` and `Result` run the existing screen changes. The host's own Start and Enter call the same versus functions.
- Guest selection does not possess: it sends `ServerControl` and sets the view target to the anchor at once. The host possesses that figure for the guest, and moves to the next anchor when it falls (the guest's controller does not tick there).
- The host writes `View` 10 times a second and forwards blows, wipes, sightings and first spottings for the guest's side.
- Armies may mirror, and the HUD assumes the enemy is the other one (`UI/SkirmishHudState.h`): give `FSkirmishHudState` an `EnemyArmy` from the match and use it for the enemy's emblem and portraits in `UI/SkirmishHudState.cpp` and its readers, with `UI.MirrorArmyEmblem` (Dwarves against Dwarves shows the Dwarf symbol in the enemy's colour) failing first.
- Esc while arranging opens the menu (no returning to the builder). `R`, `G` and the sandbox do nothing in a two-player game.
- `AGameModeBase::RestartPlayer` today spawns a match against a standing enemy when `-SandboxTeam=` is given. On a listen server, or with `-SandboxNetAuto`, it must not: the Team is only submitted.
- `-SandboxNetAuto` (non-shipping): submit `-SandboxTeam`, ready at once, attack-move every Group to the other start area. Every second log `SANDBOX_NET phase=<name> mine=<figures> enemy=<figures> map=<checksum>`, and on the host `SANDBOX_NET outBps=<bytes to the guest>` from the client connection's `OutBytesPerSecond`.
- `scripts/ue net [seconds]` starts `SkirmishArena?listen` and `127.0.0.1`, both `-game -nullrhi -SandboxNetAuto -SandboxSeed=1 -SandboxTeam=Elves:Guards,Warriors,Brute`, separate logs, kills only the two processes it started, then runs `check_net.py`.

- [ ] **Step 1: Write `check_net.py` and its self-test.** It fails unless: both logs reach `Fighting`; both map checksums are equal; every guest line in `Arranging` has `enemy=0`; both logs have `SANDBOX_MATCH over`; neither has a fatal error. It prints average and worst `outBps` and fails over 20480 / 40960.
- [ ] **Step 2: Run `scripts/ue net 240`.** Expected: FAIL, the guest never reaches `Fighting`.
- [ ] **Step 3: Implement** the component and the changes above.
- [ ] **Step 4: Run everything, then `scripts/ue net 240`.** Expected: tests PASS; NET PASS. If only traffic fails, lower `SetNetUpdateFrequency` to 10 and the view to 5 a second and rerun; still over, stop and ask.
- [ ] **Step 5: Commit** `feat: a guest can join and play a match`.

### Task 7: Lag and loss

**Files:** Modify `scripts/lib/cmd_net.sh`, `scripts/lib/check_net.py`.

- [ ] **Step 1:** `scripts/ue net --lag` adds `-PktLag=75 -PktLoss=1` to both processes (150 ms round trip) and `-ExecCmds="p.NetShowCorrections 1"` to the guest; `check_net.py` prints the guest's correction count per minute of fighting.
- [ ] **Step 2: Run `scripts/ue net 240 --lag`.** Expected: NET PASS. A steady stream of corrections (more than a few a minute) means the two machines disagree about the lead figure's speed: find which of terrain factor, group cap or crouch differs (superpowers:systematic-debugging) and add a test where it is fixed.
- [ ] **Step 3: Commit** `test: two-player run under lag and loss`.

### Task 8: Rematch

**Files:** Modify `Match/SkirmishVersusComponent.{h,cpp}`, `Player/SkirmishLinkComponent.{h,cpp}`, `Player/SkirmishArrangeComponent.cpp` (`KeepLayout`, `ApplyLayout`), `UI/SkirmishMenuWidgets.{h,cpp}` (result screen: a second button, "New map", in two-player games; the existing one reads "Swap ends"). Tests in `Match/Tests/MatchVersusTests.cpp` and `Match/Tests/MatchSidesTests.cpp`.

**Interfaces:**
- Produces: `enum class ESkirmishRematch : uint8 { None, Swap, NewMap }`; `void VoteRematch(int32 Player, ESkirmishRematch)`; `ServerRematch(uint8)`.

Rules: nothing happens until both have voted. `NewMap` only if both chose it, else swap. Swap: sides exchange, same map and Teams, straight to `Arranging`. New map: sides unchanged, new seed, `Choosing`.

- [ ] **Step 1: Failing tests** `Match.RematchVotes` (one vote waits; Swap+NewMap swaps; NewMap+NewMap gives a new seed and `Choosing`; a leaver ends the wait) and `Match.SwappedEndsKeepTheLayout` (move a Group, begin, swap: its offset from the start area's middle is negated and its yaw turned 180°, within 1 cm and 1°).
- [ ] **Step 2: Run the area (Match).** Expected: compile failure.
- [ ] **Step 3: Implement.** Keep the layout relative to the side: offset times the side's turn, yaw minus 180° per side. This also closes the stage 1 deferred minor.
- [ ] **Step 4: Run everything, then `scripts/ue net 240`.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: rematch with swapped ends or a new map`.

### Task 9: Host and Join screens, and what the players are told

**Files:** Modify `UI/SkirmishMenuWidgets.{h,cpp}` (split the new widgets into `UI/SkirmishNetMenuWidgets.{h,cpp}`: the first file is near 600 lines), `UI/SkirmishScreenComponent.cpp`, `Player/SkirmishFlowComponent.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishMenuGen.cpp` (buttons on `WBP_MainMenu`; new `WBP_HostWait`, `WBP_Join`; waiting, countdown and ready texts). Test `UI/Tests/NetMenuTests.cpp`.

**Interfaces:**
- Produces: `ESkirmishStep::HostWait` and `::Join`; `void USkirmishFlowComponent::HostGame()`, `JoinGame(const FString& Address)`, `CancelNetwork()`; `TArray<FString> SkirmishLocalAddresses()` (from `ISocketSubsystem::GetLocalAdapterAddresses`, IPv4, no loopback).

Behaviour:
- Host opens the arena with `?listen` and shows the addresses and Cancel; the match setup starts when the guest arrives.
- Join has one address box, filled with the last one used (kept in `GameUserSettings`), then "Connecting...". A failure returns to the box with "Could not reach the host" or "The host is already in a match".
- The address box takes mouse and keyboard; every other control still works with a controller.
- Leaving shows the notice from the Global Constraints.

- [ ] **Step 1: Failing tests** `UI.NetMenus` (the main menu has Host and Join; Join keeps the last address; each failure shows its text; Cancel returns to the main menu) and `UI.NetNotices` (builder waiting text, countdown from `ArrangeEndsAt`, ready sign, the leaver notice on both sides).
- [ ] **Step 2: Run the area (UI).** Expected: compile failure.
- [ ] **Step 3: Implement** as above; regenerate the widget assets as `docs/development-workflow.md` describes.
- [ ] **Step 4: Run everything, then `scripts/ue net 240`.** Take a `scripts/ue shot` of each new screen and look at it.
- [ ] **Step 5: Commit** `feat: host and join from the menu`.

### Task 10: A package for a friend

**Files:** Create `scripts/package_windows.bat`. Modify `Config/DefaultGame.ini` if a package misses content.

- [ ] **Step 1:** Write `package_windows.bat`: `RunUAT.bat BuildCookRun` for Win64, Development, with `-build -cook -stage -pak -archive`, taking the engine folder from `ENGINE_ROOT`.
- [ ] **Step 2:** Package for Mac with the same options and play a solo match and a hosted one from it. Content loaded by path that the cooker missed shows here; fix it in `+DirectoriesToAlwaysCook`.
- [ ] **Step 3: Commit** `build: package the game`. The Windows script stays unrun until Windows is set up.

### Task 11: Documents and the owner's check

**Files:** Modify `docs/architecture.md`, `docs/code-map.md`, `docs/development-workflow.md`, `docs/current-state.md`, `docs/decisions.md`.

- [ ] **Step 1:** Record: what replicates to whom; that the computer opponent is off with two players; the request path; `scripts/ue net`; how to host and join by hand:
  `UnrealEditor.exe <project> SkirmishArena?listen -game -log` and `UnrealEditor.exe <project> <host ip> -game -log`.
- [ ] **Step 2:** Run everything, the grouped `-DisableAdaptiveUnity` build from `docs/development-workflow.md`, and `scripts/ue net 240 --lag`.
- [ ] **Step 3: Commit** `docs: two-player local network play`.
- [ ] **Step 4:** Windows setup comes now: help the owner install Unreal 5.9, Visual Studio C++ tools and Git LFS, run `package_windows.bat`, and give the friend the package and Tailscale. Fix what Windows rejects.
- [ ] **Step 5:** Ask the owner to play, on the Windows PC with two instances and then with the friend over Tailscale: menu, builder, arrange, fight, result, both rematch choices, leaving mid-match; and to say whether their own movement snaps. Stage 2 is not passed until they have. Nothing in this plan has built or run on Windows.
