# Controls and camera

**Accepted design direction.** This page describes the intended experience. See [current controls](game-design.md#controls-implemented) for what works today and the [implementation plan](controls-and-camera-plan.md) for the build order. Bindings, camera values and interaction details below are starting points for playtesting.

**Partly replaced (2026-12-25).** [Commander-first controls](superpowers/specs/2026-12-25-command-controls-design.md) replaces this page where they differ. The sections marked **Replaced** below are kept as history. The camera framing, placement preview and competitive visibility rules still stand. What the game does today is in [current controls](game-design.md#controls-implemented).

## Player experience

**Replaced:** the example's keys (Shift selection while controlling slot 1, holding Q to order, selection kept after an order) are no longer how it works. See [who you control](superpowers/specs/2026-12-25-command-controls-design.md#who-you-control).

Move one formation directly while giving orders to others in real time. A numbered slot represents a whole group, including a Commander or Large Unit acting alone. The same slot survives casualties. The player should always be able to answer three questions.

- Which group moves when I press W?
- Who will receive the next order?
- Where will each member stand when the group arrives?

For example, drive the Commander in slot 1 along a road. Hold Shift and press 2 and 3. Hold Q, point beside a ruin, then drag with the right mouse button to face both groups toward the pass. Check their footprints and release to commit. Release Q and keep moving. Groups 2 and 3 remain selected for further orders. Press 2 to take control of that group, stop its ordered move and clear the selection. Group 3 continues.

## Two views of the same battle

**Action view** starts each match. Frame a lone character low and slightly left. Center a formation across the lower part of the screen with a clear crosshair and enough visible ground to judge spacing. Orbit freely around the group. Keep camera-relative movement predictable as the player turns.

**Tactical view** raises the camera over the same group. Show a cursor, friendly selections, current orders and placement previews. WASD still moves the active group. The camera follows it throughout. Returning restores the previous action zoom and pitch while retaining deliberate heading changes. Neither view pauses or slows the match.

| Tuning parameter | Lone character | Formation | Tactical |
| --- | --- | --- | --- |
| Distance from focus | 3.5–5 m | 6–9 m | 12–18 m |
| Default downward pitch | 12–18° | 20–28° | 45–60° |
| Horizontal field of view at 16:9 | 85–90° | 85–90° | 85–90° |
| Framing | Shoulder offset | Centered | Centered |

Start with a consistent field of view across modes and a 0.25–0.4 second transition. Adjust distance for body size and formation footprint. Limit the effect of stragglers on both focus and zoom. Smooth reformation after losses. Camera collision takes priority over preferred distance near walls, trees and terrain. Restore framing smoothly when clear.

## PC match controls

**Replaced** by the [spec's inputs](superpowers/specs/2026-12-25-command-controls-design.md#inputs-match). Z, G, R, Shift + Tab, 8 and the B exit are gone.

| Input | Action view | Tactical view |
| --- | --- | --- |
| WASD, Space, Left Ctrl | Move, jump, hold to crouch | Same |
| Mouse | Look | Move cursor |
| Mouse wheel | Adjust action distance | Adjust tactical distance |
| Middle mouse | Recenter | Click to recenter, drag to orbit |
| Q | Hold to enter | Release to return, optional toggle |
| 1–8 | Take control by slot | Same |
| Tab / Shift + Tab | Next / previous living group, wrap around | Same |
| Shift + 1–8 | Toggle recipients individually | Same |
| R | Select all other living groups | Same |
| Left click / drag | Reserved for future combat or abilities | Select friendly group / box-select groups |
| Right click | Context order at crosshair | Context order at cursor |
| Right drag on ground | Set destination and facing using aim | Set destination and facing using cursor |
| Z / X / C | Idle / Defend / autonomous Attack | Same |
| F / G | Toggle Follow / move to crosshair | Same keyboard shortcuts, G still uses screen center |
| Esc | Cancel pending gesture first, otherwise clear selection | Same |
| B | Return to team builder | Same |

Builder input remains independent. Returning to the builder clears pending gestures and restores the builder cursor. In Unreal Play In Editor, Escape can stop play. Verify cancellation in a standalone window.

## Selection, orders and feedback

**Replaced** by the spec's [orders](superpowers/specs/2026-12-25-command-controls-design.md#orders) and [feedback](superpowers/specs/2026-12-25-command-controls-design.md#feedback). Stances no longer exist and the selection clears after every order.

- Give the controlled group a distinct label and symbol. Mark recipients separately on roster cards and in the world. Show the pending action and recipients before confirmation. Use shape and text alongside color.
- Exclude the active group from command selection. Tactical click or box replaces recipients. Shift modifies selection. Clicking empty ground clears it. Selecting recipients never switches control.
- With no recipients, Z/X/C set the controlled group's stance. F, G and contextual group orders require recipients. Show a selection hint when empty. Never silently send everyone.
- Right click on ground orders movement. A visible enemy sets a priority attack target. A friendly group sets a specific follow leader. F follows whoever is currently controlled. Both are the Follow stance, so a move or attack order interrupts it and following resumes afterwards. A named leader stays the leader even while you control it. If it is wiped out, its followers become Idle where they stand. Reject self-follow and cycles.
- Preserve the stance through a move and resume it on arrival. A new stance cancels movement. Attack stance lets AI choose targets. A priority attack names a specific target. It is an order, like a move: it overrides any stance, and the group resumes that stance where it ended up once the target is destroyed or can no longer be attacked.
- Keep recipients selected after issuing an order or changing view. Switching control clears them. Cancel an unfinished drag on mode exit, switch or loss of focus. A canceled gesture issues nothing.

## Placement

Show a live preview while aiming a ground order. Anchor the destination on press, use drag direction for facing and commit on release. A click without a drag faces each group along its direction of travel. Several recipients stand in a line abreast across the facing direction, centred on the destination and keeping their current left-to-right order so paths do not cross. A line too wide for the space wraps into a second row behind, before any adjustment below. Show each member's intended position, separate adjacent groups, draw a facing arrow and indicate the planned route. Use surviving membership and actual body sizes.

| Feedback | Meaning |
| --- | --- |
| Green outline and check | Valid placement |
| Amber dashed outline and warning | Reachable with a terrain penalty or adjusted position |
| Red crossed footprint | Blocked or unreachable |

Show adjustments before confirmation. A blocked footprint first moves to the nearest open spot within about 3 m (a playtest value). If any recipient still has no reachable spot, reject the whole order with a reason: nobody moves and existing orders stay. Recheck on release if terrain, membership or occupancy changes. Preview describes arrival before autonomous behavior resumes.

## Switching and combat

**Replaced in part:** a double tap takes control, and a group you leave defends or finishes your fight instead of resuming a stance. Left click attacks ([fighting](superpowers/specs/2026-12-25-command-controls-design.md#fighting)). The camera transition rules still stand.

Preserve world viewing direction. Use a short transition nearby and an immediate cut with a brief visual cue across long distances. Avoid flying through intervening terrain. Blend framing changes between sizes. On elimination, choose the next living slot. If none remain, clear control and orders safely until match rules define the outcome.

Taking control cancels that group's pending movement and suspends autonomous locomotion. Retain its stance and resume autonomous behavior when control leaves. Other groups keep their orders.

**Hybrid combat is the intended direction.** The player steers and chooses priorities. Members may engage according to stance without taking over movement. Currently only AI groups attack. Controlled-group firing, manual attacks and abilities need a separate combat specification before implementation.

## Controller and accessibility

**Replaced in part:** the gamepad has not been redesigned for commander-first controls. Its current buttons are listed in [current controls](game-design.md#controls-implemented).

| Xbox input | Proposed behavior |
| --- | --- |
| Left / right sticks | Move / look, with center aim for tactical orders |
| LB / RB | Previous / next living group |
| LT / RT | Tactical view / contextual order |
| A / B | Jump / crouch, B cancels a pending tactical gesture first |
| X / Y | Move / toggle Follow |
| D-pad up / left / down / right | Attack / Defend / Idle / select all others |
| Left stick click | Open or close eight-slot selection wheel |
| Right stick click | Recenter |
| Menu | Retain builder start and return behavior |

In the wheel, highlight a slot with the right stick, toggle with A and offer All. Suppress underlying actions while the wheel owns input. A later [settings screen](roadmap.md) provides remapping with updated prompts, separate axis sensitivity and inversion, adjustable FOV, smoothing and reduced motion, and hold/toggle alternatives. Offer single-input alternatives to chords. Keep shake and blur optional if introduced.

## Competitive visibility

Use the same camera limits for both sides. A team learns enemy positions through its living units' sight. Apply one visibility rule to enemy models, bars, minimap, targeting and order feedback. An elevated camera alone cannot reveal an opponent behind a hill. A teammate spotting that enemy can share information, but each shooter still needs its own clear shot. Do not expose hidden enemies through previews or rejection messages. This is a future competitive requirement. Today's sandbox does not enforce it.

## Design references

- [Full Spectrum Warrior, movement cursor](https://manuals.thqnordic.com/FullSpectrumWarrior/FSW_PC_Mnl_EN_online.pdf#page=17) informed formation previews. [Arma 3, commanding](https://community.bistudio.com/wiki/Arma_3_Field_Manual_-_Commanding) informed selection and point orders.
- [Dragon Age: Inquisition, tactical combat](https://eaassets-a.akamaihd.net/eahelp/manuals/dragon-age-inquisition-manuals_Microsoft%20Xbox%20360_en.pdf#page=10) inspired the second view. Our competitive design keeps time running.
- [Ghost Recon Breakpoint developer interview](https://news.ubisoft.com/en-us/article/4SyaGiGbgskidYNiaxKGx4/ghost-recon-breakpoint-its-the-best-time-to-jump-back-in) and [Conqueror's Blade controls](https://store.steampowered.com/news/posts/?appgroupname=Conqueror%27s+Blade&appids=905370&enddate=1564164617) informed the short command list.
- [Bannerlord order interface](https://www.taleworlds.com/en/News/422) informed the controller wheel. Microsoft's [input](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/107) and [motion](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117) guidelines informed accessibility options.
