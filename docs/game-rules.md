# Game rules (draft)

Status: **draft, first answers from the owner** (2026-12-26). This is for discussing and drafting the first game rules. Section 2 records what the game did before the first of these rules were built; [current state](current-state.md) says what it does now. Everything after section 2 is being drafted. The options listed are starting points for discussion, not proposals the owner has accepted.

## How to use this document

For the agent drafting the rules with the owner:

- Read [game design](game-design.md), the [glossary](../CONTEXT.md) and the [controls design](superpowers/specs/2026-12-25-command-controls-design.md) first. Use the glossary's words (Team, Group, Commander, Order).
- Discuss one question at a time, in the order under "Suggested order". Say which option you would pick and why.
- Move an answer into "Rule" only when the owner has decided it. Keep anything else under "Open".
- Write rules as what a player can see happen, with numbers where they matter, not as code.
- Do not change game code. Record consequential choices in [decisions](decisions.md).
- Owner's earlier words: a commander who also fights; army against army, player against player or against the computer; game rules were put off until the controls worked.

## 1. What the rules should feel like

Rule:
- A normal match has no time limit. An official competition may set one.
- Armies are small: up to 8 Groups.
- The player should spend the match thinking about how to overcome the enemy Team.

Open:
- What would make a match feel unfair or boring?
- With a time limit, who wins when it runs out?

## 2. What existed before the rules

| Area | On 2026-12-26 |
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

Rule: the first version is played against the computer. The end goal is playing against another person.

Rule: the enemy is a random Team each match, of a random Army, played by the [computer opponent](game-design.md#the-enemy).

Open:
- Do both sides build Teams under the same budget? Does the computer get the same Orders as a player?
- Which other specialties each army gets later (section 7).

## 4. Setup and deployment

Rule:
- Each army comes with its Commander; the player does not pick it. There is one Commander per army for now, maybe more to choose from later.
- Every side has the same total points to spend. A player may spend up to it; points left over are simply unused. The Commander's price comes off first, and the player sees only what is left for squads: for example 900 with a strong Commander, 1,000 with a weaker one.
- Up to 8 Groups, the Commander included.
- Points are round numbers, easy to understand.
- A Unit type's price follows its strength, so that about the same points give about the same strength. Starting prices are 100 or 200, and 200 or 300 for a Brute; balancing may change them, to values such as 150.
- The Commander costs 200 or 300, depending on the army; the player only sees the points left.
- Before the match, each player arranges their Groups inside their own start area, setting each one's spot, facing and first Order.
- While arranging, a player is told only which Army the enemy is, not their Team or Commander.
- The start area is whatever the map generates, hiding places and water included.
- A Group with no chosen first Order holds its spot until the Commander first moves or fights, then follows.
- The total is 1,200, the Commander included.
- A player does not have to fill all 8 slots.
- A Unit type can be bought any number of times, within points and slots.
- A Team belongs to one Army; changing Army starts an empty Team.

Open:
- Should maps be mirrored or otherwise balanced? Decide later; for now a versus rematch swaps ends ([design](superpowers/specs/2026-12-28-multiplayer-network-design.md)).

## 5. Objective and victory

Rule: a side wins by destroying the whole enemy Team.

Rule: a player may give up at any time, and the other side wins.

Rule: if both sides lose their last Group at the same moment, the match is a draw.

Rule: once the first hit has landed, if nobody has hit anybody for a while (starting value: 5 minutes), both sides see every enemy Group until the next hit. Before the first hit nothing is revealed. Nothing forces them to fight: the match goes on.

Open:
- Other winning conditions come later.

## 6. The Commander

Rule: the Commander is the main piece, but losing it does not end the match. It should feel like losing the queen in chess, so that sacrificing it can be a strategy. The match still ends only as in section 5.

Open:
- What does the Commander's death cost during play, beyond the loss of a strong piece?
- Should the Commander give nearby Groups anything (an aura, morale, faster orders)?
- Can orders reach any Group at any distance?

Considered and not adopted for now: an army "breaking" at a morale score, with the Commander worth several Groups.

## 7. Combat

Rule:
- There are six roles. A Team has up to 8 Groups, with exactly one Commander; the other roles may repeat.

| Role | Good at | Weak against |
| --- | --- | --- |
| Guards | Holding a position, stopping Riders | Brute |
| Warriors | Close fighting | Archers on the way in |
| Archers | Shooting from distance and height | Anyone who reaches them |
| Riders | Speed: scouting, flanking, reaching Archers | Guards |
| Brute | Raw power, breaking a line | Archers and being surrounded |
| Commander | Strong all-round fighter | Focused attack |

- Each Army has its own list of squads. All share the same six roles and start identical; an Army may name its squads and, later, give them different stats.
- The Commander is where Armies differ most: each army's Commander has its own stats, so that changing army or Commander, or mastering one, is fun.
- A Role can have several ready-made Unit types with different stats, for the player to pick from. For example, excellent Archers that are not good scouts. There are no basic and elite tiers: a stronger Unit type costs more points to keep the balance. Players do not set stats themselves.
- Every Group has eight stats. Defense reduces the damage a Group takes; Sight is how far it spots enemies; Range is how far its weapon reaches, separate from Sight; Rate of fire (1 to 5) is how often it strikes. Starting ratings, 0 to 5, not final:

| Role | Health | Melee | Ranged | Range | Defense | Speed | Sight | Rate of fire |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Guards | 4 | 3 | 0 | 0 | 5 | 2 | 2 | 2 |
| Warriors | 3 | 4 | 0 | 0 | 3 | 3 | 2 | 3 |
| Archers | 2 | 1 | 4 | 4 | 1 | 3 | 4 | 3 |
| Riders | 3 | 3 | 0 | 0 | 2 | 5 | 4 | 3 |
| Brute | 5 | 5 | 0 | 0 | 3 | 2 | 1 | 2 |
| Commander | 4 | 4 | 2 | 2 | 4 | 3 | 3 | 3 |

- The Dwarves' Archers are the Berserkers: they throw axes where others shoot arrows. They are short-range skirmishers, tougher up close than other Archers: starting ratings Health 3, Melee 3, Ranged 3, Range 2, Rate of fire 4, with Defense, Speed and Sight as other Archers, for the same 100 points.
- What the ratings mean (starting values):

| Rating | Range | Sight | Speed | A blow every |
| --- | --- | --- | --- | --- |
| 1 | 5 m | 6 m | 2 m/s | 1.5 s |
| 2 | 10 m | 12 m | 4 m/s | 1.25 s |
| 3 | 15 m | 18 m | 6 m/s | 1 s |
| 4 | 20 m | 24 m | 10 m/s | 0.85 s |
| 5 | 25 m | 30 m | 12.5 m/s | 0.7 s |

- Special rules belong to an Army, a Role or a Unit type, and any number can be added ([how](game-design.md#changing-the-balance)). To start with:
  - Guards deal 15% more damage to Riders, and Warriors and the Brute 15% more to Guards. Each of those deals 15% less back.
  - Archers deal 15% more to Warriors and the Brute, only while shooting, and take 15% more from melee.
  - The Brute ignores slow ground, but not water.
  - Elves see 0.3 m farther for each point of Sight.
  - The Commander has none, and Riders have no bonus against Archers.
- A special rule can instead help other friendly Groups near its owner. It does not help the owner, ends when the owner dies or leaves, and counts once however many owners are near. None is switched on.
- A role is not exclusive: a Group can be good outside its main job.
- A Group's size and number of figures are cosmetic only. A Group shows: Guards 4 figures; Warriors, Archers and Berserkers 3; Riders 2; the Brute and the Commander 1. Each model shows at its own size.
- There is no luck: the same fight always ends the same way.
- Two equal basic Warrior Groups on open ground take about 20 seconds until one dies.
- Damage comes from the Melee or Ranged rating. A damaged Group hits as hard as a fresh one.
- Each point of Defense cuts incoming damage by 10%.
- Higher ground adds 25% damage against an enemy below.
- A Group strikes at its own Rate of fire: a faster one does more damage over time. Blows due at the same moment land together. Leaving a fight does not shorten the wait for the next blow.
- An attack from the side does 25% more damage, and from behind 30% more, for shots as well as close combat. A Group turns to face whoever it is fighting. It stays on the first enemy it engaged until that one dies or leaves, unless ordered to turn; of two arriving together it takes the one nearest to where it already faces. If another enemy reaches it while it is shooting, it turns to fight that one, then goes back.
- Trees cut incoming ranged damage by 25%, whether the target is among them or they are in the way; it counts once. Big walls and rocks block shots completely.
- An attacking unit fights with its strongest attack. An elf archer mostly fights at range; a troll is a heavy melee fighter.
- The Controlled group fights by itself like any other; the player moves it, or gives it an Order, and may pick its target. In hand it never leaves formation to chase. The pick sets whom it strikes; while that enemy is out of reach it strikes others. A Group the player leaves carries on attacking the pick. Groups following the Commander join whoever the Commander is striking.
- A Group following or on Attack-move that is attacked stops to fight, then carries on. One on Move or Scout keeps going.
- A Group must stand still to strike. It may walk away from a fight, taking the rear bonus on the way.
- Every attack has one target Group. For now nothing hits several Groups at once.
- There is no friendly fire for now: shooting into a fight harms only the enemy.
- Ordered to attack, a Group whose Ranged is at least its Melee stops within Range and shoots; one with higher Melee walks in. A Group fights as one, on one enemy Group that its Team sees. On Defend, a Group with Range shoots what comes within Range without leaving its post, and a Group without one goes for an enemy within half its sight distance of the post. On Attack, any Group leaves its post for an enemy within its sight distance, or its Range if longer. Either breaks off 2 m beyond that distance, never while in melee contact, and returns.
- Once an enemy reaches a Group, it fights with its Melee rating, even if its Ranged is higher.
- A defending Group protects its position. It engages any enemy that comes within its attack reach, firing from its position when it can. If it wins the fight, it returns to the position.
- A Group may show one figure or several. A Group has one health bar, and its figures fall as it drops.
- Every Group fights at full strength until it dies. How many figures it shows, and how many are left, is looks only.

Open:
- Flanking an idle Group: it turns to face before the first blow, so only a Group that is moving, already fighting or unable to strike back takes the side or rear bonus. The owner will judge from play, once the new HUD shows it, whether a surprise charge should count (2026-12-28).
- Weakening damaged Groups is set aside for now. The idea discussed: power drops one step for each figure lost, which would make the figure count matter.
- Army specialties, to be balanced later: for example Archers that scout very well, or Riders that are very good Warriors.
- Final numbers, the Unit types of each Role, each Commander, and health in real numbers.

First version: no Elite Unit types, and only Unit types with their own model are offered ([decision](decisions.md#first-version-roster-2026-12-27), [playable Elves](decisions.md#playable-elves-2026-12-29)). Dwarves and Orcs & Goblins offer all non-Elite roles; Elves offer Commander, Warriors, Archers, Marksmen, Pathfinders and Brute (the Ent) while Guards and Riders wait for models.

## 8. Losses and endurance

Rule: no healing in the first rules.

Open:
- Healing later, fitting the fantasy setting: the Commander or a unit as healer, clerics or magical beings. Deliberately left possible.
- Any reinforcement or respawn?
- Morale: can a Group break and retreat on its own? That would override an Order.
- Ammunition or stamina, or neither?

## 9. What each side knows

Rule:
- Enemies that none of your Groups can see are hidden.
- When an enemy goes out of sight, a marker stays where it was last seen for 5 seconds.
- Markers are also left when a quiet-spell reveal ends.
- Unseen enemies are simply not drawn; the battlefield itself is not shaded.
- The minimap is lightly gray over ground none of your Groups has seen this match. Ground is seen when a Group would spot an enemy standing there. Once seen it stays clear until the next match. An enemy shown by the rules above appears over gray ground too.
- The player is told the first time each enemy Group is seen.
- Brutes move at full speed through forests and never gain tree concealment. They still receive ranged cover.
- A Group's card shows "Concealed" when trees hide it, and never whether an enemy has spotted it.
- An attack on an enemy Group that disappears becomes an Attack-move to where it was last seen, which ends in Attack.
- A Group on higher ground spots an enemy below from 25% farther.
- Each point of Sight spots 6 m, and each point of Range shoots 5 m.
- A Group in close combat is always seen. Trees and higher ground combine. Higher ground does not lengthen Range.
- A Group sees all around; the way it faces does not matter for sight.
- Sight is shared: a Group may shoot an enemy that only an ally can see, if it is within Range and nothing solid is in the way.
- A concealed Group is revealed while it attacks: the whole enemy Team sees it, at any distance, and it is hidden again shortly after it stops (starting value: 3 seconds).
- Seeing and hitting are separate. A concealed Group in a good position can see, and report, an enemy that is too far away for it to hit.

The [roadmap](roadmap.md) puts competitive visibility in the match prototype.

Open:

## 10. Battlefield

Rule:
- Terrain blocks movement and sight, and water, brush, rubble and forest halve speed; a Brute is slowed by water only ([today](game-design.md#battlefield)).
- Higher ground gives an advantage against an enemy below.
- Trees give some cover and some concealment: a Group among them is spotted from 66% less distance, so from 24 m in the open becomes about 8 m. Trees between two Groups hide just as much, and count only once.
- Big walls and rocks can give full cover and hide a Group completely.

Open:
- Are there places worth fighting for (tied to section 5)?

## 11. Not in the first rules

Proposed, for the owner to confirm: progression, equipment, abilities, hero customization, campaigns and matchmaking. Team stat upgrades are already excluded.

## Suggested order

Later answers depend on earlier ones:

1. Shape of a match (1): answered
2. Unit roles, then combat (7)
3. Stats and points
4. Winning (5) and the Commander (6): direction set
5. Sides (3), what each side knows (9), setup (4), battlefield (10), losses (8), out of scope (11)

**Smallest playable first rule set:** destroy the enemy Team to win, and one computer opponent that moves and fights. The rest can wait for play tests.
