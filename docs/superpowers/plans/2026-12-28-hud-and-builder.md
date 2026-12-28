# Battle Captain HUD and Army Builder implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ship the Battle Captain match HUD and an Army Builder that lets the player inspect Groups before buying (and compare them, if the owner asks after trying Inspect), sharing one set of Unit names, icons, art and damage numbers.

**Architecture:** Rules and Combat give the numbers, UI turns them into plain data, UMG widgets draw it, and the editor-only generator `SkirmishSandboxUIGen` builds the widget assets. Neither feature changes a game rule, price or outcome.

**Tech Stack:** Unreal Engine 5.9 C++, UMG, Python editor scripts, `scripts/ue`.

**Specs:** HUD: [design](../specs/2026-12-28-hud-battle-captain-design.md). Builder: the player goal, measurements, wording and examples in [the Army Builder plan](2026-12-28-army-builder.md) and its [browser prototypes](../../army-builder-prototype.html). This plan replaces both earlier plans' task lists.

## Order

| Phase | Tasks | Ends with |
| --- | --- | --- |
| Shared groundwork | 1-3 | No visible change |
| Match HUD | 4-9 | **Owner plays it** |
| Builder: Inspect | 10-11 | **Owner checks both Armies and decides on Compare** |
| Builder: Compare (optional) | 12 | Only if the owner asks; **then decides on Matchup** |
| Builder: Matchup (optional) | 13 | Only if the owner asks |
| Close out | 14 | Docs true, prototypes retired |

After Task 3 the HUD and builder phases touch different widgets and can be swapped. Do not run them at the same time: they share the checkout and the editor.

**Owner review (2026-12-28):** there are no stops between tasks. The owner checks everything once, at the end, so keep screenshots of each screen before and after. Built by one agent, with an independent review after Task 9 and at the end. Tasks 12 and 13 are not built in this run.

## Where the two plans met

| Topic | Decision |
| --- | --- |
| Widget generator (both edit an 884-line file) | Split it first (Task 1) |
| Portraits and role icons | One source (Task 2) |
| Damage numbers | Both read Combat (Task 3); neither copies the formula |
| Predicting a winner | The HUD forecast does (positions are known). The builder shows one hit only: no winner, rate or time, as its plan requires |

## Global Constraints

- Follow `AGENTS.md`: ponytail for code, work on `dev`, no worktrees, never push or touch `main`.
- Other sessions work in this checkout. Stage files by name, never `git add -A`. Before each task, `git status`; if files the task touches have uncommitted changes, stop and ask.
- After each task: `scripts/ue build && scripts/ue test --changed`, both pass. Close the editor first.
- Each new or renamed source file gets its row in `docs/code-map.md` in the same commit (the tests check).
- An area includes only itself and earlier areas: Army, Map, Movement, Characters, Combat, Sight, Orders, Match, Player, Sandbox, UI, Game.
- Game tests are named `SkirmishSandbox.<Area>.…`, in `<Area>/Tests/`, using `TestSupport/` helpers.
- HUD widget sizes are at 1080p; builder sizes are style-guide pixels through `Menu::Px`. Colours from `UI/SkirmishMenuStyle.h`. Words, not colour alone.
- No screen shows how many figures a Group has or has left: it changes nothing in play (owner, 2026-12-28). This overrides the Army Builder plan.
- Keyboard and mouse only (owner, 2026-12-28): add no gamepad bindings and do no gamepad checks by hand. Existing gamepad code and tests keep working, and a gamepad user still sees the on-screen hints shown today. This overrides the Army Builder plan.
- Nothing about a Hidden enemy, or the real enemy Team before a match, reaches the screen.
- Builder numbers are for one Group and follow Project Settings; the plan's defaults are test expectations, never hard-coded values.
- New `.uasset` files go through Git LFS; PNGs in `SourceArt/UI/` are stored as plain files, as before (`.gitattributes`). Regenerating a widget discards hand edits made to it in the editor.

## Review Focus

- 8 Groups, several fallen: the HUD cards fit above the minimap at 1280x720 and keep number order.
- The Commander is lost: its card greys, control passes on, no card shows "You" twice.
- The aimed enemy dies or goes Hidden: forecast, attack line and enemy row vanish the same frame.
- Rematch or back to menu: no alert, fallen card, combat tag or builder selection from the last match or Army.
- A Group unable to hurt the target: the forecast says so and never divides by zero; your own hold fire is ignored.
- A purchase that disables the focused builder button: focus stays on a usable control, and one press buys once.

---

## Phase 1: shared groundwork

### Task 1: Split the widget generator and record today's screens

**Files:** Modify `Source/SkirmishSandboxUIGen/SkirmishUIGenLibrary.cpp`. Create in that folder `SkirmishGenShared.{h,cpp}`, `SkirmishHudGen.cpp`, `SkirmishMenuGen.cpp`, `SkirmishBuilderGen.cpp`.

**Interfaces:**
- Produces: `SkirmishGenShared.h` declares today's helpers (`Make`, `Art`, `SerifFont`, `BodyFont`, `Text`, `MenuText`, `Panel`, `FramedPanel`, `MenuPanel`, `Sized`, `Stack`, `Rule`, `Block`, `Load`, `Save`, `FindOrCreate`) with unchanged signatures, and `bool HudAssets(FString&)`, `bool MenuAssets(FString&)`, `bool BuilderAssets(UClass* ButtonClass, FString&)`. `BuildHudWidgets()` only calls them.

- [ ] **Step 1:** Capture the baseline: `scripts/ue shot Saved/AgentLogs/base-builder.png -SandboxMenu=Builder -ResX=1280 -ResY=720` and a match shot. Note the builder's initial focus, key and gamepad actions, disabled reasons and Start behaviour in `docs/current-state.md`. Ask the owner, without waiting, to try the Army Builder plan's three player questions, and to capture the Orc builder by hand.
- [ ] **Step 2:** Move code, change nothing else. `SandboxLog`, menu and match assets go with their nearest file.
- [ ] **Step 3:** Build, run `scripts/ue py scripts/create_hud_assets.py`. Expected: every widget `kept`, no `FAILED`, `git status` shows no changed `.uasset`.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test --changed` passes.
- [ ] **Step 5: Commit** `refactor: split the widget generator by screen`.

---

### Task 2: Role icons and Unit art names

**Files:** The owner supplies `SourceArt/UI/T_Role_{Guards,Warriors,Archers,Riders,Brute,Commander}.png` and any `T_Portrait_Unit_*.png` ([list](../../hud-assets.md)). If a role icon is missing when the task starts, stop and ask. Modify `docs/hud-assets.md`. Create `Source/SkirmishSandbox/UI/SkirmishUnitArt.{h,cpp}`, `UI/Tests/UnitArtTests.cpp`; add the code-map row.

**Interfaces:**
- Produces, used by the HUD (Tasks 5, 7, 8) and the builder (Tasks 10-12):

```cpp
SKIRMISHSANDBOX_API const TCHAR* RoleIconName(EArmyRole Role);          // "T_Role_Warriors", in /Game/UI/Icons
SKIRMISHSANDBOX_API const TCHAR* RoleDisplayName(EArmyRole Role);      // "Warriors"
SKIRMISHSANDBOX_API FString UnitPortraitName(ESkirmishArmy Army, FName Unit);   // "T_Portrait_Unit_Dwarves_Guards"; the asset may not exist
```

The owner supplied all 16 portraits and 6 role icons on 2026-12-28. A missing portrait still falls back, to today's size portrait in the HUD and the Army emblem in the builder.

- [ ] **Step 1:** Check the six role icons exist at 256x256 with alpha.
- [ ] **Step 2:** Look at them at 24 px; report any that cannot be told apart.
- [ ] **Step 3:** Run `scripts/ue py scripts/create_hud_assets.py` (`T_Role_` is already in `FOLDERS`). Expected: `imported` for every new PNG, no `FAILED`.
- [ ] **Step 4:** Record in `docs/hud-assets.md` which arrived.
- [ ] **Step 5:** Test `SkirmishSandbox.UI.UnitArt`: each role gives a distinct icon name; Dwarves + `Guards` gives `T_Portrait_Unit_Dwarves_Guards`. Implement; build and `test --changed` pass.
- [ ] **Step 6: Commit** `art: role icons and Unit art names`.

---

### Task 3: Damage numbers and fight forecast

**Files:** Create `Source/SkirmishSandbox/Combat/SkirmishForecast.{h,cpp}`, `Combat/Tests/ForecastTests.cpp`. Modify `docs/code-map.md`.

**Interfaces:**
- Consumes: `SkirmishBlowDamage`, `FSkirmishBlowContext`, `FArmyCombatRules` (`Combat/SkirmishCombat.h`).
- Produces (the builder uses `SkirmishBaseDamage` in Tasks 10-13):

```cpp
enum class ESkirmishForecast : uint8 { Win, Lose, BothFall, NoHarm };
struct FSkirmishForecast
{
    ESkirmishForecast Result = ESkirmishForecast::NoHarm;
    int32 Deal = 0, Take = 0;          // per blow; not shown on screen
    bool bBarely = false;              // Win or Lose, winner ends under 25% of SkirmishMaxHealth
};
SKIRMISHSANDBOX_API FSkirmishForecast SkirmishForecastFight(const FArmyStats& Mine, int32 MyHealth, const FSkirmishBlowContext& MyBlow,
    const FArmyStats& Theirs, int32 TheirHealth, const FSkirmishBlowContext& TheirBlow, const FArmyCombatRules& Rules);
// One hit on level open ground from the front against no Defense; 0 when there is no such attack.
SKIRMISHSANDBOX_API int32 SkirmishBaseDamage(const FArmyStats& Attacker, bool bContact, const FArmyCombatRules& Rules);
```

- [ ] **Step 1: Write failing test `SkirmishSandbox.Combat.Forecast`** with default rules. Warriors stats `{3,4,0,0,3,3,2}`, health 840, both contexts `bContact`:
  - mirror: `BothFall`, Deal 42, Take 42.
  - `MyBlow.Side = Behind`: `Win`, Deal 55, `bBarely` (the winner keeps 168 of 840).
  - swapped (their blow from behind): `Lose`, `bBarely`.
  - Berserkers `{3,3,3,2,1,3,4}` (840) shooting (`bInRange`) at Brute `{5,5,0,0,3,2,1}` (1400), their context empty: `Win`, Take 0, Deal 32, not `bBarely`.
  - both contexts empty: `NoHarm`.
  - Deal 0 with Take above 0: `Lose`.
  - one side health 0: `Lose` (mine), no crash.
  - agreement: for the second case, looping `SkirmishResolveBlows` until one health is 0 takes the same number of blows.
  - `SkirmishBaseDamage`: Guards `{4,3,0,0,5,2,2}` contact 45, shot 0; Marksmen `{2,1,5,5,1,3,2}` shot 75; Pathfinders `{3,2,4,4,1,4,5}` shot 60.
- [ ] **Step 2:** `scripts/ue build` fails: header missing.
- [ ] **Step 3: Implement.** Blows to kill = health divided by damage, rounded up; damage 0 means never. The side needing fewer blows wins; equal is `BothFall`. No loop.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test --changed` passes.
- [ ] **Step 5: Commit** `feat: forecast a fight between two Groups`.

---

## Phase 2: match HUD

### Task 4: Remember blows and wiped-out Groups

**Files:** Modify `Combat/SkirmishBattleComponent.{h,cpp}`, `Characters/SkirmishRosterComponent.{h,cpp}`. Test: `Combat/Tests/BattleRecordTests.cpp` (create).

**Interfaces:**
- Produces:

```cpp
// in SkirmishBattleComponent.h
struct FSkirmishBattleRecord
{
    double DealtAt = -1.0e9, TakenAt = -1.0e9;   // world seconds
    int32 DealtTo = INDEX_NONE;                  // Group of the other side
    FSkirmishBlowContext Dealt, Taken;           // of the last blow each way; Taken keeps the worst side of one Resolve
};
FSkirmishBattleRecord GetRecord(int32 Side, int32 Group) const;   // defaults for an unknown Group
// on USkirmishRosterComponent
DECLARE_MULTICAST_DELEGATE_OneParam(FOnWiped, int32);
FOnWiped OnWiped;   // once, when a Group's health reaches 0
```

- [ ] **Step 1: Failing test `SkirmishSandbox.Combat.BattleRecord`:** two Warrior Groups in contact, target made passive with `SetPassive` (else it turns to face before the blow), attacker behind. After one `Resolve`: attacker's `DealtTo` is the target, `Dealt.Side == Behind`, target's `Taken.Side == Behind`. A Group that struck nothing keeps `DealtAt < 0`. Two attackers on a passive target, one in front and one behind: `Taken.Side == Behind`. `Reset` clears. `DamageGroup` past zero twice broadcasts `OnWiped` once, while `GetMembers` still returns the figures.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Write records in `Resolve` where `OnBlow` is broadcast; store them in `FGroupFight`, so `Reset` already clears. Worst side order: Behind, Side, Front. Broadcast `OnWiped` before the figures `Fall`, which destroys them.
- [ ] **Step 4:** Build and `test --changed` pass.
- [ ] **Step 5: Commit** `feat: keep each Group's last blows and announce a wipe`.

---

### Task 5: HUD state for the new layout

**Files:** Modify `UI/SkirmishHudState.{h,cpp}`. Test: `UI/Tests/HudTests.cpp`.

**Interfaces:**
- Consumes: Tasks 3 and 4.
- Produces:

```cpp
enum class ESkirmishActivity : uint8 { Order, Moving, UnderAttack, Shooting, Fighting };
enum class ESkirmishEdge : uint8 { None, AttackedBehind, Flanked, AttackingBehind, Flanking, HighGround, InCover };
// FSkirmishGroupView adds: FString Name; EArmyRole Role; ESkirmishActivity Activity; ESkirmishEdge Edge; FString Against;
// FSkirmishEnemyView adds: FString Name; EArmyRole Role;
// Group and fallen views also add: FName Unit (FArmyUnitType::Id), for UnitPortraitName.
struct FSkirmishFallenView { int32 Number; FString Name; EArmyRole Role; ESkirmishPortrait Portrait; };
struct FSkirmishForecastView { FString Mine, Theirs; FVector From, To; FSkirmishBlowContext MyBlow, TheirBlow; FSkirmishForecast Forecast; };
// FSkirmishHudState adds: TArray<FSkirmishFallenView> Fallen; TOptional<FSkirmishForecastView> Forecast; bool bOrdersShown;
SKIRMISHSANDBOX_API FString ActivityText(const FSkirmishGroupView& Group);   // "Fighting Warriors · Flanked"
SKIRMISHSANDBOX_API TOptional<FSkirmishForecastView> BuildForecast(const APlayerController& Controller, const ASkirmishCharacter* Enemy);
```

`DefenseFraction` and `Defense` are removed (Task 7 removes their last use; keep them until then). Live Groups stay in `Groups`, so arrows, routes and overheads need no change.

- [ ] **Step 1: Failing tests** in `HudTests.cpp`:
  - `UI.Hud.Identity`: team `C1,M1,S1`: each view has its `Unit.Name` and role; wiping Group 1 with `DamageGroup` leaves 2 live views and one `Fallen` with Number 1 and that name.
  - `UI.Hud.Activity`: idle shows the order name; a moving Group `Moving`; after a blow from behind on a passive target, it has Edge `AttackedBehind` and the attacker `AttackingBehind` with `Activity == Fighting` and `Against` the enemy's name; both revert 1.5 s after the fighting stops (destroy or move the attacker).
  - `UI.Hud.ForecastHidden`: `BuildForecast` is unset for a null enemy, an unseen enemy and a dead one; set for a seen one, with `Mine` naming the first selected Group, else the controlled one. A forecast against an idle defender in contact from behind uses `Front`; against a passive one, `Behind`. In both cases its `Deal` equals the damage of the matching real `Battle->Resolve()` blow (read through `OnBlow`).
  - `bOrdersShown` false with no recipients, true with one.
  - enemy views: a Hidden enemy shown by the sandbox's G has an empty `Name`.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Fallen: roster Groups with no members but a `GetUnit`. Freshness window `1.5 * Combat.SecondsPerBlow`. Activity and Edge order as the spec's lists. Edge sources: HighGround = fresh `Dealt.bHigherGround`; InCover = fresh `Taken.bTargetInTrees && !Taken.bContact`; Flanking = `Dealt.Side == Side`. `Against` is empty when the target is no longer seen. Moving = anchor speed over 10 cm/s. `BuildForecast` builds both contexts from current positions: contact when the gap is within `Field.ContactCm` or the unit does not prefer shooting (`SkirmishPrefersShooting`); side is `Front` whenever the defender can strike this attacker, else `SkirmishSideOf` on its forward (its velocity if moving), in both directions; height by `SkirmishFeetZ` and `Field.HigherGroundCm`; trees by `SkirmishInTrees`; a melee or shorter-reach defender against a shooter gets an empty context. Hold fire of your own Group is ignored. `BuildHudState` calls it with the enemy from the held aim (`GetPressAim`), else `ResolveAim(GetAimRay)`.
- [ ] **Step 4:** Build and `test --changed` pass. Existing tests that read `DefenseFraction` still pass.
- [ ] **Step 5: Commit** `feat: HUD state with names, activity, fallen Groups and forecast`.

---

### Task 6: Alerts and "look there"

**Files:** Create `Player/SkirmishAlertComponent.{h,cpp}`, `Player/Tests/AlertTests.cpp`. Modify `Game/SkirmishController.{h,cpp}`, `UI/SkirmishHudState.{h,cpp}`, `Orders/Tests/CommandTests.cpp` (the "is free" key list near line 1283 loses `EKeys::Z`), `docs/code-map.md`.

**Interfaces:**
- Consumes: `OnBlow`, `OnWiped`, `Flow->OnLeavingMatch`, and a new `FSimpleMulticastDelegate USkirmishMatchComponent::OnSidesSet` broadcast at the end of `SetSides()` (every spawn path, sandbox start and restart included, goes through it). Modify `Match/SkirmishMatchComponent.{h,cpp}` too.
- Produces:

```cpp
enum class ESkirmishAlert : uint8 { UnderAttack, Flanked, AttackedBehind, Lost, EnemyDestroyed, Sighted };
struct FSkirmishAlertEntry { ESkirmishAlert Kind; FString Text; FVector At; double Time; };
class USkirmishAlertComponent : public UActorComponent
{
    TArray<FSkirmishAlertEntry> GetAlerts() const;   // newest first, at most 3, under 8 s old
    void NoteBlow(const FSkirmishBlowReport& Blow);
    void NoteWiped(int32 Side, int32 Group);
    void Advance();                                  // notices enemy Groups seen for the first time
    void LookAtLatest();                             // turns control yaw to the newest alert, keeps pitch
    void Reset();
};
// FSkirmishHudState adds: TArray<FSkirmishAlertEntry> Alerts;
```

Texts: `"2 Archers: under attack"`, `"1 Warriors: flanked"`, `"1 Warriors: attacked from behind"`, `"4 Warriors wiped out"`, `"Brute destroyed"`, `"Brute sighted"` (the Unit's `Name`).

- [ ] **Step 1: Failing test `SkirmishSandbox.Player.Alerts`:** a side blow on your Group gives one `Flanked` with that text; a second within 8 s gives none; your own blows on the enemy give none; a front blow on a Group you are not controlling gives one `UnderAttack`, another within 8 s of the last blow gives none, one after 8 s of quiet gives it again; a front blow on your controlled Group gives none; a first blow from the side or behind gives only the `Flanked` or `AttackedBehind` alert; wipe gives `Lost` with `At` on the Group, not the map centre; enemy wipe `EnemyDestroyed`; an unseen enemy gives no `Sighted`, one after it is seen, never a second; four events keep 3; after 8 s none; `Reset` empties and allows `Sighted` again; `LookAtLatest` faces the control yaw at `At` within 1 degree, and does nothing with no alert.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Controller creates it, wires the delegates in `PostInitializeComponents` (`OnWiped` for both rosters), resets on `OnSidesSet` and `OnLeavingMatch`, calls `Advance` from `PlayerTick`, binds Z. `FSkirmishTestWorld` may not tick the controller: the test calls `Advance` itself.
- [ ] **Step 4:** Build and `test --changed` pass.
- [ ] **Step 5: Commit** `feat: battle alerts and Z to look there`.

---

### Task 7: Cards, bars and overhead marks

**Files:** Modify `UI/SkirmishHudWidgets.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishHudGen.cpp`, `UI/SkirmishHudState.{h,cpp}`, `UI/Tests/HudTests.cpp`. Regenerate `Content/UI/WBP_{Hud,UnitCard,UnitBars,Overhead}.uasset`.

**Interfaces:**
- Consumes: Tasks 2 and 5. A card shows `UnitPortraitName(Army, Unit)` when that asset exists, else today's `PortraitTextureName`.
- Produces: `USkirmishCardWidget` binds `RoleIcon` (UImage), `NameText` and `StateText` (UTextBlock); it keeps `NumberText`, `DistanceText`, `Bars`, `OrderIcon`, `Portrait`, `Frame` and the chips; its `CountText`, `LabelText` and `HealthText` go (the marker widget keeps its own `LabelText`). It has `void ShowFallen(const FSkirmishFallenView&, ESkirmishArmy)`. `USkirmishBarsWidget::Show(float HealthFraction, bool bEnemy = false)`. `USkirmishOverheadWidget` binds `RoleIcon` and `Plate` (UBorder) and has `void ShowSide(bool bEnemy, EArmyRole Role)`; `Emblem` leaves the overhead widget, `ActiveCard` leaves `USkirmishHudWidget`, `DefenseBar` leaves the bars widget. `ShowBrief(true)` hides the bars and the role plate, leaving the text and chips.

- [ ] **Step 1: Change `UI.Hud.WidgetAssetsFill`** to expect: 8 cards in number order with fallen ones in place, portrait grey-tinted and `StateText` "Lost"; `StateText` equals `ActivityText`; `NumberText` "1" and `NameText` "Warriors"; `RoleIcon` brush `T_Role_Warriors`; overhead title is the number for yours, the name for a seen enemy, "Hidden" for a hidden one; no `ActiveCard`. Drop the emblem and defense assertions.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement** widgets and generator: card 300x76 with 4 px gap; the active card keeps `ActiveColor` and reads "You"; fallen at 60% opacity. Then remove `Defense`/`DefenseFraction`.
- [ ] **Step 4:** Delete the four `.uasset` files, run `scripts/ue py scripts/create_hud_assets.py` (expected: `created` for those four).
- [ ] **Step 5:** Build and `test --changed` pass. `scripts/ue shot Saved/AgentLogs/hud-cards.png -SandboxTeam=Dwarves:Warriors,Berserkers,Riders,Guards,Brute,Warriors,Berserkers -ResX=1280 -ResY=720`; look: 8 cards, readable, clear of the screen's lower third.
- [ ] **Step 6: Commit** `feat: named Group cards and overhead marks`.

---

### Task 8: Alerts, enemy list and forecast on screen

**Files:** Create `UI/SkirmishIntelWidgets.{h,cpp}`. Modify `UI/SkirmishHudWidgets.{h,cpp}`, `UI/SkirmishHUD.{h,cpp}`, the generator, `UI/Tests/HudTests.cpp`, `docs/code-map.md`. Regenerate `WBP_Hud`; new `WBP_AlertLine`, `WBP_EnemyRow`, `WBP_EnemyList`, `WBP_Forecast`.

**Interfaces:**
- Consumes: `FSkirmishHudState::{Alerts, Enemies, Forecast}`.
- Produces: `USkirmishAlertLineWidget::Show(const FSkirmishAlertEntry&, bool bLatest)`; `USkirmishEnemyRowWidget::Show(const FSkirmishEnemyView&)`; `USkirmishEnemyListWidget::Refresh(const FSkirmishHudState&)` (collapsed with no named enemy, or in the sandbox); `USkirmishForecastWidget::Show(const TOptional<FSkirmishForecastView>&)`. `USkirmishHudWidget` binds `Alerts` (UVerticalBox), `EnemyList`, `Forecast`.

- [ ] **Step 1: Failing test `UI.Hud.IntelWidgets`:** latest alert line ends "Z: look", others do not; list has a row per seen enemy, none for Hidden, collapsed when empty; forecast headings "2 Berserkers → Brute"; verdicts "You win", "You lose", "Both fall", "Cannot hurt it", with "You barely win" and "You barely lose" when `bBarely`; reasons only when they apply, from `MyBlow` and `TheirBlow` ("Attacking from behind", "Attacking from the side", "Attacked from behind", "Attacked from the side", "You have high ground", "They have high ground", "They are in cover", "You are in cover"); "One on one" below; no seconds, health or damage figures; collapsed when unset.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Layout: alerts top centre, list top right, forecast at a fixed offset under it, low enough to clear the sandbox combat log (top right, y 100) when the list is collapsed. `ASkirmishHUD` draws a dashed gold line from `Forecast->From` to `To`.
- [ ] **Step 4:** Delete `WBP_Hud.uasset`, regenerate, build, `test --changed` passes.
- [ ] **Step 5:** `scripts/ue shot` with `-SandboxAttack`, and by hand in Play: aim at an enemy with a Group selected; check the panel, line, list and an alert.
- [ ] **Step 6: Commit** `feat: alerts, enemy list and fight forecast on the HUD`.

---

### Task 9: Declutter, minimap and docs

**Files:** Modify `UI/SkirmishHUD.{h,cpp}`, `UI/SkirmishHudWidgets.{h,cpp}`, the generator, `Game/SkirmishController.cpp`, `Player/SkirmishGamepadComponent.cpp` (keyboard hints move behind K and gain "Z look at alert"; gamepad hints stay as they are, always shown), the match menu's controls list, `UI/Tests/HudTests.cpp`, `docs/{game-design,architecture,hud-assets,current-state,decisions}.md`. Regenerate `WBP_Hud`.

**Interfaces:**
- Produces: `void ASkirmishHUD::ToggleKeys()`, `bool ASkirmishHUD::IsShowingKeys() const`; `FSkirmishMinimapMarker` adds `FString Label`.

- [ ] **Step 1: Failing tests:** `ToggleKeys` flips; on at first, and once closed it stays off through a rematch and a return to the menu until the game quits (no saved setting); minimap markers of your Groups carry "C", "1"…; `Orders` widgets' container is `Collapsed` when `!bOrdersShown` and your controlled Group is firing; with `!bOrdersShown` and it holding fire, only the Hold fire button shows, lit; with recipients, all buttons show.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** K binds `ToggleKeys`. Key guide and map seed draw only while shown (seed also while arranging); else a small "K keys". Orders box bound as `OrderBar`, pinned right of centre (position `(360, -24)`). Minimap pinned bottom left, labels drawn in `NativePaint`. `ArrowInset` = `FMargin(420, 190, 340, 200)`.
- [ ] **Step 4:** Delete `WBP_Hud.uasset`, regenerate, build, `test --changed` passes.
- [ ] **Step 5:** Update the docs named above (current-state records what was observed, decisions records the redesign and the spec's calls).
- [ ] **Step 6: Final checks:** full `scripts/ue test`; the engine `Build.sh` with `-DisableAdaptiveUnity` (command in `docs/development-workflow.md`); `scripts/ue shot` at 1280x720 and 1920x1080. Report files over 600 lines. Ask the owner for a hand-played check.
- [ ] **Step 7: Commit** `feat: quieter HUD with key guide on demand`.

**Review gate:** the owner plays a match and checks the cards, alerts, enemy list and forecast.

---

## Phase 3: Army Builder, Inspect

### Task 10: Unit facts and selectable rows

**Files:** Create `Source/SkirmishSandbox/UI/SkirmishBuilderDetails.{h,cpp}`. Modify `UI/SkirmishBuilderWidget.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishBuilderGen.cpp`, `UI/Tests/MenuTests.cpp`, `docs/code-map.md`. Regenerate `WBP_Builder`, `WBP_BuilderRow`.

**Interfaces:**
- Consumes: `SkirmishBaseDamage` (Task 3); `FArmyTeam::CheckAdd`, `Validate`; `SkirmishMaxHealth`, `SkirmishRangeCm`, `SkirmishSpotCm`, `ArmySpeedCm`.
- Produces:

```cpp
struct FSkirmishUnitFacts
{
    FName Id; FString Name; EArmyRole Role; int32 Cost = 0, Health = 0, DefensePercent = 0;
    int32 Melee = 0, Shot = 0;                        // Shot 0: no ranged attack
    double RangeM = 0, SightM = 0, SpeedMs = 0;
    FString Summary;
};
SKIRMISHSANDBOX_API FSkirmishUnitFacts UnitFacts(const FArmyUnitType& Unit, const FArmyRules& Rules);
// on USkirmishBuilderRowWidget: NameButton (USkirmishButtonWidget) joins RemoveButton, CountText, AddButton, ReasonText; Portrait and DetailText go.
// on USkirmishBuilderWidget:
void Select(FName Unit);                              // never buys
FName GetSelected() const;
TArray<TArray<USkirmishButtonWidget*>> Lines() const; // Commander; one line per row (name, -, +); Back, Start
```

- [ ] **Step 1: Failing tests** `SkirmishSandbox.UI.Builder.Facts` and `.Selection`:
  - Gate Wardens: cost 100, health 1120, defense 50, melee 45, shot 0, speed 3, sight 32. Marksmen: shot 75, range 40, sight 32. Pathfinders: 60, 32, 80. Berserkers: melee 45, shot 45, range 16.
  - changing `Combat.DefensePercentPerPoint` to 5 gives Gate Wardens 25.
  - on entry the first offered Unit is selected; `Select` changes nothing in the Team; changing Army drops the old selection; the Commander can be selected and has no - or +.
  - `Neighbour` moves down the same column, skips disabled buttons and falls back to the row's name; names stay usable when unaffordable or full.
  - keys 1-9, Shift+number and Backspace behave as before; buying the last affordable Unit leaves focus on a usable button.
  - Team limits: seven 100-point Dwarf buys leave 200 points and no free Group.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** `Summary`, first that applies, numbers from the facts: defense 40 or more "Absorbs {d}% of incoming damage and moves at {s} m/s."; range over sight "Shoots {r} m but sees {s} m: a spotter helps."; a shot "Shoots for {shot} at up to {r} m."; else "Fights up close for {melee} a hit at {s} m/s.". Focus or click selects, hover does not. Replace the two-per-row arithmetic in `Neighbour` and `Grid` with `Lines()`. Reasons keep `CheckAdd`'s priority. Selection shows a diamond.
- [ ] **Step 4:** Delete the two `.uasset` files, regenerate, build, `test --changed` passes.
- [ ] **Step 5: Commit** `feat: selectable builder rows`.

---

### Task 11: Detail panel

**Files:** Modify `UI/SkirmishBuilderWidget.{h,cpp}`, `SkirmishBuilderGen.cpp`, `UI/Tests/MenuTests.cpp`, `docs/{architecture,menu-style,current-state}.md`. Regenerate `WBP_Builder`.

**Interfaces:**
- Consumes: Task 10; `RoleIconName`, `RoleDisplayName`, `UnitPortraitName`, `EmblemTextureName`.
- Produces: bound widgets `DetailPortrait`, `DetailRoleIcon`, `DetailNameText`, `DetailRoleText`, `DetailSummaryText`, `DetailValuesText`.

- [ ] **Step 1: Failing test `.Detail`:** selecting Gate Wardens shows name, "Guards", "100 points", "1120 HP shared", "50% defense", "45 melee", "No ranged attack", "3 m/s", "32 m sight"; no figure count; with no per-Unit portrait the Army emblem shows and the name stays.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement** one framed panel: list left, detail right, points, slots and Commander above, Back and Start below. Refresh on selection, Team change and entry, not per frame. Localised text (`FText`).
- [ ] **Step 4:** Regenerate, build, `test --changed` passes. Shots at 1280x720 and 1920x1080: no overlap, footer visible, longest name fits.
- [ ] **Step 5:** By hand in Play: mouse and keyboard reach everything; New game, buy, Back, return, start, arrange, return from a match, change Army. Record what was seen.
- [ ] **Step 6: Commit** `feat: inspect a Group before buying it`.

**Review gate:** the owner explains shared HP and range against sight, inspects an unaffordable Group and builds both Armies without an unwanted buy. Then the owner says whether to build Compare (Task 12).

---

## Phase 4: Compare (optional, only when the owner asks)

### Task 12: Compare view

**Files:** Create `UI/SkirmishBuilderCompare.{h,cpp}`. Modify `UI/SkirmishBuilderWidget.{h,cpp}`, `UI/SkirmishBuilderDetails.{h,cpp}`, `SkirmishBuilderGen.cpp`, `UI/Tests/MenuTests.cpp`, docs, code map. Regenerate `WBP_Builder`; new `WBP_CompareRow`.

**Interfaces:**
- Produces:

```cpp
enum class ESkirmishSort : uint8 { Original, Cost, Health, Defense, Melee, Shot, Range, Sight, Speed };
// Indices into Facts in display order.
SKIRMISHSANDBOX_API TArray<int32> SortedUnits(TConstArrayView<FSkirmishUnitFacts> Facts, ESkirmishSort By, bool bDescending);
```

Widgets `InspectButton` and `CompareButton` add a line at the top of `Lines()`.

- [ ] **Step 1: Failing test `.Compare`:** by Sight high to low puts Pathfinders first, reversed puts it last; ties keep list order; Units without a shot stay last for Shot and Range both ways; `Original` restores; after sorting, key 1 still buys the first offered Unit, Shift+1 removes it, Backspace undoes the last buy; switching views keeps selection, counts and points.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Columns: name and shortcut, cost, HP, defense, melee, shot (dash, with a legend), range, sight, speed, count, - and +. Header stays while scrolling; first press sorts high to low, the second reverses, an arrow shows it. If columns crowd at 720p, split them into Combat and Movement sets with name, cost and buttons fixed.
- [ ] **Step 4:** Regenerate, build, `test --changed` passes; shots at both sizes.
- [ ] **Step 5: Commit** `feat: compare Groups in the builder`.

**Review gate:** the owner finds the farthest shooter and the best spotter, buys both and switches back. If Inspect alone did as well, question the table.

---

## Phase 5: Matchup (optional, only when the owner asks)

### Task 13: One hit against a sample enemy

**Files:** Modify the builder files of Tasks 10-11 (and 12 if built) and `UI/Tests/MenuTests.cpp`.

**Interfaces:** Consumes `SkirmishBlowDamage` with a chosen defender; frontal, level, no cover; shots assume a seen target in range and a clear path.

- [ ] **Step 1: Failing test `.Matchup`:** Marksmen deal 53 to Warriors and 38 to Tuskwall Orcs; a melee-only Unit shows no shot; changing the target changes no Team.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement:** up to three own Units against one "Sample enemy" from a playable opposing Army: cost, shared HP, melee, shot, range, sight, with the assumptions written beside the target. No winner, rate or time. Closing returns focus to the Unit it came from.
- [ ] **Step 4:** Build, `test --changed` passes. **Commit** `feat: sample matchup in the builder`.

---

## Close out

### Task 14: Final checks and documents

- [ ] **Step 1:** Full `scripts/ue test`; the engine `Build.sh` with `-DisableAdaptiveUnity` (command in `docs/development-workflow.md`); the [manual play check](../../development-workflow.md#manual-play-check) from the normal menu, with screenshots.
- [ ] **Step 2:** `docs/{current-state,decisions,architecture,menu-style,hud-assets}.md` say what shipped, what was blocked and what reviewers found. Once the owner has chosen the builder design, remove the browser prototypes and their links.
- [ ] **Step 3:** Report source files over 600 lines. **Commit** `docs: record the HUD and builder releases`.
