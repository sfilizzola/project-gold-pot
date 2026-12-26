# Core rules, step 4: the match

Status: **approved by the owner** (2026-12-26). "Squad" here is a Group ([glossary](../../../CONTEXT.md)).

## Intent

Decide how a match starts and ends under the new rules ([game rules](../../game-rules.md), sections 4, 5 and 9). Tested code only: the game does not use it until step 5.

## Decided by the owner

- Before the match, each player arranges their Groups inside their own start area, setting each one's spot, facing and first Order.
- A standoff simply continues, and a player may give up at any time; the other side wins.
- While arranging, a player is told only the enemy's Army: not the Commander or the Team.
- A side wins by destroying the whole enemy Team. There is no time limit.
- If both sides lose their last Group at the same moment, it is a draw.
- If nobody has hit anybody for 2 minutes, both sides see every enemy Group until the next hit.

## Approach

Pure functions, fed by the caller, as in steps 1 to 3. Building the arranging screen now was rejected: it needs the new Groups on a map, which is step 5.

## Calls made by the agent, for the owner to check

- **Start area:** the one each map already has at both ends, 20 m deep by 40 m wide.
- **Arranging:** a Group left without a chosen first Order follows the Commander, as today. Groups may not overlap or reach outside the area. There is no time limit, and the Team starts already laid out, so a player may begin at once.
- **The quiet clock** starts when the match starts. Any blow that lands, on either side, resets it.
- **Army and Commander:** each Army has one Commander today, so knowing the Army also tells you which Commander it is. Showing only the Army matters once there are more.

## What is built

- `ArmyMatch.h/.cpp`: whether a Group's spot fits the start area, the outcome from the Groups left on each side, and the quiet clock.
- The 2 minutes in `FArmyRules`, editable under Project Settings > Game > Army Rules, and checked by `Validate`.
- Automation tests.

The caller says where the area is, how big each Group's footprint is, how many Groups are left and whether anything was hit. During a reveal it treats every enemy as spotted, so step 3's record needs no change.

## Not in this step

The arranging screen and its first Orders, giving up, the win and loss screens, and the computer arranging its own Team (step 6). No change to the running game.
