# Army Builder implementation plan

> **Superseded for execution** by [the merged HUD and Army Builder plan](2026-12-28-hud-and-builder.md). Its player goal, measurements, wording and examples still apply.

**Status — proposed, 28 December 2026.** The [browser prototypes](../../army-builder-prototype.html) use a snapshot of the Dwarf roster. The Unreal builder still uses the original rows. No view has been approved for production. This plan leaves the [roadmap](../../roadmap.md) order unchanged.

**Player goal.** Before spending points, answer three questions. What does one Group bring? What do I give up by choosing it over another? How hard will it hit a particular enemy?

| Increment | Player decision | Stop and review when… |
| --- | --- | --- |
| 1. Inspect | Understand one Group and recruit it | Both Armies can finish team building with mouse, keyboard or gamepad. |
| 2. Compare | Choose between recruits using the same measurements | Players can sort, buy and return to Inspect without losing their place. |
| 3. Matchup, optional | Estimate a single hit against a chosen defense | The combat resolver agrees with every displayed value and players understand the assumptions. |

Ship Inspect independently. Add Compare as a view within the same screen. Try Matchup only if players still need help judging damage after using Compare. Keep prices, combat, AI, spawning, the map preview, saved state and the match flow unchanged.

## Before editing

- [ ] Read the [code map](../../code-map.md), [menu architecture](../../architecture.md#menus-umg), [menu guide](../../menu-style.md), [HUD assets](../../hud-assets.md) and [workflow](../../development-workflow.md). Compare the [menu reference](../../menu.html) with the three prototypes.
- [ ] Capture today's builder for both Armies at 1280 × 720. Record the initial focus, keyboard and controller actions, disabled reasons, Start behavior and the Team on return from a match. Check the current generated assets and their generator before editing either.
- [ ] Ask a player to pick a sturdy 100-point Group, find the longest shot and explain whether that Group can spot its own target at maximum range. Record answers, time and accidental purchases. Repeat with each increment using the same rules.
- [ ] Check the working tree for shared UI assets and tests. Coordinate edits before regeneration. Use the main checkout on dev or a branch from dev.

## What stays authoritative

Paths below are relative to `Source/SkirmishSandbox/`. Follow the existing area boundaries. Use the active Army and stable Unit ID for selection and the original offered index for shortcuts. Names, roles and display positions can repeat or change.

| Owner | Responsibility |
| --- | --- |
| `Army/ArmyRulesSettings` and `Army/ArmyRules` | Read current settings, the Commander and `Offered()`. Reuse existing conversions and role sizes. |
| `Army/ArmyTeam` | Allowance, remaining points, counts, Group limit, legality and purchase order. Read `CheckAdd` and `Validate` for availability. |
| `Player/SkirmishTeamBuilderComponent` | Keep all purchases, removal, undo and Start on the existing paths. No second Team in UI. |
| `UI/SkirmishBuilderWidget` | Bind the current view, selection, focus and refresh events. Keep the existing screen and menu step. |
| Proposed `UI/SkirmishBuilderDetails` | Build display values and formatted labels from rules and a Unit. Keep this independent of widget geometry and world actors. |
| `Combat/SkirmishCombat` | Calculate damage with `SkirmishBlowDamage`. Share existing logic with the preview. |
| `UI/SkirmishScreenComponent` and `Player/SkirmishFlowComponent` | Preserve screen lifetime, Back, map seed and transition to arrangement. |

Add each new source file to the code map in the same change. Put tests under the owning area's Tests directory. Keep game logic out of Game, widget Blueprints and the controller.

## Measurements and wording

Show numbers for **one Group** even when the player owns several. A Group with three figures shares one health pool. Never multiply health or a hit by figure count. Use localized text and sort using the underlying numeric values.

| Label | Production source and display |
| --- | --- |
| Cost / on team | Unit cost in points and number of purchased Groups of this type. Show Commander cost as already deducted. |
| Figures | `ArmyFigures(Role)`, with singular and plural labels. |
| Shared health | `SkirmishMaxHealth` in HP. |
| Defense | Defense rating × configured percentage per point. Describe the reduction before other modifiers and rounding. |
| Melee / shot | Base damage for one contact or ranged hit before defense. Reuse Combat with a zero-defense target and neutral conditions. Label absent shooting “No ranged attack” in Inspect and use a dash with a legend in Compare. |
| Shot range / sight | `SkirmishRangeCm` and `SkirmishSpotCm` divided by 100. Assume open, level ground. Explain shared spotting when range exceeds sight. |
| Speed | Existing Army speed conversion from cm/s to m/s. Show base movement on clear ground, retaining fractional values. |

Use the examples below as regression checks for today's defaults only. Change one test rule at a time to prove values follow settings. Keep the browser's hard-coded numbers out of Unreal.

| Example | What the player should see |
| --- | --- |
| Dwarf Commander | 300 of 1,200 points reserved. 900 available, 1 of 8 Groups occupied. The Commander can be inspected and cannot be removed. |
| Orc Commander | 200 reserved, 1,000 available, 1 of 8 occupied. |
| Gate Wardens | 100 points, 4 figures, 1,120 shared HP, 50% defense, 45 melee, no shot, 3 m/s, 32 m sight. |
| Marksmen | 75 base shot, 40 m range, 32 m sight. A teammate can spot the last 8 m. A clear shot is still required. |
| Pathfinders | 60 base shot, 32 m range, 80 m sight. A useful partner for Marksmen. |
| Berserkers | 45 melee and 45 shot, 16 m range. Equal attack ratings still allow throwing. |

## 1. Inspect first

### 1A. Make the current rows selectable

- [ ] Replace the seven-rating sentence with a focusable name, original shortcut, price, minus, count and plus. Use a single framed panel. Put remaining points, allowance, Group slots and the included Commander above the list. Keep Back and Start match visible below it.
- [ ] Show the first offered Unit on entry. If none are available, show the Commander and a short empty-list message. Keep the name selectable when the Group is unaffordable or all slots are filled.
- [ ] Selecting a name or focusing a row updates the detail panel without buying. Moving the pointer alone leaves selection unchanged. Indicate selection with a diamond and focus with the style guide outline. Selecting the Commander shows its details without adding a row to the purchase list.
- [ ] Keep number keys tied to offered order, Shift + number for removal and Backspace for removing the last purchase. Keep the existing Start shortcut. Ensure a focused control consumes activation only once. Esc or controller B follows the existing Back route.
- [ ] After a purchase or removal, refresh totals, counts, availability and the affected selection. Show a precise reason beside disabled purchases, including missing points or a full Team. Use the same priority as `CheckAdd`. Undo follows purchase order regardless of the visible selection.
- [ ] Replace the two-buttons-per-row assumption in `Grid` and `Neighbour`. Include Commander, names, view controls when present and footer actions. Preserve vertical movement in the same column where possible. Skip disabled controls, fall back to the row name and scroll focused rows into view. Recheck `FocusAfter` when the last affordable purchase disables multiple buttons.

### 1B. Add the detail panel

- [ ] Put name, role, figure count, price and one short tactical explanation above paired measurements. For example, “Wardens absorb half of incoming damage but move at 3 m/s.” Generate numeric claims from rules. Avoid claims like “fastest” unless evaluated against the current offered list.
- [ ] Use verified portraits keyed by Army and Unit ID. Use the Army emblem with a visible Unit name for missing or unapproved artwork. Check Marksmen and Pathfinders separately. The prototype's concept images require review before use in game.
- [ ] Update the generation path for `WBP_Builder` and `WBP_BuilderRow` alongside C++ bindings. Use the existing menu style, DPI scale and button assets. Refresh on selection, Team changes and screen entry. Avoid rebuilding the list every frame.
- [ ] In Unreal Editor, regenerate only affected widgets, open each in Designer, check named bindings and navigation, compile, save and reopen. Verify missing portrait fallback independently of the missing widget fallback. Track binary assets with Git LFS.

**Review gate.** A player can explain shared HP and the difference between range and sight, inspect an unavailable Group, and finish a valid Team without an unintended purchase. Check both Armies before moving on.

## 2. Compare from the same builder

- [ ] Add Inspect and Compare controls in the frame. Retain the same Team, selected ID, points, slot count and footer. Switching views changes only local UI state. Return to the selected Group in Inspect. Discard stale selection when changing Army.
- [ ] Start in offered order. Display name and shortcut, cost, figures, HP, defense, melee, shot, range, sight, speed, count and purchase controls. Reuse the measurements from Inspect. Keep column labels visible while scrolling.
- [ ] Sort a copy of the offered rows. First activation sorts a measurement high to low, second reverses it. Show an arrow and break ties by original index. Provide an original-order action. Keep non-shooters last for shot and range. Never reorder Team purchases.
- [ ] At 720p, test the longest names with real fonts. If columns crowd, split measurements into Combat and Movement sets with name, cost and purchase controls fixed. Keep all measurements accessible by gamepad. Preserve selected ID and focus through sorting.
- [ ] Test sorting by sight, then pressing 1 to buy the first original recruit, removing it with Shift + 1 and undoing a different last purchase. Verify view changes keep counts and point totals identical.

**Review gate.** A player can identify the farthest shooter and best spotter, buy both, then switch back without losing selection or changing the map. If inspection alone solves these tasks equally well, review whether the table earns its space.

## 3. Optional Matchup

- [ ] Prototype the smallest useful comparison with up to three friendly recruits and one sample enemy from a playable opposing Army. Label it “Sample enemy” so players know this reveals nothing about the actual opponent. Derive options from offered lists.
- [ ] For each candidate show cost, shared HP, melee damage, shot damage, range and sight. Use independent contact and ranged contexts. For shots assume a visible target in range and a clear path. Use frontal hits on level ground without cover. Show those assumptions beside the target.
- [ ] Calculate each result through Combat using current attacker, defender and settings. Let the resolver handle integer rounding. Show no shot for a melee-only Group. Avoid predicting winners, attack frequency or time to kill.
- [ ] Check Marksmen against Warriors (30% defense, 53 damage) and Tuskwall Orcs (50%, 38 damage). Confirm changing the target leaves the Team untouched. Keep recruitment on the same purchase path as Inspect.
- [ ] Return focus to the originating recruit when closing Matchup. If players mistake the example for the enemy lineup or a battle prediction, revise the explanation before considering release.

## Verification and handoff

| Check | Expected result |
| --- | --- |
| `SkirmishSandbox.UI.Builder` tests | Display values follow changed rules, sorting retains IDs and original keys, hidden Units stay hidden, disabled rows remain inspectable, focus recovers after buying and removing. |
| Team limits | Seven 100-point Dwarf purchases fill all slots with 200 points left. Four 200-point purchases leave 100 points and room for one cheaper recruit. Removing or undoing restores availability. |
| Input and layout | Mouse, keyboard and gamepad can reach every action. Check 1280 × 720 and 1920 × 1080 with the longest Unit names, full Team and missing portraits. No overlapping text or hidden footer. |
| Flow | Enter through New game, choose each Army, recruit, go Back, return, start, arrange and inspect spawned Group sizes. Check the preview seed, return from match, change Army and confirm old recruits clear. |
| Recovery | Try a Commander-only Team, no offered rows in a test fixture, a missing optional portrait and the existing missing-builder keyboard fallback. |

For each implementation step run `scripts/ue build && scripts/ue test --changed`. Before reporting a feature complete, follow the [manual play check](../../development-workflow.md#manual-play-check) with the normal menu launch and record screenshots and observed outcomes. With the editor closed, verify the committed-code build and finish with the full suite.

```sh
ENGINE_ROOT="/Users/Shared/Epic Games/UE_5.9"
"$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex -DisableAdaptiveUnity
scripts/ue test
```

Record what passed, what was blocked and the player review findings in [current state](../../current-state.md). Update the menu guide and architecture for shipped behavior. Record accepted design choices in [decisions](../../decisions.md). Commit each completed increment to dev. Retire the browser variants and their links once the owner has chosen the final design.
