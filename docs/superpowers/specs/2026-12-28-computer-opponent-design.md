# Design: the Computer opponent

Date: 2026-12-28. Status: **decisions agreed with the owner** (2026-12-28); this write-up awaits their review. Items marked *(my call)* were not discussed. Follows the [brief](2026-12-27-computer-opponent-brief.md). Terms are in [CONTEXT.md](../../../CONTEXT.md).

## Intent

A match can be lost by being outplayed. The Computer opponent comes to you and fights with some sense, but is deliberately not very smart: a careful player should usually beat it.

## Rules it keeps

- A random Army and Team, the same points, the same Orders as a player.
- It acts only on what its own Groups have seen. It does know the map and where both Start areas are.
- The same map, Teams and player moves give the same result: it uses no chance of its own.
- It works for whichever side it is given, through the same match as a player, so stage 2 can leave it out when a guest joins.

## Behaviour

**Order of march.** A melee Group leads, the Commander follows it, the shooting Groups trail behind. When the leading Group is gone, the next melee Group takes over. The leader is chosen by Role (owner, 2026-12-28): Guards, then Warriors, then whichever other melee Group has the most health. *(my call: with no melee Group left, the Commander leads.)*

**Setting off.** At once when the match begins. It walks through one point partway across the map, left, middle or right, picked by the map seed, then on to your Start area.

**Fighting.** As soon as any of its Groups is fighting or being shot, every melee Group attack-moves to that spot, and shooting Groups move up until in range. The Commander attacks only once it is within 30 m of the spot; until then it follows the leading Group there (owner, 2026-12-28). When nothing is in sight any more, they form up behind the leader again.

**Two fights at once.** It commits to the one that started first and stays until nothing is happening there, then turns to the other (owner, 2026-12-28).

**Losing you.** It walks to where it last saw you *(my call: it remembers the spot until it gets there, even after the Last-seen marker has gone)*. Finding nothing, it walks between a few fixed points across the map until it sees you again, so a hidden Group cannot stall a match for good.

**Arranging.** *(my call)* The usual default layout, with the leading Group at the front.

## Not in this version

A scout Group, flanking, choosing high ground or trees, pulling wounded Groups back, difficulty levels, clever searching. Known weaknesses that stay: it can be baited with one fast Group, it walks into shooters blind, and a player on good ground is attacked head-on.

## In the game

Every match is against the Computer opponent. The enemy that stands its ground remains only as a non-shipping launch setting, and as what tests and screenshots get unless they ask for the opponent *(my call)*. The unit sandbox does not change.

## Done when

- Automated: if your Team never moves, it finds it and attacks, on several maps.
- Automated: if your last Group hides in a corner, it finds it.
- Automated: the same map, Teams and moves give the same result.
- By hand: the owner plays three matches, and in at least one it punishes a careless move.
- Winning often is not required.

## Before building

The owner plays one match by hand: current range, sight and damage numbers decide how this opponent feels, and nobody has played a full match yet. The stage 1 two-sides check is also still open.
