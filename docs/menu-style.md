# Fantasy battle UI

Try the [Army Builder prototypes](army-builder-prototype.html) in a browser. Use the bottom bar or arrow keys to switch between Inspect, Compare and Matchup while keeping the same draft team. These studies use a snapshot of Dwarf defaults and concept art. They do not launch a match or save purchases.

[Open the interactive reference](menu.html) locally in a browser. Try Build team with an empty name, toggle Reduce motion in Settings, then open Quit game. Escape closes a popup. The examples keep changes in memory and never start or quit Unreal. The working title in the game is now “Fantasy Battles”; the reference still shows “Skirmish”.

The main menu, army and map screen and both popups are implemented (see [architecture](architecture.md#menus-umg)). The team builder follows the same style. Of the prototypes above, Inspect is implemented: a Unit type's portrait, role and values beside the list, two values to a line so the screen fits 1280x720. Compare and Matchup wait for the owner's decision.

![Main menu with crossed axes and skull pennants above a bronze panel, with the ruined gate visible on the right](images/menu-reference.png)

## Start every screen here

Use the [battlefield concept](images/skirmish-concept.png) for composition and the [HUD assets](hud-assets.md) for materials. Keep the warm light, angular silhouettes and cool distant mountains. Put text on dark iron. Use bronze for structure, bright gold for focus and cream for words. Let the two pennants and the scenery carry the faction story. Keep the same frame and typography when factions change.

[menu.css](menu.css) is the runnable reference. Reuse its roles and [source art](../SourceArt/UI/) across screens. Change a shared role here and in the reference together. Avoid one-off fonts, gradients behind individual words, rounded pills, glow, photographic metal and text painted into textures.

## Type

Use [Alegreya SC Bold](../SourceArt/UI/Fonts/AlegreyaSC-Bold.ttf) for quick choices and [Alegreya](../SourceArt/UI/Fonts/Alegreya-Variable.ttf) Regular for reading. Both ship with the [SIL Open Font License](../SourceArt/UI/Fonts/Alegreya-OFL.txt). The second file comes from [Google Fonts](https://github.com/google/fonts/tree/main/ofl/alegreya). Keep the license with redistributed fonts.

| Role | Face | Size / line height in reference px | Example |
| --- | --- | --- | --- |
| Main title | SC 700 | 64 / 72 | Skirmish |
| Screen or popup heading | SC 700 | 36 / 44 | Discard changes? |
| Menu item and action | SC 700 | 26 / 32 | Build team |
| Section and field label | SC 700 | 22 / 28 | Team name |
| Message, input, help, error | Regular 400 | 20 / 28 | Enter a team name to continue. |
| Secondary hint | Regular 400 | 18 / 28 | Esc to return |

Write sentence case. The SC face creates the small capitals. Preserve player-entered case and punctuation. Center main titles and action labels. Left-align form titles, values and paragraphs. Use short verbs, name the consequence and keep one idea per line. Prefer “Discard changes” to “Yes”. Wrap prose at about 50 characters. Grow the panel before shrinking text.

## Materials

| Role | sRGB | Use |
| --- | --- | --- |
| Iron / well / raised | `#1D1A17` / `#110F0D` / `#342A21` | Panel / inset field / secondary button |
| Bronze / gold | `#92663B` / `#E7AE50` | Bevel and rule / active outline and studs |
| Cream / muted | `#FFF1CB` / `#CBB997` | Labels and values / helper or unavailable text |
| Enamel / red | `#174574` / `#922C26` | Primary / destructive action |
| Error | `#FFAD94` | Field border and corrective sentence |

These values follow the [panel](../SourceArt/UI/Vector/T_Frame_Panel.svg) and pennant artwork. In team comparisons reserve blue and red for team identity, use neutral actions with gold focus, and always show symbols with team colors.

## Layout recipes

Use an 8 px grid, 16 px between controls, 32 px from outer frame to content and at least 48 px clear of screen edges at 1280 × 720. Dimensions describe the browser reference at 100% zoom. Compare rendered sizes after Unreal DPI scaling.

- **Main menu** — Center a 384 px panel vertically, 8% from the left. Pair 72 px pennants with an 8 px gap. Follow the title with one diamond rule, then stack full-width actions. Focus the first playable action. Keep Quit last. Use a clean scene for production. The preview crops the concept and still shows battle markers.
- **Settings or team builder** — Keep one outer frame. Put the heading above the rule, group related rows with 24 px gaps, align controls to a common edge and keep Back and Apply visible below scrolling content. Use a check mark for on, an empty box for off and a numeric value beside sliders. Show the reason for unavailable options.
- **Popup** — Dim the screen with 67% black. Center a 544 px panel, cap height at 90% and scroll long content. Ask one question, explain the consequence, then place Cancel left and the named action right. Start on Cancel for irreversible actions. Keep focus inside and return it to the opener on close. Escape or controller Back cancels. Avoid stacking dialogs.
- **Text box** — Place a persistent label above a 56 px inset field with 16 px horizontal padding. Use a gold caret, cream value and muted example. Reserve a help line below. On invalid submit, preserve input, focus the field, add an error border and replace help with a specific fix. Clear the error when corrected.
- **Tooltip or notice** — Use a compact iron surface, 2 px bronze edge, 16 px padding and Regular body text. Anchor beside the control on hover or focus, flip inward near edges and keep essential instructions visible without hover.

## Interaction

| State | Shared treatment |
| --- | --- |
| Rest | Minimum 56 px high, 2 px bronze edge, small top highlight and dark lower bevel |
| Hover | Gold edge, brighten by 15% over 120 ms |
| Keyboard or controller focus | 3 px gold outline with 3 px clear space, independent of hover |
| Pressed | Invert bevel and darken by 15%, keep the label still |
| Selected | Persistent check or diamond beside the value, independent of focus |
| Disabled | Iron fill, muted label, skip navigation and activation, explain why nearby |

Use one primary action per panel. Support arrows or D-pad in visual order, Tab through a form and Enter or the bound confirm action to activate. Respect editing keys inside text fields. Match prompts to the current device and bindings. Remove transitions for reduced motion.

## Unreal handoff

1. In Content Browser open `Content/UI/Fonts/F_AlegreyaSC` for the existing display face. For body text, import a regular 400 face from the supplied Alegreya family and create a runtime Font. Verify mixed case and digits in Designer. The variable source is only tested in the browser. Use a static Regular release if the editor cannot render that weight.
2. Create shared UMG panel, action, field and dialog widgets before composing screens. Store the type roles and sRGB colors once in shared styles. Use localized text and measure the rendered result against the table. Browser px and Unreal font sizes can differ.
3. In the panel Border brush choose `T_Frame_Panel`, Draw As **Box**, white tint, margin **0.15625** on each side (40 / 256). Target a 16 px rendered corner. Keep studs square. Use plain bevels inside. Leave the existing match widget bindings alone.
4. Compose each screen from these widgets. Set initial focus, navigation and close behavior explicitly. Keep game rules and input bindings outside the art.

## Before accepting a new screen

- Compare at 1280 × 720, 1920 × 1080 and ultrawide. Check bright scenery, corner distortion, text clipping and visible focus at every edge.
- Try 30% longer labels, accented names, 0/O and 1/I, empty input and a long pasted value. Check the target language's glyphs and fallback face.
- Complete and cancel with mouse, keyboard and controller. Verify focus restoration, errors without color, disabled states and reduced motion.
- For runtime changes follow [development verification](development-workflow.md) and [HUD asset checks](hud-assets.md). Capture the actual screen and record observed results in [current state](current-state.md).
