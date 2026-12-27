# Core rules, step 5d: arranging the Team before a match

Status: **draft, waiting for the owner's approval.** "Squad" in conversation is a Group ([glossary](../../../CONTEXT.md)).

## Intent

Before a match, the player lays out their Team and gives each Group its first Order, so a match starts with a plan
([game rules](../../game-rules.md)). This is the last part of step 5; the computer opponent is step 6.

## Decided by the owner

- Each player arranges their Groups inside their own start area, setting each one's spot, facing and first Order.
- A Group left without a chosen Order follows the Commander. Groups may not overlap or reach outside the area.
- There is no time limit. The Team starts already laid out, so the player may begin at once.
- While arranging, the player is told only the enemy's Army.
- Arranging is done from a top-down view, dragging Groups to move and face them.

## Approaches

- **Top-down view over the start area (chosen).** Shows the whole area with its trees and hills, and reuses the order
  controls of a match.
- Walking the Commander around and placing Groups: slow with up to 8 Groups, and the layout is hard to judge.
- A flat plan screen with tokens: a new screen, on which trees and height are hard to read.

## The agent's calls, for the owner to check

- **When:** START MATCH in the builder, and Rematch, open the arranging view. A second START begins the match.
  `-SandboxTeam=` still skips straight into the match, for tests and screenshots.
- **Nothing runs** while arranging: no movement, fighting, sight or quiet clock. The enemy is not shown.
- **Camera:** straight above the start area, the whole area in view. The wheel zooms and WASD pans over the whole map,
  to aim an Order at a far place.
- **Move:** drag a Group with the left button. Dropped outside the area or onto another Group, it goes back where it was
  and a notice says why. A Group is as big as its formation; the check is by circles (`ArmyCheckSpot`), and the starting
  layout must pass it.
- **Face:** drag from a Group with the right button.
- **Orders:** click a Group or press its number (Shift adds, 0 all), then the keys of a match: right click to Move (on
  one of your Groups: follow it), E attack-move, C Defend with drag to face, V Scout, F follow the Commander. The
  destination may be anywhere on the map. Each Order is drawn with its plate and route, as in a match. No enemy is
  visible, so none can be targeted. Hold fire (H) can be set.
- **The Commander** can be moved and faced like any Group. It takes no Order: the player leads it.
- **Start:** a START button or Enter. Orders take effect then. Esc goes back to the builder, keeping the Team.
- **Rematch** keeps the layout and facings on the new map; Orders return to Follow.
- **Gamepad:** no arranging with a pad for now. A pad player sees the view and presses START with the layout as it is.
- **The enemy** keeps today's packed layout until the computer opponent arranges its own.

## Not in this step

The computer arranging its Team, saved layouts, deploying anywhere but the start area, and gamepad arranging.

## Testing

Automation tests drive the arranging state through the controller: moving and turning a Group, refused drops, Orders
held until START and carried out after it, nothing running meanwhile, back to the builder, and Rematch keeping the
layout. One screenshot of the arranging view is looked at.
