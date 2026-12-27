# Core rules, step 5c: hidden enemies in the game

Status: **approved by the owner** (2026-12-27). "Squad" here is a Group ([glossary](../../../CONTEXT.md)).

## Intent

Make sight part of the match: enemies you cannot see are not there on screen, so scouting, cover and ambushes matter.

## Goals

- Each Team sees only what the [sight rules](2026-12-26-core-rules-sight-design.md) allow, both yours and the enemy's.
- Unseen enemies are hidden, leave a last-seen marker, and reappear when spotted.
- A match cannot stall on a hidden squad: the quiet spell reveals everyone.

## Non-goals

Arranging the Team and first Orders (5d), the computer opponent (step 6), shading the map or minimap, new art, balance.

## Approaches

- **One record of what each Team sees, updated a few times a second, that everything asks (chosen: the only sensible one).** Screen, clicking, automatic targeting and Orders cannot disagree.
- Each of those working sight out for itself: less to add, but they would drift apart and leak hidden enemies.
- Hiding enemies on screen only, leaving targeting as it is: your squads would attack what you cannot see.

## Decided by the owner

- Sight 10 m a point, Range 5 m a point, all around. Sight is shared by the Team.
- Walls, rocks and hills hide completely. Trees cut spotting distance by 66%. Higher ground spots 25% farther.
- An attacker is visible to the whole enemy Team while it attacks and for 3 seconds after, at any distance.
- A marker stays where an enemy was last seen for 5 seconds, also when a quiet-spell reveal ends.
- Once the first hit has landed, after 5 minutes with no hit by either side, everyone sees everyone, until the next hit. Before the first hit nothing is revealed.
- Enemies just appear and vanish: no shading of what you cannot see.
- An attack Order ends when its target disappears: the squad defends where the target was last seen.

- A squad's card shows "Concealed" when trees hide it, not whether the enemy has spotted it.

- A notice appears the first time each enemy squad is seen, and not again.

## Calls made by the agent, for the owner to check

**Seeing**
- A squad is seen or hidden as a whole: it is seen if any figure of any of your squads spots any of its figures. Distances are between figures, edge to edge, as for range.
- Trees count when a pine is on the line or within 2 m of the target figure; higher ground is 1.5 m or more above it. Both as for damage.
- A squad in contact is always seen.
- The enemy Team plays by the same rules, so it cannot shoot a squad of yours that it cannot see.

**The "Concealed" plate**
- Shown when every figure of your squad is within 2 m of a pine. It depends only on where your squad stands, so it gives away nothing about the enemy.

**While an enemy is hidden**
- No figures, health bar, minimap dot or off-screen arrow. It cannot be clicked, picked or ordered against, and your squads do not turn to it by themselves.
- A squad ordered to attack it walks to where it was last seen and defends there; the Order is over. The Controlled squad's picked target is remembered and struck again when seen.
- It does not block your paths or your order preview, which would give it away. Walking into it is contact, so it appears.
- A squad may shoot what an ally sees, if it is in Range and nothing solid is between.

**Markers**
- A "?" plate on the field and a mark on the minimap, fading over the 5 seconds. A marker cannot be targeted; an order on it goes to the ground there.
- Nothing is marked for an enemy never seen.

**The first-seen notice**
- It names your squad that spotted it ("Group 2: enemy sighted"), or just "Enemy sighted" when it was seen for attacking or by the Commander, who has no number. Enemies that appear at the same moment give one notice.

**Scouting**
- A scout turns back when it spots an enemy your Team could not already see, at its own Sight distance rather than today's fixed 25 m.
- A scout that is hit also turns back, as today, even if the attacker is too far for the scout to spot itself. It reports "! Enemy" where the attacker is, so "? Hit here" goes.

**Other**
- A non-shipping launch flag shows everything, for testing and screenshots.

## What is left to the builder

How the record is held and how often it updates (often enough that nothing visibly lags), and how hidden figures are skipped.

## Done when

- In a match, an enemy beyond your squads' sight or behind a rock is not drawn, and appears when spotted.
- It leaves a marker when it goes, and the quiet spell shows everyone.
- The full automation suite passes and the game window has been looked at.
