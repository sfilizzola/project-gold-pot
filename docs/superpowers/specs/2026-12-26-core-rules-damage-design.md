# Core rules, step 2: squad health and damage

Status: **approved by the owner** (2026-12-26). "Squad" here is a Group ([glossary](../../../CONTEXT.md)).

## Intent

Work out a fight from the new rules ([game rules](../../game-rules.md), sections 7 and 10) so that the same fight always ends the same way. Tested code only: the game does not use it until step 5.

## Decided by the owner

- One health bar per Group. Every Group fights at full strength until it dies; figures are looks only.
- A Group strikes with a regular blow once a second. Blows due together land together, so two Groups can destroy each other. A Unit type may get its own rate later.
- Each point of Defense cuts damage by 10%.
- Higher ground: 25% more damage. From the side: 25% more. From behind: 30% more.
- Trees cut ranged damage by 25%. Big walls and rocks block shots.
- Two equal basic Warrior Groups on open ground last about 30 seconds.
- No luck.

## Approaches

- **Regular blows (chosen).** Easy to follow and test; a blow can later match a swing or a volley.
- Steady drain: smoother bars, but swings and arrows would have no link to damage.
- Health and attacks per figure, as the game does today: conflicts with one health bar and cosmetic figures.

- A Group that has been reached fights with Melee, even if its Ranged is higher.
- A Group stays on the first enemy it engaged.
- No friendly fire for now.
- Every attack has one target Group; nothing hits several at once for now.
- The side and rear bonuses apply to shots too.

## Calls made by the agent, for the owner to check

- **Real numbers:** health is Health × 280 and a blow is Melee or Ranged × 10, before modifiers. Equal basic Warriors: 840 health, 28 a blow, 30 blows.
- **Which attack:** out of contact a Group shoots, if it has Ranged and the target is within Range. So Archers who are reached fight badly.
- **Side and behind:** measured from where the struck Group faces. Front is within 45° of it, behind is beyond 135°, side is between.
- **Stacking:** bonuses and cuts multiply, then the blow is rounded to a whole number.

## What is built

- `ArmyCombat.h/.cpp`: pure functions for a Group's full health, the side a blow comes from, the damage of one blow, and resolving all the blows of one moment together.
- Combat numbers in `FArmyRules`, editable under Project Settings > Game > Army Rules, and checked by `Validate`.
- `FArmyRules::Weakens` and its test are removed.
- Automation tests, including the 30-blow Warrior fight and two Groups dying together.

The caller says whether a Group is in contact, in range, higher, in trees or behind a wall. Measuring that on the map belongs to steps 3 to 5.

## Known

With today's starting stats, two basic Guards (200 points) beat one Brute (200 points), and one basic Guards beats one basic Warriors. The role table says Guards should be weak to the Brute. This is balancing work on the stats, not part of this step.

## Not in this step

Movement, sight and concealment, morale, healing, area damage, per-Unit-type attack rates, and any change to the running game.
