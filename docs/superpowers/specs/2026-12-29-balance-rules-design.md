# Balance rules design

Status: approved by the owner on 2026-12-29. Built the same day ([current state](../../current-state.md)). Plan: [balance rules](../plans/2026-12-29-balance-rules.md).

## Goal

Balance units and Armies by editing numbers in Project Settings > Army Rules, without recompiling. Give units different rates of fire. Give any Army, Role or Unit type special rules by adding a row to a list, not by writing a new system.

A new *kind* of effect still needs code. It is added to the same list.

## 1. Distances and speed

| Rating | Range | Sight | Speed |
| --- | --- | --- | --- |
| 1 | 5 m | 6 m | 2 m/s |
| 2 | 10 m | 12 m | 4 m/s |
| 3 | 15 m | 18 m | 6 m/s |
| 4 | 20 m | 24 m | 10 m/s |
| 5 | 25 m | 30 m | 12.5 m/s |

- Range and Sight stay a number of metres per point.
- Speed becomes a table with one editable value per rating.
- Melee contact stays at 1.5 m.
- Marksmen shoot 25 m and see 12 m, so they rely on allies to spot. This is intended for now.

## 2. Rate of fire

A new stat, 1 to 5, used for both melee and shooting. Damage per blow does not change with it, so a faster unit is stronger. An editable table gives the seconds between blows:

| Rating | Seconds between blows | Damage over time |
| --- | --- | --- |
| 1 | 1.5 | 67% |
| 2 | 1.25 | 80% |
| 3 | 1.0 | 100% |
| 4 | 0.85 | 118% |
| 5 | 0.7 | 143% |

Starting ratings:

| Rating | Units |
| --- | --- |
| 2 | Guards, Marksmen, Brute, Dwarf Commander |
| 3 | Warriors, Archers, Pathfinders, Riders, Orc Commander |
| 4 | Berserkers, Elf Commander |

Elite Unit types start with the rating of their basic type.

How it plays:

- Each Group has its own timer, replacing the one clock all Groups share. The table replaces `SecondsPerBlow`.
- A Group whose timer is ready strikes as soon as it has a target, then waits its full time. Walking away, changing target or losing the target does not reset the wait.
- Time between blows is counted in steps of 0.05 s, so the result does not depend on frame rate. A time changed by a special rule is rounded to the nearest step, and is at least one step.
- Blows due in the same step land together, so two equal Groups that meet still fall together. There is no luck.
- After a long frame a Group strikes at most once, as today.
- Attack animations are hurried to fit the Group's own time between blows.

## 3. Special rules

One editable list. Each row has:

| Part | Choices |
| --- | --- |
| Who | An Army, a Role and a Unit type id, each of which may be "any". All that are set must match. |
| Against | An enemy Role, or any. Damage effects only. |
| When | Any attack, melee or shooting. Damage effects only. |
| Effect | See below. |
| Amount | A whole number, in the effect's unit. |
| Nearby metres | 0: the rule affects the Group that has it. Above 0: it affects other friendly Groups within that distance instead. |

Effects in the first version:

| Effect | Unit |
| --- | --- |
| Damage dealt | percent |
| Damage taken | percent |
| Sight per point | centimetres |
| Range per point | centimetres |
| Speed | percent |
| Rate of fire | percent; +25% means 1.25 times as many blows |
| Ignores slow ground | no amount |

### Starting rules

| Who | Against | When | Effect | Amount |
| --- | --- | --- | --- | --- |
| Guards | Riders | any | Damage dealt | +15% |
| Riders | Guards | any | Damage dealt | -15% |
| Warriors | Guards | any | Damage dealt | +15% |
| Guards | Warriors | any | Damage dealt | -15% |
| Brute | Guards | any | Damage dealt | +15% |
| Guards | Brute | any | Damage dealt | -15% |
| Archers | Warriors | shooting | Damage dealt | +15% |
| Archers | Brute | shooting | Damage dealt | +15% |
| Archers | any | melee | Damage taken | +15% |
| Brute | - | - | Ignores slow ground | - |
| Elves | - | - | Sight per point | +30 cm |

- Commanders have no special rule and no matchup. Riders are not strong against Archers beyond the melee weakness every attacker uses.
- Archers have no advantage in melee, so Warriors and Brutes that reach them get the full 15%.
- Archers take normal damage from shots.
- Elves are not playable yet. Their rule is stored and tested, but not seen in a match.
- No nearby rule is switched on.

### How rules combine

- Amounts of the same effect add together. Two rules of +15% damage dealt give +30%.
- The total for damage dealt and the total for damage taken each multiply with the existing Defense, side, rear, height and tree effects.
- A percent total stays between -90% and +200%. The list holds at most 64 rules.
- Damage keeps using whole numbers and rounds once, half up, with a minimum of 1.

### Nearby rules

- Distance is measured flat between the edges of the nearest two figures, like Range.
- The rule helps other friendly Groups, not its owner. To help the owner too, add a second row with 0 metres.
- It stops when its owner dies or moves too far away.
- Two owners of the same row help a Group once. Different rows add together.
- It works through trees and walls.
- The host works out who is helped. Whatever a guest needs to move its own figures smoothly is sent to it, as the Group speed cap is today.

### Slow ground

- Slow ground is brush, rubble and forest. Water is not included and still halves speed for everyone.
- Ground that is both water and slow counts as water.
- A Group that ignores slow ground also plans its path without avoiding it, and its order preview does not mark it as a penalty.

## 4. Where it goes

| Part | Area |
| --- | --- |
| The stat, tables, rule list, validation, and one function that totals an effect for a unit | `Army` |
| A path cost that ignores slow ground but not water | `Map` |
| Speed with rules applied | `Movement` |
| Which friendly Groups are helped by nearby rules (a component of its own), timers per Group, damage, forecast | `Combat` |
| Sight distances with rules applied | `Sight` |
| Rules check when joining | `Match` and `Player` |
| Rate of fire in the builder, forecast | `UI` |

Every user of a stat asks the same function in `Army` for the total. No other code tests for a particular Role or Army to apply a bonus.

## 5. What the player sees

- The team builder shows Rate of fire with the other stats.
- The fight forecast compares time instead of number of blows. It assumes both sides are ready to strike, and includes special rules and nearby rules active now.
- The sandbox range circles and the builder show Range and Sight with the unit's own rules applied.

## 6. Bad values and two players

Editing the settings logs a warning for:

- a table without exactly five values, or with a value of 0 or less;
- a Rate of fire outside 1 to 5;
- a rule whose Unit type id does not exist;
- a rule with Against or When set on an effect that does not use them;
- an amount or distance outside its allowed limits.

The limits are chosen so that damage cannot overflow, which a test checks at the extremes.

When a guest joins, the two machines compare a fingerprint of the Army Rules and the slow ground factor. If they differ, the match does not start and both players are told the rules are different.

## 7. Changing numbers later

- Edit > Project Settings > Game > Army Rules. Changes apply from the next match.
- They are saved as text in `Config/DefaultGame.ini`. Once saved, those values win over the defaults in code.
- A packaged game uses the values it was packaged with.

## 8. Testing

Automated:

- each table and starting rule, and rules matching by Army, Role and Unit type;
- rules adding together, the -90% floor and the extremes;
- different rates of fire, blows landing together, and the same result at different frame rates;
- the forecast agreeing with a real fight at different rates;
- nearby rules starting, stopping, not counting twice and not helping their owner;
- a Brute crossing brush at full speed, slowed by water, and taking the path through brush;
- a guest with different rules being refused with a message.

By hand, in the unit sandbox: each matchup, a fast and a slow unit, Archers when reached, and a Brute in brush and water.

## 9. Documents to update when built

`docs/game-rules.md`, `docs/game-design.md`, `docs/architecture.md`, `docs/code-map.md`, `docs/decisions.md` and `docs/current-state.md`.

## Not included

- Healing, morale or any other effect not in the list.
- Showing a unit's special rules as text in the builder.
- Changing costs or the other stats. That follows from play tests.
- Making Elves playable.
