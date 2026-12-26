# Game rules (skeleton)

Status: **skeleton, nothing decided** (2026-12-26). This is for discussing and drafting the first game rules. Section 2 records what the game does today; everything after it is open. The options listed are starting points for discussion, not proposals the owner has accepted.

## How to use this document

For the agent drafting the rules with the owner:

- Read [game design](game-design.md), the [glossary](../CONTEXT.md) and the [controls design](superpowers/specs/2026-12-25-command-controls-design.md) first. Use the glossary's words (Team, Group, Commander, Order).
- Discuss one question at a time, in the order under "Suggested order". Say which option you would pick and why.
- Move an answer into "Rule" only when the owner has decided it. Keep anything else under "Open".
- Write rules as what a player can see happen, with numbers where they matter, not as code.
- Do not change game code. Record consequential choices in [decisions](decisions.md).
- Owner's earlier words: a commander who also fights; army against army, player against player or against the computer; game rules were put off until the controls worked.

## 1. What the rules should feel like

Open:
- What should a good match make the player think about: position, timing, scouting, keeping the Commander alive?
- How long should a match last?
- What would make a match feel unfair or boring?

## 2. What exists today

| Area | Today |
| --- | --- |
| Team | 1,200 points, 8 slots, exactly 1 Commander. Every Unit type costs 150 ([table](game-design.md#rules)) |
| Start | A full start is not required: a Team needs only a Commander. It spawns at one end of the map, the enemy at the other |
| Map | New 200 x 200 m map each match: hills, water, cover, blocked and slow ground. Not mirrored or balanced |
| Combat | Damage and range depend on size. The Ranged, Melee and Defense ratings are stored but **unused** |
| Losses | A character is destroyed at 0 HP. No healing, reinforcement or morale |
| Commander | If it dies, control passes to another Group and play continues (a placeholder) |
| Opponent | Ten test blocks with four states. No computer opponent, no second player |
| Visibility | Every enemy is always shown. Units only fire at what they can see |
| Match end | None. No win, loss, score or timer |

## 3. Sides

Rule: none yet.

Open:
- First version: player against computer only, or two players from the start?
- Do both sides build Teams under the same budget? Does the computer get the same Orders as a player?
- Do the armies (Dwarves, Orcs & Goblins, Elves) differ in rules, or only in looks?

## 4. Setup and deployment

Rule: none yet.

Open:
- Must a Team be complete (all 8 slots, whole budget) to play?
- Does each side see the other's Team before the match?
- Fixed start zones, or does the player place Groups before the match begins?
- Should maps be mirrored or otherwise balanced?

## 5. Objective and victory

Rule: none yet.

Open: how is a match won? Possible starting points:

| Option | Win by | Effect on play |
| --- | --- | --- |
| Elimination | Destroying the enemy Team | Simple; can end in a long hunt for the last Group |
| Commander kill | Killing the enemy Commander | Clear and tense; rewards rushing |
| Hold ground | Holding one or more points for long enough | Makes Defend and Scout matter |
| Attack and defend | One side takes a place, the other holds it until time runs out | Asymmetric; needs two role sets |

- Is there a time limit? Who wins when it runs out?
- Can a match be drawn?

## 6. The Commander

Rule: none yet.

Open:
- What does the Commander's death mean: defeat, a penalty, or nothing?
- Should the Commander give nearby Groups anything (an aura, morale, faster orders)?
- Can orders reach any Group at any distance?

## 7. Combat

Rule: none yet.

Open:
- What do Ranged, Melee and Defense do? How is damage worked out?
- Is there any chance involved, or do equal fights always end the same way?
- Do cover, height, facing or flanking change damage?
- Are Small, Medium and Large good against different things?
- Can units hit their own side?

## 8. Losses and endurance

Rule: none yet.

Open:
- Any healing, reinforcement or respawn?
- Morale: can a Group break and retreat on its own? That would override an Order.
- Ammunition or stamina, or neither?

## 9. What each side knows

Rule: none yet. The [roadmap](roadmap.md) puts competitive visibility in the match prototype.

Open:
- Are unseen enemies hidden? Scout does little until they are.
- Is sight shared across the Team?
- How long does a last-seen position stay on screen?

## 10. Battlefield

Rule: terrain blocks movement and sight, and water, brush and rubble halve speed ([today](game-design.md#battlefield)).

Open:
- Do hills or cover give a combat bonus?
- Are there places worth fighting for (tied to section 5)?

## 11. Not in the first rules

Proposed, for the owner to confirm: progression, equipment, abilities, hero customization, campaigns and matchmaking. Team stat upgrades are already excluded.

## Suggested order

Later answers depend on earlier ones:

1. Objective and victory (5)
2. The Commander (6)
3. Sides and who the first opponent is (3)
4. What each side knows (9)
5. Combat (7)
6. Losses (8), setup (4), battlefield (10)
7. Feel (1) as a check against the draft, and out of scope (11)

**Smallest playable first rule set:** a way to win, a way to lose, what the Commander's death does and one opponent that moves and fights. The rest can wait for play tests.
