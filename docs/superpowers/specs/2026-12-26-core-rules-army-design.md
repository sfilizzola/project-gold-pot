# Core rules rebuild, step 1: army data

Status: **approved and built** (2026-12-26). The game does not use it yet.

## Intent

The owner and agent agreed the first [game rules](../../game-rules.md). The game today runs on different ones: four size-based types, all at 150 points, a bought Commander, unused combat ratings. The owner wants the whole core rules rebuilt first and the enemy army built last, and accepts that playing against it comes later.

This step defines what an army is: its roles, versions, stats, points and Commander. Everything after it reads this data.

## Approaches

| Approach | Order | Trade-off |
| --- | --- | --- |
| A. Enemy army first | Second army and computer opponent, then the new rules | Playable matches early; the hardest step comes first |
| B. Builder first | Roles and builder, new combat, then the enemy | Visible progress early; combat is tuned against blocks and redone |
| **C. New rules core (chosen)** | Rules as separate, testable code, then the game moved onto it, enemy last | Longest wait before anything new is playable; cleanest base for playing another person |

The agent recommended A. The owner chose C, with the enemy army last.

## Order of the whole rebuild

Each step gets its own design and plan.

1. **Army data** (this document).
2. **Squad health and damage:** one health bar per Group, Defense, height and cover modifiers, about 30 s between equal basic Warriors, no luck.
3. **Sight and concealment:** shared sight, hidden enemies, revealed while attacking.
4. **Match:** arranging Groups in a start area, winning by destroying the enemy army.
5. **Move the game over:** units, builder and screens use the new rules; the old types go.
6. **Enemy army and computer opponent.**

## This step

### Goals

- Pure data and logic for armies and teams, with automated tests, needing no world or actors.
- A team can be composed, checked, written as text and read back.

### Not in this step

Builder screen, spawning, combat, sight, any change a player can see.

### Anti-goals

- The current game or its tests breaking.
- Point arithmetic the player has to work out, such as the Commander's price on screen.

### Rules to implement

- Three armies: Dwarves, Orcs & Goblins, Elves.
- Six roles: Guards, Warriors, Archers, Riders, Brute, Commander. Seven stats, rated 0 to 5: Health, Melee, Ranged, Range, Defense, Speed, Sight.
- Each Army has its own list of the five non-Commander roles' versions, with its own names and stats. The three lists start identical (decided 2026-12-26, so that armies can differ later). The Commander belongs to the Army, one per Army for now; the data must allow more later.
- A Role has one or more ready-made Unit types, each with its own name, price and stats. There are no basic or elite tiers; a price follows strength. Players never set stats.
- Total per army: 1,200, Commander included. Its price comes off first; only the remainder is shown.
- Up to 8 Groups, the Commander being one. It is present automatically and cannot be removed or bought.
- A Team may spend up to the total; there is no need to spend it all or to fill every slot (decided 2026-12-26: exact spending could trap a player once prices such as 150 exist).
- As first built, Brute and Commander fought at full strength and the other four weakened (`FArmyRules::Weakens`). The owner has since set weakening aside: every Group fights at full strength, and step 2 removes `Weakens`. Figure count and size are looks only and are not part of the rules.
- Prices need not be hundreds.
- A Unit type can be bought any number of times, within points and slots.
- A Team belongs to one Army; changing Army empties it (the agent's call, following from each Army having its own list).

### First numbers

Order of stats: Health / Melee / Ranged / Range / Defense / Speed / Sight. All three Armies start with this list. The first Unit type of each Role carries the agreed ratings. **The others, the names, Commander stats and Commander prices are the agent's first guesses**, to be tuned once fights can be tested.

| Role | Unit type | Price | Stats |
| --- | --- | ---: | --- |
| Guards | Guards | 100 | 4/3/0/0/5/2/2 |
| Guards | Elite Guards | 200 | 5/4/0/0/5/2/2 |
| Warriors | Warriors | 100 | 3/4/0/0/3/3/2 |
| Warriors | Elite Warriors | 200 | 4/5/0/0/3/3/2 |
| Archers | Archers | 100 | 2/1/4/4/1/3/4 |
| Archers | Marksmen | 200 | 2/1/5/5/1/3/2 |
| Archers | Pathfinders | 200 | 3/2/4/4/1/4/5 |
| Riders | Riders | 100 | 3/3/0/0/2/5/4 |
| Riders | Elite Riders | 200 | 4/4/0/0/2/5/4 |
| Brute | Brute | 200 | 5/5/0/0/3/2/1 |
| Brute | Elite Brute | 300 | 5/5/0/0/4/3/1 |

| Army | Commander price | Stats | Player sees |
| --- | ---: | --- | ---: |
| Dwarves | 300 | 5/4/2/2/5/2/3 | 900 |
| Orcs & Goblins | 200 | 4/5/0/0/3/3/2 | 1,000 |
| Elves | 200 | 3/3/4/4/2/4/4 | 1,000 |

### Constraints

- The new code sits beside the current `FSkirmishRules` and `FSkirmishTeam`, which keep running the game until step 5.
- Numbers must be changeable without changing code, as today's are in Project Settings.
- Use the words in [CONTEXT.md](../../../CONTEXT.md): Team, Group, Slot, Unit type (here a role version), Commander.

## Left to the builder

Class and file names, where the data is stored, the team text format, and the tests.

## Decided later

- Ratings into health points, metres and seconds (steps 2 and 3).
- Whether "Guards stop Riders" needs a special bonus or follows from the stats (step 2; the agent's intent is stats alone).
