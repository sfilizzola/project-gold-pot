# Core rules, step 3: sight and concealment

Status: **waiting for the owner's approval** (2026-12-26). "Squad" here is a Group ([glossary](../../../CONTEXT.md)).

## Intent

Decide which enemy Groups a Team can see, under the new rules ([game rules](../../game-rules.md), section 9). Tested code only: the game does not use it until step 5.

## Decided by the owner

- Unseen enemies are hidden. A Team's sight is shared: a Group may shoot what an ally sees, if it is in Range and nothing solid is in the way.
- Sight sets how far a Group spots, 10 m a point. Range sets how far it shoots, 5 m a point.
- A Group sees all around.
- A Group among trees is spotted from 66% less distance.
- Walls, rocks and hills in the way hide a Group completely.
- A Group on higher ground spots an enemy below from 25% farther.
- A concealed Group is revealed while it attacks, and hides again 3 seconds after.
- A marker stays where an enemy was last seen, for 5 seconds.

## Approach

Pure functions and a small record of what a Team knows, fed by the caller, as in steps 1 and 2. Measuring distances and lines of sight on the map now was rejected: it needs real Groups on a map, which is step 5.

## Calls made by the agent, for the owner to check

- **An attacker is seen at any distance** by the whole enemy Team, while it attacks and for 3 seconds after. This follows "revealed while firing": a Brute shot by Marksmen from 25 m sees them, although its own Sight is 10 m.
- **Trees count where the target stands.** Trees merely between two Groups do not hide anything.
- **Touching means seen:** a Group in close combat is always visible.
- **Stacking:** trees and height multiply. A 40 m spotter looking downhill at a Group in trees sees it from 17 m.
- **Height and weapons:** higher ground does not lengthen Range.

## What is built

- `ArmySight.h/.cpp`: how far a Group shoots, how far it spots a given target, and whether it spots it.
- What one Team knows about one enemy Group over time: visible, revealed by attacking, or a last-seen marker.
- The distances, percentages and times in `FArmyRules`, editable under Project Settings > Game > Army Rules, and checked by `Validate`.
- Automation tests.

The caller says how far apart two Groups are, whether something solid is between them, whether the target is among trees and whether the observer is higher.

## Not in this step

Reading the map, hiding units or markers on screen, scouting orders, and stopping a last hidden Group from stalling a match (step 4). No change to the running game.
