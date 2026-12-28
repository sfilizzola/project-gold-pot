# Battle Captain HUD Implementation Plan

> **Superseded for execution** by [the merged HUD and Army Builder plan](2026-12-28-hud-and-builder.md).

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the match HUD with the Battle Captain layout: named Groups with live state, named seen enemies, alerts and a fight forecast, with less clutter.

**Architecture:** The game records what happened (Combat, Characters, Player), `BuildHudState` turns it into plain data, UMG widgets draw it. Widget assets come from the editor-only generator `SkirmishSandboxUIGen`. The HUD changes no game outcome.

**Tech Stack:** Unreal Engine 5.9 C++, UMG, Python editor scripts, `scripts/ue`.

**Spec:** [../specs/2026-12-28-hud-battle-captain-design.md](../specs/2026-12-28-hud-battle-captain-design.md). Read it first.

## Global Constraints

- Follow `AGENTS.md`: ponytail for code, work on `dev`, no worktrees, never push or touch `main`.
- Other sessions work in this checkout. Stage files by name, never `git add -A`. Before Task 1, `git status`; if files this plan touches have uncommitted changes, stop and ask.
- After each task: `scripts/ue build && scripts/ue test --changed`, both pass. Close the editor first.
- Each new or renamed source file gets its row in `docs/code-map.md` in the same commit (the tests check).
- An area includes only itself and earlier areas: Army, Map, Movement, Characters, Combat, Sight, Orders, Match, Player, Sandbox, UI, Game.
- Game tests are named `SkirmishSandbox.<Area>.…`, in `<Area>/Tests/`, using `TestSupport/` helpers as `UI/Tests/HudTests.cpp` does.
- Widget sizes are at 1080p. Colours from `UI/SkirmishMenuStyle.h`. Words, not colour alone.
- Nothing about a Hidden enemy reaches the screen.
- `SkirmishUIGenLibrary.cpp` is already over 600 lines: add to it, and tell the owner it needs a split.
- New assets (`.uasset`, `.png`) go through Git LFS as the existing ones do.

## Review Focus

- 8 Groups, several fallen: the cards fit above the minimap at 1280x720 and keep number order.
- The Commander is lost: its card greys, control passes on, no card shows "You" twice.
- The aimed enemy dies or goes Hidden: forecast, attack line and enemy row vanish the same frame.
- Rematch or back to menu: no alert, fallen card or combat tag from the last match.
- A Group unable to hurt the target: the forecast says so and never divides by zero. Your own hold fire is ignored by the forecast.

---

### Task 1: Fight forecast

**Files:** Create `Source/SkirmishSandbox/Combat/SkirmishForecast.{h,cpp}`, `Combat/Tests/ForecastTests.cpp`. Modify `docs/code-map.md`.

**Interfaces:**
- Consumes: `SkirmishBlowDamage`, `FSkirmishBlowContext`, `FArmyCombatRules` (`Combat/SkirmishCombat.h`).
- Produces:

```cpp
enum class ESkirmishForecast : uint8 { Win, Lose, BothFall, NoHarm };
struct FSkirmishForecast
{
    ESkirmishForecast Result = ESkirmishForecast::NoHarm;
    int32 Deal = 0, Take = 0;          // per blow
    float Seconds = 0.f;               // 0 for NoHarm
    float MineLeft = 1.f, TheirsLeft = 1.f;   // share of the health each has now
};
SKIRMISHSANDBOX_API FSkirmishForecast SkirmishForecastFight(const FArmyStats& Mine, int32 MyHealth, const FSkirmishBlowContext& MyBlow,
    const FArmyStats& Theirs, int32 TheirHealth, const FSkirmishBlowContext& TheirBlow, const FArmyCombatRules& Rules);
```

- [ ] **Step 1: Write failing test `SkirmishSandbox.Combat.Forecast`** with default rules. Warriors stats `{3,4,0,0,3,3,2}`, health 840, both contexts `bContact`:
  - mirror: `BothFall`, Deal 42, Take 42, Seconds 20.
  - `MyBlow.Side = Behind`: `Win`, Deal 55, Seconds 16, MineLeft `0.2`, TheirsLeft 0.
  - swapped (their blow from behind): `Lose`, Seconds 16.
  - Berserkers `{3,3,3,2,1,3,4}` (840) shooting (`bInRange`) at Brute `{5,5,0,0,3,2,1}` (1400), their context empty: `Win`, Take 0, Deal 32, Seconds 44, MineLeft 1.
  - both contexts empty: `NoHarm`, Seconds 0.
  - Deal 0 with Take above 0: `Lose`, Seconds from their blows.
  - one side health 0: `Lose` (mine) with Seconds 0, no crash.
  - agreement: for the second case, looping `SkirmishResolveBlows` until one health is 0 takes the same number of blows.
- [ ] **Step 2:** `scripts/ue build` fails: header missing.
- [ ] **Step 3: Implement.** Blows to kill = health divided by damage, rounded up; damage 0 means never. Seconds = fewer blows x `Rules.SecondsPerBlow`. No loop.
- [ ] **Step 4:** `scripts/ue build && scripts/ue test --changed` passes.
- [ ] **Step 5: Commit** `feat: forecast a fight between two Groups`.

---

### Task 2: Remember blows and wiped-out Groups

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

### Task 3: HUD state for the new layout

**Files:** Modify `UI/SkirmishHudState.{h,cpp}`. Test: `UI/Tests/HudTests.cpp`.

**Interfaces:**
- Consumes: Tasks 1 and 2.
- Produces:

```cpp
enum class ESkirmishActivity : uint8 { Order, Moving, UnderAttack, Shooting, Fighting };
enum class ESkirmishEdge : uint8 { None, AttackedBehind, Flanked, AttackingBehind, Flanking, HighGround, InCover };
// FSkirmishGroupView adds: FString Name; EArmyRole Role; ESkirmishActivity Activity; ESkirmishEdge Edge; FString Against;
// FSkirmishEnemyView adds: FString Name; EArmyRole Role;
struct FSkirmishFallenView { int32 Number; FString Name; EArmyRole Role; ESkirmishPortrait Portrait; };
struct FSkirmishForecastView { FString Mine, Theirs; FVector From, To; bool bHigher = false; FSkirmishForecast Forecast; };
// FSkirmishHudState adds: TArray<FSkirmishFallenView> Fallen; TOptional<FSkirmishForecastView> Forecast; bool bOrdersShown;
SKIRMISHSANDBOX_API FString ActivityText(const FSkirmishGroupView& Group);   // "Fighting Warriors · Flanked"
SKIRMISHSANDBOX_API TOptional<FSkirmishForecastView> BuildForecast(const APlayerController& Controller, const ASkirmishCharacter* Enemy);
```

`DefenseFraction` and `Defense` are removed (Task 6 removes their last use; keep them until then). Live Groups stay in `Groups`, so arrows, routes and overheads need no change.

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

### Task 4: Alerts and "look there"

**Files:** Create `Player/SkirmishAlertComponent.{h,cpp}`, `Player/Tests/AlertTests.cpp`. Modify `Game/SkirmishController.{h,cpp}`, `UI/SkirmishHudState.{h,cpp}`, `Orders/Tests/CommandTests.cpp` (the "is free" key list near line 1283 loses `EKeys::Z`), `docs/code-map.md`.

**Interfaces:**
- Consumes: `OnBlow`, `OnWiped`, `Flow->OnLeavingMatch`, and a new `FSimpleMulticastDelegate USkirmishMatchComponent::OnSidesSet` broadcast at the end of `SetSides()` (every spawn path, sandbox start and restart included, goes through it). Modify `Match/SkirmishMatchComponent.{h,cpp}` too.
- Produces:

```cpp
enum class ESkirmishAlert : uint8 { Flanked, AttackedBehind, Lost, EnemyDestroyed, Sighted };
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

Texts: `"1 Warriors: flanked"`, `"1 Warriors: attacked from behind"`, `"4 Warriors wiped out"`, `"Brute destroyed"`, `"Brute sighted"` (the Unit's `Name`).

- [ ] **Step 1: Failing test `SkirmishSandbox.Player.Alerts`:** a side blow on your Group gives one `Flanked` with that text; a second within 8 s gives none; a front blow and your own blows on the enemy give none; wipe gives `Lost` with `At` on the Group, not the map centre; enemy wipe `EnemyDestroyed`; an unseen enemy gives no `Sighted`, one after it is seen, never a second; four events keep 3; after 8 s none; `Reset` empties and allows `Sighted` again; `LookAtLatest` faces the control yaw at `At` within 1 degree, and does nothing with no alert.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Controller creates it, wires the delegates in `PostInitializeComponents` (`OnWiped` for both rosters), resets on `OnSidesSet` and `OnLeavingMatch`, calls `Advance` from `PlayerTick`, binds Z. `FSkirmishTestWorld` may not tick the controller: the test calls `Advance` itself.
- [ ] **Step 4:** Build and `test --changed` pass.
- [ ] **Step 5: Commit** `feat: battle alerts and Z to look there`.

---

### Task 5: Role icons

**Files:** Create `SourceArt/UI/Vector/T_Role_{Guards,Warriors,Archers,Riders,Brute,Commander}.svg` and the PNGs in `SourceArt/UI/`. Modify `scripts/create_hud_assets.py`, `docs/hud-assets.md`.

- [ ] **Step 1:** Draw six 256x256 cream-on-transparent icons with a dark outline: shield, sword, bow, horse head, fist, crown. Readable at 24 px; silhouettes differ.
- [ ] **Step 2:** Render with headless Chrome as `docs/hud-assets.md` describes.
- [ ] **Step 3:** Add `"T_Role_": "/Game/UI/Icons"` to `FOLDERS`; run `scripts/ue py scripts/create_hud_assets.py`. Expected: six `imported T_Role_…` lines, no `FAILED`.
- [ ] **Step 4:** Look at the PNGs at 24 px; document the six rows.
- [ ] **Step 5: Commit** `art: role icons for the HUD`.

---

### Task 6: Cards, bars and overhead marks

**Files:** Modify `UI/SkirmishHudWidgets.{h,cpp}`, `SkirmishSandboxUIGen/SkirmishUIGenLibrary.cpp`, `UI/SkirmishHudState.{h,cpp}`, `UI/Tests/HudTests.cpp`. Regenerate `Content/UI/WBP_{Hud,UnitCard,UnitBars,Overhead}.uasset`.

**Interfaces:**
- Consumes: Tasks 3 and 5.
- Produces: `USkirmishCardWidget` binds `RoleIcon` (UImage), `NameText` and `StateText` (UTextBlock); it keeps `NumberText`, `CountText`, `DistanceText`, `Bars`, `OrderIcon`, `Portrait`, `Frame` and the chips; its `LabelText` and `HealthText` go (the marker widget keeps its own `LabelText`). It has `void ShowFallen(const FSkirmishFallenView&, ESkirmishArmy)`. `USkirmishBarsWidget::Show(float HealthFraction, bool bEnemy = false)`. `USkirmishOverheadWidget` binds `RoleIcon` and `Plate` (UBorder) and has `void ShowSide(bool bEnemy, EArmyRole Role)`; `Emblem` leaves the overhead widget, `ActiveCard` leaves `USkirmishHudWidget`, `DefenseBar` leaves the bars widget. `ShowBrief(true)` hides the bars and the role plate, leaving the text and chips.

- [ ] **Step 1: Change `UI.Hud.WidgetAssetsFill`** to expect: 8 cards in number order with fallen ones in place, portrait grey-tinted and `StateText` "Lost"; `StateText` equals `ActivityText`; `NumberText` "1" and `NameText` "Warriors"; `RoleIcon` brush `T_Role_Warriors`; overhead title is the number for yours, the name for a seen enemy, "Hidden" for a hidden one; no `ActiveCard`. Drop the emblem and defense assertions.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement** widgets and generator: card 300x76 with 4 px gap; the active card keeps `ActiveColor` and reads "You"; fallen at 60% opacity. Then remove `Defense`/`DefenseFraction`.
- [ ] **Step 4:** Delete the four `.uasset` files, run `scripts/ue py scripts/create_hud_assets.py` (expected: `created` for those four).
- [ ] **Step 5:** Build and `test --changed` pass. `scripts/ue shot Saved/AgentLogs/hud-cards.png -SandboxTeam=Dwarves:Warriors,Berserkers,Riders,Guards,Brute,Warriors,Berserkers -ResX=1280 -ResY=720`; look: 8 cards, readable, clear of the screen's lower third.
- [ ] **Step 6: Commit** `feat: named Group cards and overhead marks`.

---

### Task 7: Alerts, enemy list and forecast on screen

**Files:** Create `UI/SkirmishIntelWidgets.{h,cpp}`. Modify `UI/SkirmishHudWidgets.{h,cpp}`, `UI/SkirmishHUD.{h,cpp}`, the generator, `UI/Tests/HudTests.cpp`, `docs/code-map.md`. Regenerate `WBP_Hud`; new `WBP_AlertLine`, `WBP_EnemyRow`, `WBP_EnemyList`, `WBP_Forecast`.

**Interfaces:**
- Consumes: `FSkirmishHudState::{Alerts, Enemies, Forecast}`.
- Produces: `USkirmishAlertLineWidget::Show(const FSkirmishAlertEntry&, bool bLatest)`; `USkirmishEnemyRowWidget::Show(const FSkirmishEnemyView&)`; `USkirmishEnemyListWidget::Refresh(const FSkirmishHudState&)` (collapsed with no named enemy, or in the sandbox); `USkirmishForecastWidget::Show(const TOptional<FSkirmishForecastView>&)`. `USkirmishHudWidget` binds `Alerts` (UVerticalBox), `EnemyList`, `Forecast`.

- [ ] **Step 1: Failing test `UI.Hud.IntelWidgets`:** latest alert line ends "Z: look", others do not; list has a row per seen enemy, none for Hidden, collapsed when empty; forecast headings "2 Berserkers → Brute"; verdicts "You win in about 24 s", "You lose in about 24 s", "Both fall in about 20 s", "Cannot hurt it"; "if nobody else joins" below; "high ground +25%" only when `bHigher`, the number from the rules; collapsed when unset.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** Layout: alerts top centre, list top right, forecast at a fixed offset under it, low enough to clear the sandbox combat log (top right, y 100) when the list is collapsed. `ASkirmishHUD` draws a dashed gold line from `Forecast->From` to `To`.
- [ ] **Step 4:** Delete `WBP_Hud.uasset`, regenerate, build, `test --changed` passes.
- [ ] **Step 5:** `scripts/ue shot` with `-SandboxAttack`, and by hand in Play: aim at an enemy with a Group selected; check the panel, line, list and an alert.
- [ ] **Step 6: Commit** `feat: alerts, enemy list and fight forecast on the HUD`.

---

### Task 8: Declutter, minimap and docs

**Files:** Modify `UI/SkirmishHUD.{h,cpp}`, `UI/SkirmishHudWidgets.{h,cpp}`, the generator, `Game/SkirmishController.cpp`, `Player/SkirmishGamepadComponent.cpp` (hint text gains "K keys" and "Z look at alert"), the match menu's controls list, `UI/Tests/HudTests.cpp`, `docs/{game-design,architecture,hud-assets,current-state,decisions}.md`. Regenerate `WBP_Hud`.

**Interfaces:**
- Produces: `void ASkirmishHUD::ToggleKeys()`, `bool ASkirmishHUD::IsShowingKeys() const`; `FSkirmishMinimapMarker` adds `FString Label`.

- [ ] **Step 1: Failing tests:** `ToggleKeys` flips; off by default, on by default in a sandbox fight; minimap markers of your Groups carry "C", "1"…; `Orders` widgets' container is `Collapsed` when `!bOrdersShown`.
- [ ] **Step 2:** Build fails.
- [ ] **Step 3: Implement.** K binds `ToggleKeys`. Key guide and map seed draw only while shown (seed also while arranging); else a small "K keys". Orders box bound as `OrderBar`, pinned right of centre (position `(360, -24)`). Minimap pinned bottom left, labels drawn in `NativePaint`. `ArrowInset` = `FMargin(420, 190, 340, 200)`.
- [ ] **Step 4:** Delete `WBP_Hud.uasset`, regenerate, build, `test --changed` passes.
- [ ] **Step 5:** Update the docs named above (current-state records what was observed, decisions records the redesign and the spec's calls).
- [ ] **Step 6: Final checks:** full `scripts/ue test`; the engine `Build.sh` with `-DisableAdaptiveUnity` (command in `docs/development-workflow.md`); `scripts/ue shot` at 1280x720 and 1920x1080. Report files over 600 lines. Ask the owner for a hand-played check.
- [ ] **Step 7: Commit** `feat: quieter HUD with key guide on demand`.
