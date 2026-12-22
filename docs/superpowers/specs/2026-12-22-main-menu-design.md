# Main menu design

Status: approved by the owner ("build it") on 2026-12-22 and built. Changed during the build: Elves are a third army, because they entered the wiki after approval.

## Intent

The game gets a front door under the provisional name **Fantasy Battles**: a main menu, then army and map selection before the existing team builder. The owner asked for New game, Settings and Exit; an army choice; a minimap with its seed; a button (circle with arrows) that makes a new map; and the look of the UI style guide (docs/menu-style.md).

## Flow

```
Main menu ── New game ──> Army and map ── Continue ──> Team builder ── Start ──> Match
   │ Settings (panel)         │ Back ──> Main menu        │ Back ──> Army and map   │ B ──> Team builder
   └ Exit (confirm popup)
```

```
FANTASY BATTLES        NEW GAME
[ New game ]           Army: [Dwarves ◆] [Orcs & Goblins]
[ Settings ]           ┌ minimap ┐   Map seed 1725360925  [↻]
[ Exit     ]           [ Back ]                  [ Continue ]
```

## Goals

- A launch with no flags opens on the main menu.
- The armies are Dwarves, Orcs & Goblins and Elves, as in docs/art-direction.md. Dwarves is selected first; the choice is remembered until the game closes.
- The match is played on the map whose minimap and seed were shown.
- Every menu screen works with mouse, keyboard and controller, and follows the style guide: shared panel, button and popup, type roles, colours, focus and disabled states.
- The team builder opens with the Commander selected (already implemented, commit 0177208).

## Non-goals

- Different units, stats or models per army. Figures stay placeholders.
- Real settings (roadmap milestone 7).
- Restyling the team builder. It keeps its canvas look and gains only a Back control.
- An in-match pause menu, saving, or a second player.
- Renaming the Unreal project or module.

## Anti-goals

- The shown seed differs from the map that gets played.
- A match key does something behind a menu (for example B opening the builder from the main menu).
- `-SandboxTeam=` or the existing tests going through the new menu.

## Constraints

- AGENTS.md: work on `dev` without worktrees (the owner allowed a worktree for this build); keep gameplay independent of the final name and theme.
- `WBP_*` assets are generated once by `scripts/create_hud_assets.py` and never overwritten.

## Approaches

| Approach | Trade-off |
| --- | --- |
| **A. UMG screens over the current level** (picked by the owner) | Reuses the backdrop map behind the builder. More menu state in the controller. |
| B. A separate menu level | Cleaner split, but army and seed must survive a level load, needs a new map asset, and builds the map twice. |
| C. Draw on the HUD canvas like the builder | Quickest, but frames, fonts and focus would be hand work, against the guide's handoff. |

## How it works

- **State.** The controller holds one current step: main menu, army and map, builder, match. It replaces the builder yes/no flag. Match input is ignored outside a match. Menu logic lives in its own file, like `SandboxOrders.cpp`.
- **Screens.** C++ base widgets hold behaviour; generated `WBP_*` assets hold the look. Settings and the quit confirmation are popups over the main menu.
- **Map preview.** Entering New game from the main menu builds a map with a fresh random seed behind the screen and removes any leftover enemies and shots. Regenerate builds another. Back from the builder keeps the current map.
- **Seed.** Continue pins the shown seed for the next Start. A later rematch from the builder gets a new map, as today. With `-SandboxSeed=N` the preview shows N and regenerate is disabled.
- **Minimap.** The same picture of the map plan the match HUD draws, with no dots. The seed sits beside it, worded as in the game ("Map seed N").
- **Team.** Rules and the team are the same for both armies, so switching army keeps the team.

## Decisions made by the agent

1. **Army in the match:** emblems and portraits follow the chosen army; the enemy shows the other army's emblem.
2. **Side colours stay:** you are blue and the enemy red whatever the army, with blue-skull and red-axes pennants added from the vector sources.
3. **Orc portraits:** four crops from the existing concept art, the same way the dwarf placeholders were made.
4. **Settings:** a panel saying there are no settings yet, with Back.
5. **Exit:** asks first, with Cancel focused, as in the style reference.
6. **Title:** "Fantasy Battles" may wrap to two lines in the panel; the text is not shrunk. The name is written in one place.
7. **Back:** Esc or controller B goes one screen back; on the main menu it does nothing. The team builder also gets a Back button.
8. **Controller:** the menus work with it. Composing a team still needs keyboard or mouse, as today.

## Verification

- Tests: step changes, match input ignored in menus, previewed seed equals match seed, regenerate changes the seed, army choice reaches the HUD, launch flags skip the menus.
- `scripts/ue build` and `scripts/ue test` pass.
- Screenshots of each screen at 1280x720, 1920x1080 and ultrawide, compared with the style reference.
- Update game design, architecture, current state, the roadmap and the "Run the game" note in AGENTS.md (it names the team builder as the first screen).

## Left to the builder

Widget and class names, layout inside the style guide's recipes, how the Regular font is imported (the guide allows a static release if the variable file will not render), and the order of work.
