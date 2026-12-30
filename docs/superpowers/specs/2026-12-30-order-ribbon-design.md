# Order route ribbon: design

Status: **design approved in conversation, written spec awaiting the owner's review (2026-12-30)**. Nothing here is built. Lines marked *(call)* were filled in by the agent and not confirmed by the owner.

## Intent

The owner finds the lines that appear after an order strange to look at. The route becomes a band painted on the ground that shows where a Group is going and then gets out of the way.

Only the look of that route changes. Placing an order and the Order preview stay as they are.

## Owner's decisions

| Topic | Decision |
| --- | --- |
| Look | A soft painted ribbon lying on the ground, not a screen line |
| Duration | It fades after 3 seconds |
| After the fade | Gone until the next order. Selecting the Group or the tactical view does not bring it back |
| How it is drawn | A mesh strip on the terrain |

## Approaches considered

- **A mesh strip on the ground (chosen).** Scenery and figures hide it, perspective narrows it, and corners and fades are exact. Needs one material.
- **Decals.** Hug the ground, but also paint rocks and figures, and show seams at bends.
- **Restyle the screen lines.** Least work, but they still show through trees and hills.

## Behaviour

- One ribbon for each of the player's own Groups that has a route: the same routes as today, from where the Group is now, round obstacles, to its destination. A moving enemy target is followed.
- About 60 cm wide, in the Group's colour, with soft edges and rounded corners. It fades in over the first 2 m from the figures. No dark outline. These numbers are starting values to tune in play.
- Fully visible for 3 s, then fades out over 0.5 s *(call)*.
- Every order the player gives a Group starts its 3 s again, even the same order repeated. Changes the game makes by itself (a Move ending in Defend, an Attack-move ending in Attack, walking back to a post) do not.
- A new order replaces the old ribbon.
- It goes at once when there is no route any more: arrived, Group lost, Stop, Follow, Charge, or holding fire on an attack on one enemy.
- Orders given while arranging show for 3 s, and show once more for 3 s when the match begins, as that is when the Groups set off *(call)*.
- The same in the action view and the tactical view, and for both players of a network match. Each sees only their own.
- Terrain, trees, rocks and figures cover it. In the tactical view tree crowns hide parts of it.

Unchanged: the destination plate, the minimap routes, the Order preview and its own thin path, the follow line of selected Groups, and the dashed forecast line.

## Where it goes

| File | Change |
| --- | --- |
| `UI/SkirmishRouteRibbon` (new) | Builds each ribbon from the routes in `FSkirmishHudState` and times its fade |
| `UI/SkirmishHUD` | Owns and feeds the ribbon; `DrawRoutes` is removed |
| `Player/SkirmishOrderInputComponent` | Says which Groups were just ordered. The plan settles how the HUD hears it |
| `scripts/create_route_material.py` (new) | Makes the see-through, unlit material, depth tested |

Without the material the ribbon is not drawn and a warning is logged. On the flat arena it lies on the floor.

## Order of work

Build after `feature/order-menu` is merged into `dev` *(call)*: both change the order input component.

## Checks

Automated: a ribbon is full for 3 s and gone after 3.5 s; a repeated order starts it again; an automatic change of order does not; it goes at once on arrival and on Stop; its vertices follow the ground height and the route corners.

Then `scripts/ue build`, `scripts/ue test --changed` and the `-DisableAdaptiveUnity` build.

**By the owner:** a match from the main menu, to judge width, colour and timing in both views and on hilly ground.

## Documents to update when built

`docs/architecture.md`, `docs/code-map.md`, `docs/decisions.md`, `docs/current-state.md`.
