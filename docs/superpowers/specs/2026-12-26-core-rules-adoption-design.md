# Core rules, step 5 (a and b): new squads and new fighting in the game

Status: **approved by the owner** (2026-12-26). "Squad" here is a Group ([glossary](../../../CONTEXT.md)).

## Intent

Make the game play by the new rules for Teams and fighting ([game rules](../../game-rules.md)), so the owner can build a Team, fight a real enemy Team to a result and judge the rules by playing.

## Goals

- Build a Team from the new Unit types and take it into a match.
- Fight a second real Team with the rules of steps 1 to 4.
- A match ends in a win, a loss or a draw, or by giving up.

## Non-goals

- Hidden enemies, markers and the quiet-spell reveal (5c). Everything stays visible.
- Arranging the Team and first Orders before the match (5d).
- A computer opponent that moves and plans (step 6).
- New character models, mounts, healing, morale, area attacks.
- Balance. Numbers are first guesses in Project Settings.

## Approaches

- **New squads and new fighting together (owner's choice).** No temporary code; nothing to try until both work.
- New squads first with today's fighting translated in: playable sooner, with a translation thrown away afterwards.
- All of step 5 at once: too large to check.

## Decided by the owner

- The Dwarf Archers are the Berserkers, throwing axes: Health 3, Melee 3, Ranged 3, Range 2, Defense 1, Speed 3, Sight 4, 100 points.
- Speed: 1.5 m/s a point.
- Figures: Guards 4; Warriors, Archers, Berserkers 3; Riders 2; Brute and Commander 1. Each model shows at its own size.
- One health bar per Group; figures fall as it drops; full strength until death.
- The Controlled group fights by itself; the player moves it and picks its target.
- A Group must stand still to strike. It may walk away, showing its back.
- The enemy is a random Team of a random Army each match, standing its ground.
- All fighting rules already in the game rules: blows once a second, reached means Melee, stays on its first enemy, one target, no friendly fire, side and rear bonuses, height, trees, walls.
- A player may give up at any time.
- Ordered to attack, a Group whose Ranged is at least its Melee stops within Range and shoots; one with higher Melee walks in. On Defend, any Group with Range shoots what it can.
- An enemy that reaches a shooting Group takes its attention until it dies or leaves; then the Group goes back to the first.
- A clicked enemy is whom the Group strikes; while it is out of reach the Group strikes others. A Group the player leaves carries on attacking it. Groups following the Commander join whoever the Commander strikes.

## Calls made by the agent, for the owner to check

**Old things that go**
- The test-enemy blocks, their New game option and the old Small, Medium, Large and Commander types are removed, with their rules settings.

**Teams**
- The builder lists the chosen Army's Unit types, with a scrolling list. The Commander is shown but cannot be added or removed. Points show what is left for squads.
- Start needs only a valid Team; a lone Commander is allowed.
- The random enemy buys random Unit types until it can afford no more or has no slot.
- `-SandboxTeam=Elves:Guards,Marksmen` sets your Team and `-SandboxEnemyTeam=` the enemy's.

**Looks**
- Dwarf Berserkers use the Berserker model; everything else stays the stickman, tinted by slot, with the enemy also marked red as enemies are today.
- The stickman Brute is drawn 1.5 times as large until it has a model.
- Figures fall from the back of the formation; the figure the Group is led by, or the one you control, falls last.
- Arrows and thrown axes are pictures only. Damage comes from the blow.

**Measuring the map**
- Contact: the nearest figures of two Groups are within 1.5 m of each other, edge to edge.
- Range and distance are measured between the nearest figures.
- Blocked: boulders, ruins, fences (up to their height) and hills between them.
- Trees: a pine on the line between them, or within 2 m of the target. Pines no longer stop shots; they still block walking.
- Higher: the attacker stands at least 1.5 m above the target.
- Side and rear: from the way the struck Group faces. A Group turns to its first enemy.

**Orders**
- Orders keep their meaning. A Group ordered to attack walks to where it can strike as above, then stands.
- A Group on Defend strikes what is in reach where it stands; a melee Group still steps out to an enemy within 3 m and returns.
- Hold fire stops shooting. A reached Group still fights.
- Scout keeps today's behaviour.
- A Group following or on Attack-move that an enemy reaches stops and fights until it dies or leaves, then carries on (owner's choice). One on Move or Scout keeps going.
- Today's distances stay: a melee Group on Attack-move, and Commander bodyguards, turn to enemies within 8 m. Shooting Groups use their Range.
- With no enemy picked, your Group takes the first enemy it engaged.

**The match**
- A result screen says Victory, Defeat or Draw, with rematch and main menu. Rematch keeps your Team and brings a new random enemy and a new map (owner's choice). Give up is in the match menu.
- When your Commander dies, control passes to another Group, as today.

## Known

The stand-in enemy never advances, so your shooting Groups can wear down its melee Groups from outside their reach without reply. This ends with step 6.

## What is left to the builder

How the two Teams' Groups are held in code, what replaces the block-based tests, and the order of the tasks.

## Done when

- A match built from the new Unit types can be played to Victory, Defeat and Draw.
- Equal basic Warrior Groups on open ground die together after about 30 seconds.
- The full automation suite passes, and the game window has been looked at.
