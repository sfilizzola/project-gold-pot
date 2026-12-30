# Order flag and command line: design

Status: **design settled with the owner in a question-by-question review, written spec awaiting the owner's review (2026-12-30)**. Nothing here is built. Lines marked *(call)* were filled in by the agent and not confirmed by the owner. Uses the glossary terms in `CONTEXT.md`.

## Intent

The owner finds the lines that appear after an order strange to look at, and wants a flag as the reference for where an order goes (as in Mount & Blade II: Bannerlord). An **Order flag** is carried by the aim while placing and marks the spot afterwards. The **Command line** becomes a soft band painted on the ground that fades after 3 seconds.

The visual feedback of an order changes. The keys and buttons that place it do not.

## The flow

1. Select one or more Groups. With none, the order goes to the Controlled group. Nothing new appears at the crosshair yet.
2. Press `T` (Move), `E` (Attack-move) or `V` (Scout). A flag for each Group appears under the crosshair and follows the aim.
3. Press the same key again or left click to plant it; hold and turn to set the facing. Right click is the same in one press: the flag shows while held and is planted on release.
4. The Command line from each Group to its flag shows for 3 s, then fades.
5. The flag marks the spot for as long as the Group keeps the order, and shows whenever the Group is away from it.

## Owner's decisions

| Topic | Decision |
| --- | --- |
| Line look | A soft painted band lying on the ground, not a screen line |
| Line duration | Fades after 3 seconds; then gone until the next order. Selecting the Group or the tactical view does not bring it back |
| Line rendering | A mesh strip on the terrain |
| Before the match | Lines show when an order is given, and again for 3 seconds when the match begins |
| Flag | In the Group's colour with its number, at the spot of its order |
| While aiming | The flag shows with the figure circles, facing arrow and warnings; the preview's thin path and `OK` label go |
| Selecting alone | Shows no preview, neither flag nor circles |
| After arriving | No flag while the Group stands at its spot; it comes back whenever the Group is away from it, so the player knows which order it keeps |
| Which spots | Only spots the player chose with the crosshair or cursor |
| Attack on an enemy | Keeps today's small marker above the enemy, no flag |
| Flag behind scenery | Shows through faintly |

## Approaches considered

For the line:

- **A mesh strip on the ground (chosen).** Scenery and figures hide it, perspective narrows it, and corners and fades are exact. Needs one material.
- **Decals.** Hug the ground, but also paint rocks and figures, and show seams at bends.
- **Restyle the screen lines.** Least work, but they still show through trees and hills.

For the flag behind trees and hills:

- **Shows through, faintly (chosen).** The player never loses track of a destination.
- **Hidden like anything else.** Most natural, but easy to lose in a forest.
- **Flag plus today's floating plate.** Always clear, but shows the number twice.

## Behaviour

### Order preview

- Selecting Groups alone shows none. It appears once an order is waiting to be placed, or while the right button or the pad's order button is held.
- One flag for each Group, with the figure circles, facing arrow and blocked, moved and slow-ground warnings. The thin path and the `OK` label are gone.

### Command line

- One for each of the player's own Groups that has a route: the same routes as today, from where the Group is now, round obstacles, to its destination. A moving enemy target is followed.
- About 60 cm wide, in the Group's colour, with soft edges and rounded corners. It fades in over the first 2 m from the figures. No dark outline. These numbers are starting values to tune in play.
- Fully visible for 3 s, then fades out over 0.5 s *(call)*.
- Every order the player gives a Group starts its 3 s again, even the same order repeated. Changes the game makes by itself (a Move ending in Defend, an Attack-move ending in Attack, walking back to a post) do not.
- A new order replaces the old line.
- It goes at once when there is no route any more: arrived, Group lost, Stop, Follow, Charge, or holding fire on an attack on one enemy.
- Terrain, trees, rocks and figures cover it. In the tactical view tree crowns hide parts of it.

### Order flag

- Planted in the middle of the Group's formation, so that one Group's flag is under the crosshair; the line runs to it. Several Groups get one each.
- A cloth pennant in the Group's colour with its number, `C` for the Commander *(call)*. Readable from far away, turned to face the camera *(call)*. Parts covered by terrain, trees, rocks or figures show through faintly.
- Only spots the player chose get one (`Move`, `Attack-move`, `Scout`, and the `Defend` or `Attack` they end in). A spot the game set itself does not: where a Group stood on Stop, where it started the match, or where it ended up after attacking an enemy.
- Hidden while the Group stands at its spot. Shown whenever it is away from it while keeping the order: on the way, chasing an enemy, walking back. "At its spot" means stopped within about 2 m of it *(call)*.
- Goes for good when the Group is lost or gets another order. A new order to a place moves the flag there.
- Replaces today's floating destination plate (`WBP_Marker`) for ground destinations.
- An attack on one enemy keeps today's plate above that enemy.

### Shared rules and unchanged feedback

- Both work the same in the action view and the tactical view, and for both players of a network match. Each player sees only their own.
- Unchanged: the plate above an attacked enemy (and a follower's `Helping` target), scout sightings, off-screen arrows, minimap routes and destination markers, the follow line of selected Groups, and the dashed forecast line.

## Where it goes

| File | Change |
| --- | --- |
| `UI/SkirmishRouteRibbon` (new) | Builds each ground strip from the routes in `FSkirmishHudState` and times its fade |
| `UI/SkirmishOrderFlag` (new) | One flag per Group, facing the camera and faint behind scenery |
| `UI/SkirmishHUD` | Owns and feeds lines and flags; `DrawRoutes` is removed; `DrawPlacement` loses the thin path and the `OK` label |
| `UI/SkirmishHudWidgets` | `RefreshPlaces` draws the plate only for an attack on one enemy, sightings and `Helping` |
| `Player/SkirmishOrderInputComponent` | No preview from selection alone; says which Groups were just ordered |
| `Orders/`, `Match/` | Keep track of the spot the player chose through the changes of order, also for a guest. Today's "somebody gave this order" flag is not enough, as Stop sets it too |
| `scripts/create_order_materials.py` (new) | Unlit see-through materials for the line (depth tested) and flag (full in front, faint behind scenery) |

The plan settles how the HUD hears of a new order. Without its material an element is not drawn and a warning is logged. On the flat arena both sit on the floor.

## Order of work

Build after `feature/order-menu` is merged into `dev` *(call)*: both change the order input component, and `T` for Move comes from that branch.

## Checks

Automated:

- Preview: none from selection alone; flags and circles once an order is waiting or the button is held.
- Line: full for 3 s and gone after 3.5 s; a repeated order starts it again; an automatic change of order does not; goes at once on arrival and on Stop; shows again when the match begins; vertices follow ground height and route corners.
- Flag: at the Group's chosen spot with its colour and number; stays after the line fades; moves on a new order; hides on arrival; returns when the Group chases or walks back; gone on Stop, Follow, Charge or loss of the Group; none for a spot the game set or an attack on one enemy.
- Update HUD tests that check for a ground destination plate.

Then `scripts/ue build`, `scripts/ue test --changed` and the `-DisableAdaptiveUnity` build.

**By the owner:** a match from the main menu, to judge line width, flag size, readability at distance, colour, timing and show-through behind trees and hills in both views.

## Documents to update when built

`docs/architecture.md`, `docs/code-map.md`, `docs/decisions.md`, `docs/current-state.md`.
