# Computer opponent: an enemy that moves and fights

Status: **designed, not built:** see the [design](2026-12-28-computer-opponent-design.md). Saved on 2026-12-27 to be picked up later. It is step 6 of the rules rebuild and the last part of the first playable version.

## Goal

The enemy Team plays against you: it arranges itself, moves, scouts and attacks, so that a match can be lost by being outplayed.

## Already decided

- The computer comes first; playing another person is the end goal ([game rules](../../game-rules.md)).
- It follows the same rules as the player, including sight: it acts only on what its own Groups have seen.
- It is a random Team of a random Army, with the same points.
- The owner asked for it to be built last, after the core rules.
- Two sides that never engage may simply continue; against the computer the answer is that it attacks.

## What exists today

- The enemy has its own `UGroupCommandComponent`, so it can be given the same Orders as the player (Move, Attack-move, Attack, Scout, Defend, Follow).
- It is told to Defend in a default layout and never advances, so shooting Groups can wear its melee Groups down without reply.
- What each side can see is tracked both ways.
- `ArmyCheckDrop` and `ArmyStartLayout` can place Groups anywhere legal in either start area.
- Followers do not path round objects, which a moving enemy will meet too.

## To settle when it is designed

- How clever the first version is: walk at you and fight, or also flank, hold ground and keep shooters back.
- Whether there is more than one difficulty.
- How it looks for a player it cannot see.
- How it arranges its Team and picks first Orders.
- How it uses its Commander, given that losing it does not end the match.
- How to test it: it must give the same result for the same map and Teams, as combat has no luck.

## Before starting

Play a match by hand. Arranging, the Victory and Draw screens, Rematch and the current range, sight and damage numbers have not been tried by a person.
