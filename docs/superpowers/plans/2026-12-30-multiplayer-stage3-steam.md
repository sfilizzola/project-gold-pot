# Multiplayer stage 3 (Steam) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

> Written 2026-12-30 against `dev` 265336a. The owner asked to assume stage 2 has passed; [current state](../../current-state.md) still records it as waiting for a play test on Windows.

**Goal:** Two Steam accounts on two home networks play a match through an invite, over Steam's relay, and a guest who drops can get back in.

**Architecture:** The match, replication and screens stay as stage 2 built them. Steam only replaces how the two machines find each other (an invite-only lobby) and how packets travel (`SteamSocketsNetDriver`); without Steam the game keeps Host and Join by IP address. A dropped guest pauses the host's world and comes back with a token the host gave it.

**Tech Stack:** Unreal 5.9 C++, `SteamSockets` and `OnlineSubsystemSteam` engine plugins, Steamworks 1.64, automation tests through `scripts/ue`.

**Spec:** [docs/superpowers/specs/2026-12-28-multiplayer-network-design.md](../specs/2026-12-28-multiplayer-network-design.md), stage 3.

## Global Constraints

- "1v1, real time, on Steam. Traffic goes through Steam Datagram Relay, so players never learn each other's IP address."
- "Net driver: SteamSockets, with plain IP as the fallback for local testing."
- "Lobby: friends only at launch ... host a game and invite a Steam friend. No public lobby list or 'Find match'."
- "The lobby carries the game version; a mismatch is refused with a message."
- "Launch platform: Windows only." macOS builds are for development.
- Test with app ID 480. The paid app ID comes before release, not in this stage.
- "If the guest drops, the match pauses up to 60 seconds for them to rejoin, then ends with no result. If the host drops, it ends at once with no result."
- The match menu does not pause. Giving up is a loss.
- No chat, voice, matchmaking, ranking, dedicated servers or reconnecting after the 60 seconds.
- Area layering, `docs/code-map.md` rows, test names `SkirmishSandbox.<Area>.<Name>` and the 600-line warning as in `AGENTS.md`.
- Work in `worktrees/steam` on `feature/steam` from the latest `dev`. Never the full test suite there. Merge into `dev` only after the owner approves.

"Run the area" means `scripts/ue build && scripts/ue test --changed`.

## Agreed with the owner (2026-12-30)

The spec leaves these open. Drop and Leave are defined in [CONTEXT.md](../../../CONTEXT.md).

| Choice | Task |
| --- | --- |
| With Steam running, Host and Join by address are replaced by invites. Without Steam they work as now. | 4 |
| Only friends the host invited can join; the first to accept gets the seat. | 3 |
| Accepting an invite asks first in a two-player match (from army choice to result), and joins at once anywhere else. | 3 |
| Only arranging and fighting pause for a dropped guest. In army choice, builder and result a drop counts as leaving. | 5 |
| While waiting, the host can only open the match menu and leave: no camera, orders, Ready or giving up. | 5, 6 |
| Each drop gets a fresh 60 s; dropping again before play has resumed does not restart it. | 5 |
| A fight resumes after a 3 s countdown both players see; arranging resumes at once. | 5, 6 |
| A drop is noticed after 10 s of silence, to be tuned after play. | 1 |
| Closing the game counts as a drop. The match menu's Leave and Exit count as leaving. | 6 |
| The dropped guest gets back with a Rejoin button on its main menu, after a crash or a lost connection alike. | 7 |

## Review Focus

- An invite accepted while this player hosts, plays solo or is in another match: a two-player match asks first, then is left and its other player told; Cancel changes nothing. Task 3.
- Any way out of a waiting match (time up, host leaves, guest returns): the world is never left paused. Task 5.
- A guest that restarts before the host has noticed the drop, or drops again while returning: one guest, and the 60 s are not restarted. Task 6.
- A packaged game started without Steam: the address screens, saying Steam is not running. Task 4.
- A saved rejoin for a match long gone: the player is told and the button goes away. Task 7.

## Unverified until real Steam

Read from the engine's source, not run. Task 4 step 5 checks each before the rest is built on it.

- `SteamSockets` passes no connection options, so direct connections are not ruled out; setting `P2P_Transport_ICE_Enable` to `Disable` is expected to leave only the relay.
- A lobby from another network version is dropped by the engine, and the accepted invite arrives successful but empty.
- With app ID 480 an invite works only while the game is already running: Steam would start Spacewar, not this game.

## Files

| File | Holds |
| --- | --- |
| `Player/SkirmishSteam.{h,cpp}` (new) | Lobby, invites, relay only |
| `Player/SkirmishNetwork.{h,cpp}` | Also the saved rejoin |
| `Player/SkirmishFlowComponent.{h,cpp}`, `Player/SkirmishLinkComponent.{h,cpp}` | Following an invite, saying goodbye, rejoining |
| `Match/SkirmishVersusComponent.{h,cpp}` | Waiting for a dropped guest, the rejoin token |
| `Game/SkirmishGameMode.{h,cpp}`, `Game/SkirmishController.{h,cpp}` | Who may come back; what still works while paused |
| `UI/SkirmishNetMenuWidgets.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishMenuGen.cpp` | Invite and Rejoin buttons, Steam texts |

---

### Task 1: Steam's net driver, with IP as the fallback

**Files:** Modify `SkirmishSandbox.uproject`, `Config/DefaultEngine.ini`, `Config/DefaultGame.ini`, the game launches in `scripts/lib`. Test `Source/SkirmishSandbox/Characters/Tests/SkirmishNetFigureTests.cpp`.

- [ ] **Step 1: Failing test** `Characters.SteamDriverIsSetUpLikeIp`: load `/Script/SteamSockets.SteamSocketsNetDriver`; on its default object and on `IpNetDriver`'s, `RelevantTimeout == 0.2f` and `ConnectionTimeout == 10.f`.
- [ ] **Step 2: Run the area.** Expected: FAIL, the class does not load.
- [ ] **Step 3: Implement.** Enable `SteamSockets` and `OnlineSubsystemSteam` in the `.uproject`. `ProjectVersion=0.3.0` in `[/Script/EngineSettings.GeneralProjectSettings]` (the network version is made from it). In `DefaultEngine.ini`, add `ConnectionTimeout=10.0` to the existing `IpNetDriver` section, and:

```ini
[OnlineSubsystem]
DefaultPlatformService=Steam

[OnlineSubsystemSteam]
bEnabled=true
SteamDevAppId=480
bRelaunchInSteam=false
bAllowP2PPacketRelay=true

[/Script/Engine.Engine]
!NetDriverDefinitions=ClearArray
+NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/SteamSockets.SteamSocketsNetDriver",DriverClassNameFallback="/Script/OnlineSubsystemUtils.IpNetDriver")
+NetDriverDefinitions=(DefName="DemoNetDriver",DriverClassName="/Script/Engine.DemoNetDriver",DriverClassNameFallback="/Script/Engine.DemoNetDriver")

[/Script/SteamSockets.SteamSocketsNetDriver]
; Its own section: it does not read the IpNetDriver one.
RelevantTimeout=0.2
ConnectionTimeout=10.0
```

  `[/Script/Engine.Engine]` already exists: add to it. Every game launch in `scripts/lib` passes `-nosteam`, so scripted runs stay on IP even with Steam open.
- [ ] **Step 4: Run the area, the `-DisableAdaptiveUnity` build and `scripts/ue net 240`.** Expected: PASS, and `net` logs name `IpNetDriver`.
- [ ] **Step 5: Commit** `build: enable Steam sockets with an IP fallback`.

### Task 2: Steam is there, and only the relay is used

**Files:** Create `Player/SkirmishSteam.{h,cpp}`. Modify `SkirmishSandbox.Build.cs`. Test `Player/Tests/SteamTests.cpp`.

**Interfaces:**
- Produces: `class USkirmishSteam : public UGameInstanceSubsystem` with `static USkirmishSteam* Find(const UObject& Context)`, `bool IsAvailable() const` and `TOptional<bool> Pretend` (tests only: overrides `IsAvailable`).

- [ ] **Step 1: Failing test** `Player.SteamIsAbsentInTests`: `IsAvailable()` is false; `Pretend = true` makes it true.
- [ ] **Step 2: Run the area.** Expected: compile failure.
- [ ] **Step 3: Implement.** Build.cs: `OnlineSubsystem`, `OnlineSubsystemUtils`; on Win64 and Mac `AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks")`. Available means both `IOnlineSubsystem::Get(STEAM_SUBSYSTEM)` and `ISocketSubsystem::Get(TEXT("SteamSockets"))` exist. In `Initialize`, when available:

```cpp
SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_P2P_Transport_ICE_Enable,
    k_nSteamNetworkingConfig_P2P_Transport_ICE_Enable_Disable);
```

  and keep a `STEAM_CALLBACK` on `SteamNetConnectionStatusChangedCallback_t` that logs `SANDBOX_STEAM connected relayed=<0|1>` on reaching `Connected`, from `m_info.m_nFlags & k_nSteamNetworkConnectionInfoFlags_Relayed`. Includes go inside `THIRD_PARTY_INCLUDES_START/END`.
- [ ] **Step 4: Run the area.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: relay-only Steam networking`.

### Task 3: An invite-only lobby and accepted invites

**Files:** Modify `Player/SkirmishSteam.{h,cpp}`, `Player/SkirmishFlowComponent.{h,cpp}`, `UI/SkirmishScreenComponent.{h,cpp}`, `Game/SkirmishController.cpp` (`PlayerTick` calls `Flow->FollowInvite()`). Test `Player/Tests/SteamTests.cpp`.

**Interfaces:**
- Produces on `USkirmishSteam`: `void Open()` (host: create the lobby), `void Invite()` (the overlay's invite dialog), `void Close()` (destroy the session, hosted or joined), `void Receive(bool bWasSuccessful, const FOnlineSessionSearchResult& Result)` (bound to `OnSessionUserInviteAccepted`; holds a valid result, touching no session), `bool HasInvite() const`, `void AcceptInvite()` (leaves the old session, joins the new, then sets the Url), `void DeclineInvite()`, `bool TakeInvite(FString& OutUrl, FString& OutWhy)` (once; exactly one of the two is set), public `TOptional<FString> PendingUrl, PendingWhy` behind it.
- Produces: `FOnlineSessionSettings SkirmishLobbySettings()`; `void USkirmishFlowComponent::FollowInvite()`; `void USkirmishFlowComponent::AnswerInvite(bool bJoin)`; `FSimpleMulticastDelegate OnInviteAsks` on the flow; `void USkirmishFlowComponent::Connect(const FString& Url)` (the tail of `JoinGame`: joining flag, 15 s timer, travel; `JoinGame` alone saves the typed address).

- [ ] **Step 1: Failing tests**

```cpp
// Player.LobbyIsInviteOnly
const FOnlineSessionSettings S = SkirmishLobbySettings();
TestTrue(TEXT("a Steam lobby"), S.bUsesPresence && S.bUseLobbiesIfAvailable && S.bShouldAdvertise);
TestTrue(TEXT("invited only"), S.bAllowInvites && !S.bAllowJoinViaPresence && !S.bAllowJoinViaPresenceFriendsOnly && !S.bIsLANMatch);
TestEqual(TEXT("two players"), S.NumPublicConnections, 2);
// Player.InviteThatCannotBeJoined
Steam->Receive(false, FOnlineSessionSearchResult());   // Why == "That match is no longer there."
Steam->Receive(true, FOnlineSessionSearchResult());    // Why == "The host has another version of the game."
// Player.InviteAsksFirst: with a held invite, FollowInvite() in a two-player match (each phase from Choosing to
// Result) fires OnInviteAsks once and leaves the phase alone; AnswerInvite(false) -> HasInvite() is false, same phase;
// AnswerInvite(true) accepts. In a solo match and in the menus it accepts without asking.
// Player.InviteLeavesWhatIsOn: from a solo match, from hosting with a guest, and from the main menu,
// with a pending Url "steam.123:7777" and FollowInvite()
TestEqual(TEXT("travels"), Travels.Last(), FString(TEXT("steam.123:7777")));
TestEqual(TEXT("open to nobody"), Versus->GetPhase(), ESkirmishPhase::Solo);
TestEqual(TEXT("typed address kept"), SkirmishLastAddress(), Before);
```

- [ ] **Step 2: Run the area.** Expected: compile failure.
- [ ] **Step 3: Implement.** Use the session interface of `STEAM_SUBSYSTEM` with `NAME_GameSession`. `AcceptInvite`: destroy any session, `JoinSession`, then `GetResolvedConnectString` is the pending Url. The delegate is bound in `Initialize`, which also picks up `+connect_lobby` from the command line. `FollowInvite` with a Why shows it on the current screen; with a Url it leaves the match as `CancelNetwork` does (a guest returns by travelling) and calls `Connect`. To ask, the screen component puts `WBP_MenuPopup` over the current screen: "Join your friend?", "This match ends with no result.", Cancel and Join. In a fight or while arranging it opens the match menu first, for the cursor.
- [ ] **Step 4: Run the area.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: Steam lobby and invites`.

### Task 4: The screens with Steam, and the first real connection

**Files:** Modify `UI/SkirmishNetMenuWidgets.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishMenuGen.cpp`, `Player/SkirmishFlowComponent.cpp`. Test `UI/Tests/NetMenuTests.cpp`.

**Interfaces:**
- Produces: `InviteButton` (`USkirmishButtonWidget`, bound) on `WBP_HostWait`.

- [ ] **Step 1: Failing test** `UI.SteamMenus`, with `Pretend = true` then `false`:

| Screen | With Steam | Without |
| --- | --- | --- |
| Host wait | Invite shown, address collapsed, "Invite a friend from Steam." | Invite collapsed, address shown, help begins "Steam is not running." |
| Join | address box and Join collapsed, "Ask your friend to invite you, then accept the invite in Steam." | as today, note begins "Steam is not running." |

- [ ] **Step 2: Run the area.** Expected: FAIL, `InviteButton` missing.
- [ ] **Step 3: Implement.** Follow `docs/menu-style.md`. Hosting with Steam calls `Open()` on reaching the waiting screen; `CancelNetwork`, `EnterMainMenu` and `StartMatch` call `Close()`. Regenerate the widgets with `scripts/ue py scripts/create_hud_assets.py`.
- [ ] **Step 4: Run the area, `scripts/ue net 240`, and look at a `scripts/ue shot` of both screens.** Expected: PASS. Commit `feat: invite a friend from the host screen`.
- [ ] **Step 5: First real Steam check, with the owner.** The owner's Windows PC and a friend's, at their own homes, with two Steam accounts that are friends and a Development package (`scripts/package_windows.bat`) running on both before the invite. Expected: the invite joins, both logs show `SANDBOX_STEAM connected relayed=1`, the net driver is `SteamSocketsNetDriver`, and a match finishes. A friend who was not invited has no working Join Game in the friends list. Then set `ProjectVersion=0.3.1` in one package only and invite: "another version". Record what differs from "Unverified until real Steam". **`relayed=0` or no connection: stop, debug (superpowers:systematic-debugging) and tell the owner before going on.** Tasks 5-8 need no Steam and may be built while waiting.

### Task 5: The host waits for a dropped guest

**Files:** Modify `Match/SkirmishVersusComponent.{h,cpp}`, `Orders/GroupCommandComponent.cpp`. Test `Match/Tests/MatchVersusTests.cpp`.

**Interfaces:**
- Produces: `void Drop(double RealNow)`; `void AdvanceAway(double RealNow)`; `bool IsAway() const`; `double GetAwayUntil() const`; `int32 GetResumeIn() const` (replicated: whole seconds of countdown left, 0 for none); `const FString& GetRejoinToken() const` (made in `Join(1)`, empty once the match is gone).

- [ ] **Step 1: Failing tests**

```cpp
// Match.DropPausesThenEnds (arranging, and again fighting)
Versus->Drop(100.0);
TestTrue(TEXT("paused, nothing lost"), World->IsPaused() && Versus->IsAway() && Versus->GetPhase() == Before);
Versus->Drop(130.0);                       // no second minute
Versus->AdvanceAway(159.9);  TestTrue(TEXT("still waiting"), Versus->IsAway());
Versus->AdvanceAway(160.0);
TestTrue(TEXT("no result"), Versus->GetPhase() == ESkirmishPhase::Waiting && !World->IsPaused());
TestEqual(TEXT("no result"), Versus->GetOutcome(), ESkirmishOutcome::Ongoing);
// Match.DropOutsideAMatchIsLeaving: Choosing and Result go to Waiting at once, never paused.
// Match.WhileAway: Issue and SetHoldFire change nothing; Ready(0) and GiveUp(0) are ignored (even with the guest
// already ready); Leave(0) ends it, unpaused.
// Match.ReturnResumes: away, then CheckMap(1, right sum). Arranging: not away, not paused, at once. Fighting: still
// paused with GetResumeIn() == 3; AdvanceAway(140.0) starts the count, 142.9 is still paused, 143.0 plays on.
// A drop during the count stops it and keeps the first deadline. A wrong sum -> Waiting, not paused.
```

- [ ] **Step 2: Run the area.** Expected: compile failure.
- [ ] **Step 3: Implement.** Pause with `UGameplayStatics::SetGamePaused`: it stops movement, blows, sight and the arranging countdown together. `bTickEvenWhenPaused` on the component; its tick passes `GetRealTimeSeconds()` to `AdvanceAway`. The 60 s cannot run out during the countdown. While away it calls `ForceNetUpdate()` on every replicated actor each tick, because a paused world's time stands still and a returning guest would otherwise never be sent some of them. `UGroupCommandComponent::Issue` and `SetHoldFire` do nothing in a paused world.
- [ ] **Step 4: Run the area.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: pause for a dropped guest`.

### Task 6: Tell a drop from leaving, and let the right guest back

**Files:** Modify `Game/SkirmishGameMode.{h,cpp}`, `Game/SkirmishController.{h,cpp}`, `Player/SkirmishLinkComponent.{h,cpp}`, `Player/SkirmishFlowComponent.{h,cpp}`, `UI/SkirmishMenuWidgets.cpp` (both Exit buttons), `UI/SkirmishMatchScreens.cpp`. Test `Match/Tests/MatchVersusTests.cpp`.

**Interfaces:**
- Consumes: Task 5.
- Produces on the link: `UFUNCTION(Server, Reliable) void ServerLeaving()`; `UFUNCTION(Client, Reliable) void ClientRejoinToken(const FString& Token)`; `bool bLeaving`, `bool bReturning` (host side). Ticks when paused.
- Produces: `void USkirmishFlowComponent::SayGoodbye()` (a guest calls `ServerLeaving`; called before every return to the main menu, by Exit and by `FollowInvite`); `FString SkirmishAwayText(int32 SecondsLeft)` in `Match/SkirmishVersusComponent.h`.

- [ ] **Step 1: Failing tests** (`Match.RejoinGate`)

```cpp
GameMode->Logout(Guest);                                    // no goodbye: a drop
TestTrue(TEXT("waits"), Versus->IsAway());
TestTrue(TEXT("its figure lives"), IsValid(GuestFigure));
// PreLogin: "" and "?Rejoin=wrong" -> SkirmishTurnedAwayText(); "?Rejoin=" + token -> no error
Second->GetLink()->bReturning = true;  GameMode->AcceptGuest(Second);
TestTrue(TEXT("same side"), Second->GetLink()->Player == 1 && Second->GetLink()->Side == Versus->SideOf(1));
TestEqual(TEXT("same phase"), Versus->GetPhase(), ESkirmishPhase::Fighting);
// ...CheckRules and CheckMap -> the countdown.
// Returning while the first is still connected: the first is kicked, the second is the guest, one deadline.
// bLeaving = true, then Logout -> Waiting at once, not paused.
TestEqual(TEXT("banner"), SkirmishAwayText(47), FString(TEXT("The other player dropped. Waiting 47 s.")));
```

- [ ] **Step 2: Run the area.** Expected: compile failure.
- [ ] **Step 3: Implement.**
  - `PreLogin` also accepts `?Rejoin=<token>` while arranging or fighting. `InitNewPlayer` sets `bReturning` from the same option.
  - `AcceptGuest` with `bReturning`: drop and kick any old guest first, then `Welcome`, `SetViewSide`, `SetSide` (no phase change will do it). Every accepted guest is sent `ClientRejoinToken`; the client ignores it on an authority.
  - `Logout`: `bLeaving` leaves, anything else calls `Drop`.
  - Controller: `bShouldPerformFullTickWhenPaused = true`; override `PawnLeavingGame` to `UnPossess` (the engine's destroys the figure); `bExecuteWhenPaused` on the Escape and gamepad menu keys only.
  - While away the host sees `SkirmishAwayText` through `USkirmishNoticeComponent` in a match and in the arranging note. During the countdown both players see "Resuming in 3" (2, 1) through the notice.
- [ ] **Step 4: Run the area.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: only the dropped guest gets back in`.

### Task 7: Rejoin from the guest's main menu

**Files:** Modify `Player/SkirmishNetwork.{h,cpp}`, `Player/SkirmishLinkComponent.cpp`, `Player/SkirmishFlowComponent.{h,cpp}`, `UI/SkirmishMenuWidgets.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishMenuGen.cpp`. Test `UI/Tests/NetMenuTests.cpp`.

**Interfaces:**
- Produces: `void SkirmishKeepRejoin(const FString& Host, int32 Port, const FString& Token)`, `FString SkirmishRejoinUrl()` (`"<host>:<port>?Rejoin=<token>"`, empty for none), `void SkirmishForgetRejoin()`, in `GameUserSettings` and flushed at once; `void USkirmishFlowComponent::Rejoin()`; `FString SkirmishCutOffText(ESkirmishPhase Was)`; `RejoinButton` on `WBP_MainMenu`.

- [ ] **Step 1: Failing test** `UI.Rejoin` (save and restore the real setting, as `FNetWorld` does for the address): keep `("steam.123", 7777, "abc")` → the URL is `steam.123:7777?Rejoin=abc` and the button shows; `Rejoin()` travels there; a refused join shows "That match is no longer there.", the URL is empty and the button collapsed. `SkirmishCutOffText(ESkirmishPhase::Fighting)` and `(Arranging)` are "Connection to the match was lost."; other phases equal `SkirmishLeftText`.
- [ ] **Step 2: Run the area.** Expected: compile failure.
- [ ] **Step 3: Implement.** `ClientRejoinToken` keeps the world URL's host and port with the token. Forget it on `SayGoodbye`, on reaching Result, when the host puts the guest out, and on a refused rejoin. `Rejoin` calls `Connect`. The network-failure handler uses `SkirmishCutOffText`; adjust `UI.NetNotices` if it went that way.
- [ ] **Step 4: Run the area.** Expected: PASS.
- [ ] **Step 5: Commit** `feat: rejoin a match after a drop`.

### Task 8: Drop and rejoin between two processes

**Files:** Modify `scripts/lib/cmd_net.sh`, `scripts/lib/check_net.py` and its self-test, `Game/SkirmishLaunchOptions.cpp`, `scripts/ue` (usage).

- [ ] **Step 1:** `scripts/ue net --drop`: at `match=1 phase=Fighting` on the guest, `kill -9` it; await the host's `SANDBOX_NET away`; launch a fourth log `back` with no address and `-SandboxNetRejoin` (calls `Flow->Rejoin()` at the first menu); it plays the remaining matches as the guest. `check_net.py` fails unless the host logs `away` then `back` once each and `back` reaches `phase=Fighting` with `mine` above 0. Add the self-test case first and see it fail.
- [ ] **Step 2:** Log `away` and `back` on the host from `TickNet`.
- [ ] **Step 3: Run `scripts/ue net 300 --drop`, then `scripts/ue net 240` and `scripts/ue net 240 --lag`.** Expected: three PASS. A `back` guest stuck before `Fighting` means something was not re-sent: find which part of `AreFiguresHere` or the view is missing, and pin it with a test.
- [ ] **Step 4: Commit** `test: drop and rejoin between two processes`.

### Task 9: Documents and the owner's check

**Files:** Modify `docs/architecture.md`, `docs/code-map.md`, `docs/development-workflow.md`, `docs/current-state.md`, `docs/decisions.md`, `docs/roadmap.md`.

- [ ] **Step 1:** Record the Steam path, the IP fallback, `-nosteam`, the pause and token, `net --drop`, raising `ProjectVersion` for every package handed out, and the choices above as the owner left them. For release later: the paid app ID in `SteamDevAppId` and `bRelaunchInSteam=true`.
- [ ] **Step 2:** `scripts/ue test --changed`, the `-DisableAdaptiveUnity` build, `scripts/ue net 240 --lag` and `scripts/ue net 300 --drop`. Commit `docs: playing over Steam`.
- [ ] **Step 3:** Merge `dev` into the branch, run `scripts/ue test --changed` again, and ask the owner to play with a friend on another home network, without Tailscale: invite, a full match, both rematch choices, the friend's game closed mid-match and rejoined, one left for more than 60 s, and the host leaving. Both logs must show `relayed=1`. Stage 3 passes when two accounts on two home networks finish a match.
