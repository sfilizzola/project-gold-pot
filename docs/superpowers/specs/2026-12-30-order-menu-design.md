# Order menu in the direction of Bannerlord: design

Status: **design approved in conversation, written spec awaiting the owner's review (2026-12-30)**. Nothing here is built. It replaces the input parts of [Group engagement and orders to the Controlled group](2026-12-29-squad-engagement-and-orders-design.md) where they differ; its engagement rules stand. Uses the glossary terms in `CONTEXT.md`. Lines marked *(call)* were filled in by the agent and not confirmed by the owner.

## Intent

The owner found the fight commands confusing after the 2026-12-29 rework and asked to move toward Mount & Blade II: Bannerlord: choose who, then choose what from a menu on screen.

The player should always be able to read, without opening anything, who will get the next order, which orders there are and how to place one that is waiting.

## Owner's decisions

| Topic | Decision |
| --- | --- |
| Menu | One menu, one letter per order, no submenus |
| Where | The order bar is the menu, always visible in a match, with a title line saying who the order is for |
| Nothing selected | The order goes to the Controlled group, as now |
| After an order | The selection clears, as now. The code must be ready for a version that clears after some seconds |
| Placing | The letter, then the same letter again or left click |
| Orders | Seven: Move, Attack-move, Scout, Charge, Stop, Follow, Hold fire |
| Charge | A real charge, from enemy to enemy at any distance |
| Mouse | Right click stays the quick order. Left click only places a waiting order (and selects in the tactical view) |

## Approaches considered

- **A. The order bar becomes the menu (chosen).** Smallest change, nothing opens or closes in a fight.
- **B. A menu that opens on selection.** Closer to Bannerlord's look, but orders to the Controlled group need no selection, so that case would need another key.
- **C. A command mode that changes what keys mean.** Room for more orders, but the same key would do different things at different moments.

## Keys

| Key | Order | Kind |
| --- | --- | --- |
| `T` | Move | Placed |
| `E` | Attack-move; on a visible enemy, attack that Group | Placed |
| `V` | Scout | Placed |
| `C` | Charge | At once |
| `X` | Stop: Recipients defend where they stand; the Controlled group stops and is in hand | At once |
| `F` | Follow the Commander | At once |
| `H` | Hold fire on or off | At once |

Removed: placing Defend with `C` (Move ends in Defend at the same place, facing the same way), and pressing `E` or `C` twice for "where they stand".

Selecting Groups, taking control, `Tab`, `Q`, `Z`, `K` and the camera do not change.

## Giving an order

An order goes to the Recipients, or with none to the Controlled group. While arranging, Recipients are required, as now.

**At once** (`C`, `X`, `F`, `H`): given on the press. An order waiting to be placed is put away *(call)*.

**Placed** (`T`, `E`, `V`):

1. The first press makes the order wait and shows the Order preview. Releasing the key does nothing.
2. Pressing the same letter again, or left click, anchors the order under the crosshair (the cursor in the tactical view). Holding and turning or dragging sets the facing. Releasing gives the order.
3. Another placed letter switches the waiting order.
4. Right click or `Esc` puts it away and gives nothing.
5. A refused spot says why, and the order keeps waiting.

`T` and `V` aimed at a Character go to the ground where it stands. `E` does so for a friendly one *(call; as today's rule for placed orders)*.

What else puts a waiting order away stays as it is: losing the Recipients it was for, taking control of another Group, a gamepad order and the match menu. Changing Recipients with the number keys, and `Q`, keep it waiting.

**Hold fire is a toggle, not an order.** `H` keeps the Recipients selected.

**Clearing the selection.** Every successful order ends in one function on `USkirmishSelectionComponent`, which clears the Recipients at once. No order clears them itself. A later timed version changes that function only. No timer or setting is built now. Clearing for other reasons (`Esc`, a new match, a control change) stays separate.

## Mouse

| Button | Action view | Tactical view |
| --- | --- | --- |
| Left, order waiting | Places it | Places it |
| Left, nothing waiting | Nothing | Selects a friendly Group or draws a box; empty ground clears; an enemy does nothing |
| Right, order waiting | Puts it away | Puts it away |
| Right, nothing waiting | Quick order: ground moves, enemy attacks, friendly Group is followed; hold and turn for the facing | Same |

Marking an enemy for the Controlled group without sending it is gone. The code that serves only that (`PickEnemy`, the battle's `Pick` and preferred enemy, the guest's `Pick` request, and leaving a Group in hand on its picked enemy) is removed, unless planning finds another user. A Group left in hand then always defends where it is.

## Charge

A new value at the end of `EGroupOrder`, apart from `Attack`. `Attack` stays as the state an Attack-move or an attack on one enemy ends in: hold a spot, fight what is in its zone, return. If those ended in a charge, every Attack-move would become a hunt, and the computer opponent's march would change.

- The Group goes for the nearest enemy Group its Team can see, at any distance. It keeps that target until it is destroyed, Hidden or cannot be reached, then takes the next nearest. An enemy that reaches the Group in melee takes over as its target, so a charge can be intercepted.
- It has no post and does not walk back.
- A Group that prefers shooting stops once it can shoot; the others go in to melee. The whole Group acts on one target, as on the other orders.
- With no enemy seen it stands where it is, and sets off again when one is seen. It does not search for Hidden enemies. Ordering it while the Team sees no enemy shows `<who>: no enemy in sight`.
- An enemy it finds no way to is left alone for 10 s, as on the other orders.
- Giving it switches Hold fire off. Switching Hold fire on afterwards makes it stand *(call)*.
- It lasts until another order replaces it. A charging Group sent to Scout does not go back to charging on contact: it defends where it is.
- For the Controlled group, movement keys cancel it and put the Group in hand, as they do Move, Scout and Follow. Resuming it after 0.5 s, as Attack does, would run off with the player.
- Switching control away leaves it running. Switching into a charging Group keeps it until the player moves.
- The computer opponent does not use it.

## Screen

The bar shows the seven orders, in the order of the Keys table, each with its letter. A title line above it has three states:

| State | Title | Buttons |
| --- | --- | --- |
| Nothing selected | `ORDERS FOR: YOUR GROUP (<name>)` | Normal |
| Groups selected | `ORDERS FOR: <number and name>`; several are listed by number, all of them reads `ALL GROUPS` *(call)* | Brighter |
| Order waiting | `<ORDER> <who>:  <letter> or left click = place   hold = turn   right click = cancel` | The waiting one highlighted, the others dimmed |

- A button is lit when all the Groups concerned have that order. Attack-move lights `E`, and so do an attack on one enemy and `Attack`. Defend lights none, since no button gives it by name *(call)*.
- `F` is greyed when only the Commander would get it, and `X` when the Controlled group is in hand, as now.
- Cards say "Charge", with the attack icon *(call: no new art)*.
- With a gamepad in use, the title names who the order is for, and buttons show the pad's keys as today. Charge, Scout and Move by letter have none.
- The key guide, the Controls popup, the prompts and the arranging hint name the new keys.

Follow [the UI style guide](../../menu-style.md).

## Not in this work

- Gamepad changes, key remapping, timed selection.
- Formation shapes, Advance, Fall back, and handing Groups to the computer.
- Any change to damage, sight, range or the computer opponent.

## Where it goes

| Area / file | Change |
| --- | --- |
| `Orders/GroupOrders` | `Charge` at the end of the enum, its name |
| `Orders/GroupEngagement`, `Orders/GroupTargeting` | A zone without limit, measured from where the Group is, for Charge |
| `Orders/GroupCommandComponent` | Carry out Charge; movement keys cancel it |
| `Player/SkirmishOrderInputComponent` | Same letter places; Move waits like the others; Charge at once; double press and `PickEnemy` removed |
| `Player/SkirmishSelectionComponent` | The one function called after an order |
| `Game/SkirmishController` | Bind `T`, rebind `C`, and bind release for `T`, `E`, `V` |
| `Match/SkirmishRequests`, `Match/SkirmishSideView` | Accept and mirror Charge; the check on the highest order value moves with it |
| `UI/SkirmishHudState`, `SkirmishHudWidgets`, `SkirmishMenuWidgets`, `Player/SkirmishGamepadComponent` | Seven buttons, title line, three states, key texts |

`GroupCommandComponent.cpp` (728 lines) and `SkirmishOrderInputComponent.cpp` (720) are already over the 600-line guideline. Removing the double press and the pick helps the second. The plan should not add a refactor for its own sake.

## Checks

Automated:

- `T`, `E` and `V`: the first press waits and gives nothing; the same letter and left click each place it; holding the second press sets the facing; another letter switches; right click and `Esc` cancel; a refused spot keeps it waiting.
- `C`, `X`, `F` and `H` act on one press and put away a waiting order.
- Each order goes to the Recipients, or with none to the Controlled group. Every successful order clears the Recipients through the one function; a refused one does not.
- Left click on an enemy with nothing waiting does nothing in either view.
- Charge: goes for an enemy beyond its Sight that the Team sees; takes the next one when the first is destroyed; does not walk back; stands with none seen and sets off when one appears; a shooting Group stops in range; Hold fire is switched off; movement keys put the Group in hand.
- Attack-move still ends in `Attack` and returns to its spot; the computer opponent's tests pass unchanged.
- A guest can order Charge, and the host refuses an order value past the last.
- The title line and buttons in all three states.

Then the full `scripts/ue test`, the `-DisableAdaptiveUnity` build and a two-player run.

**By the owner:** one match from the main menu, giving each of the seven orders both to a selected Group and to the Controlled group. The 2026-12-29 rework had no manual play check, so this one is needed before the work counts as finished.

## Documents to update when built

`docs/game-design.md`, `docs/architecture.md`, `docs/code-map.md` if files are added, `docs/decisions.md`, `docs/current-state.md`, and `CONTEXT.md` for Charge.
