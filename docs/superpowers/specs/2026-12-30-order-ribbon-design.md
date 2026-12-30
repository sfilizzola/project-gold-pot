# Order route ribbon and destination flag: design

Status: **design approved in conversation, written spec awaiting the owner's review (2026-12-30)**. Nothing here is built. Lines marked *(call)* were filled in by the agent and not confirmed by the owner.

## Intent

The owner finds the lines that appear after an order strange to look at, and wants a planted flag at the destination as a lasting reference (as in Mount & Blade II: Bannerlord). The route becomes a soft band painted on the ground that fades away after 3 seconds, while the flag marks where the Group is headed until it gets there.

The visual feedback of an order changes: the Order preview while placing it, and what stays after. The keys and buttons that place it do not. The ribbon is the **Command line** of `CONTEXT.md` and the flag its **Order flag**.

## Owner's decisions

| Topic | Decision |
| --- | --- |
| Route look | A soft painted ribbon lying on the ground, not a screen line |
| Route duration | Fades after 3 seconds |
| After the fade | Route is gone until the next order. Selecting the Group or the tactical view does not bring it back |
| Route rendering | A mesh strip on the terrain |
| Destination reference | A planted flag at the destination in the Group's colour with its number, staying until the Group arrives |
| Flag behind scenery | Shows through scenery faintly |
| While aiming | The flag shows with the figure circles, facing arrow and warnings; the preview's thin path and `OK` label go |

## Approaches considered

For the route:

- **A mesh strip on the ground (chosen).** Scenery and figures hide it, perspective narrows it, and corners and fades are exact. Needs one material.
- **Decals.** Hug the ground, but also paint rocks and figures, and show seams at bends.
- **Restyle the screen lines.** Least work, but they still show through trees and hills.

For flag visibility behind trees and hills:

- **Shows through, faintly (chosen).** A real flag in the world whose covered parts stay visible as a paler flag, so the player never loses track of a Group's destination in woods or behind hills.
- **Hidden like anything else.** Most natural, but easy to lose sight of in a forest.
- **Flag plus today's floating plate.** Always clear, but shows the number twice.

## Behaviour

### Route ribbon

- One ribbon for each of the player's own Groups that has a route: the same routes as today, from where the Group is now, round obstacles, to its destination. A moving enemy target is followed.
- About 60 cm wide, in the Group's colour, with soft edges and rounded corners. It fades in over the first 2 m from the figures. No dark outline. These numbers are starting values to tune in play.
- Fully visible for 3 s, then fades out over 0.5 s *(call)*.
- Every order the player gives a Group starts its 3 s again, even the same order repeated. Changes the game makes by itself (a Move ending in Defend, an Attack-move ending in Attack, walking back to a post) do not.
- A new order replaces the old ribbon.
- It goes at once when there is no route any more: arrived, Group lost, Stop, Follow, Charge, or holding fire on an attack on one enemy.
- Orders given while arranging show for 3 s, and show once more for 3 s when the match begins, as that is when the Groups set off *(call)*.
- Terrain, trees, rocks and figures cover it. In the tactical view tree crowns hide parts of it.

### Destination flag

- One flag planted on the ground for each of the player's own Groups that has a ground destination (`Move`, `Attack-move`, `Scout`, and `Defend`/`Attack` while walking to a post or while arranging). Several Groups ordered together get one flag each, at their own spots.
- While an order is being aimed or dragged, the flag stands in the Order preview, one for each Group.
- Pole planted in the middle of the Group's formation, so that one Group's flag is under the crosshair; the ribbon runs to it. With a cloth pennant in the Group's colour and its number (`C` for the Commander, matching cards and overheads) *(call)*.
- Stays planted until the Group arrives, is lost, or its order is replaced or cancelled (Stop, Follow, Charge). A new order moves the flag to the new destination.
- Always readable from far away, and turned so the cloth and number face the camera *(call)*.
- Drawn in the world; parts covered by terrain, trees, rocks or figures show through faintly.
- Replaces today's floating destination plate (`WBP_Marker`) for ground destinations.
- An attack on an enemy (`AttackTarget`) keeps today's plate above that enemy, as a planted flag cannot follow a moving target *(call)*.

### Shared rules and unchanged feedback

- Both ribbon and flag work the same in the action view and the tactical view, and for both players of a network match. Each player sees only their own.
- Unchanged: the plate above an attacked enemy (and a follower's `Helping` target), scout sightings, off-screen arrows, minimap routes and destination markers, the preview's figure circles, facing arrow and warnings, the follow line of selected Groups, and the dashed forecast line.

## Where it goes

| File | Change |
| --- | --- |
| `UI/SkirmishRouteRibbon` (new) | Builds each ground ribbon from the routes in `FSkirmishHudState` and times its fade |
| `UI/SkirmishOrderFlag` (new) | Plants and updates one destination flag per Group with a ground destination, facing the camera and showing faintly behind scenery |
| `UI/SkirmishHUD` | Owns and feeds the ribbon and flags; `DrawRoutes` is removed; `DrawPlacement` loses the thin path and the `OK` label |
| `UI/SkirmishHudWidgets` | `RefreshPlaces` draws the `WBP_Marker` plate only for `AttackTarget` (plus sightings and `Helping`), leaving ground destinations to the flag |
| `Player/SkirmishOrderInputComponent` | Says which Groups were just ordered. The plan settles how the HUD hears it |
| `scripts/create_order_materials.py` (new) | Makes the unlit translucent materials for the ribbon (depth tested) and flag (full in front, faint when behind scenery) |

Without its material an element is not drawn and a warning is logged. On the flat arena both sit on the floor.

## Order of work

Build after `feature/order-menu` is merged into `dev` *(call)*: both change the order input component.

## Checks

Automated:

- Ribbon: full for 3 s and gone after 3.5 s; a repeated order starts it again; an automatic change of order does not; goes at once on arrival and on Stop; vertices follow ground height and route corners.
- Flag: appears at the Group's ground destination with its colour and number (`C` for Commander); stays after the ribbon fades; moves on a new order; disappears on arrival, Stop, Follow, Charge or loss of the Group; does not appear for `AttackTarget` (which keeps its plate).
- Update any existing HUD test that checked for a ground destination plate.

Then `scripts/ue build`, `scripts/ue test --changed` and the `-DisableAdaptiveUnity` build.

**By the owner:** a match from the main menu, to judge ribbon width, flag size, readability at distance, colour, timing and show-through behind trees and hills in both views.

## Documents to update when built

`docs/architecture.md`, `docs/code-map.md`, `docs/decisions.md`, `docs/current-state.md`.
