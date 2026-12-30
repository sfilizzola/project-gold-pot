# Skirmish Sandbox

The language of a small tactical skirmish match, where a player moves one formation directly and gives orders to the others.

## Language

**Army**:
The people a player chooses to play: Dwarves, Orcs & Goblins or Elves. It sets the Commander and the look.
_Avoid_: Faction, race; "army" for what is on the field (that is a **Team**)

**Team**:
Everything one player brings to a match: up to eight **Groups**.
_Avoid_: Squad, roster

**Computer opponent**:
The player the game itself controls. It plays a **Team** by the same rules as a person, acting only on what its own **Groups** have seen.
_Avoid_: AI, bot; "the enemy" (that is whichever **Team** you fight, person or computer)

**Role**:
The job a **Unit type** does: Guards, Warriors, Archers, Riders, Brute or Commander. It sets the general strengths.
_Avoid_: Class, category

**Unit type**:
An entry in an **Army**'s list, with a name, a price and stats, and exactly one **Role**. It is bought when building a **Team**; the Commander comes with the **Army** and is never bought.
_Avoid_: Selection, selection type, version

**Character**:
One body on the field. It belongs to exactly one **Group**.
_Avoid_: Unit (that is a **Unit type**), figure, dummy

**Group**:
The characters that occupy one **Slot** and move as one, including a lone Commander or Brute.
_Avoid_: Selection, squad

**Start area**:
The ground at one end of the map where a **Team** is placed before a match.
_Avoid_: Start zone, deployment zone

**Slot**:
The number, 1 to 8, that identifies a **Group** for the whole match, through casualties.
_Avoid_: Command slot

**Controlled group**:
The one **Group** the player is riding and can move directly. It is either **in hand** (held directly by the player, moving only when moved) or carrying out an **Order** on its own.
_Avoid_: Active group, selected group

**Recipients**:
The **Groups** selected to get the player's next **Order**. Giving it empties the set. Never includes the **Controlled group**; when **Recipients** is empty, an **Order** goes to the **Controlled group** instead.
_Avoid_: Command group, selected groups

**Order**:
What a **Group** is doing, from the moment the player gives it until another replaces it. A **Group** has at most one at a time (a **Controlled group** **in hand** has none).
_Avoid_: Stance, command, mode

**Defend**:
The **Order** to hold a spot: ranged **Groups** shoot enemies in range without moving; melee **Groups** engage enemies inside their guard zone and return.

**Attack**:
The **Order** to hold a spot aggressively: the **Group** engages any seen enemy within its own sight distance, closing to weapon range or melee, and returns when none remains.

**Follow**:
The **Order** to trail a leader: the Commander, or one named **Group**.

**Charge**:
The **Order** to go after the nearest enemy **Group** the **Team** can see, then the next, at any distance and with no spot to return to, turning on any that reaches it.
_Avoid_: Calling an attack-move a charge

**Scout**:
The **Order** to go to a spot without attacking. On first seeing an enemy or being hit, the **Group** takes up its earlier **Order** again, except after a **Charge**: it then **Defends** where it is.

**Hold fire**:
A toggle on a **Group** that stops it from attacking or chasing enemies without replacing its **Order**.
_Avoid_: Ceasefire, stance

**Order preview**:
The **Order flag**, formation spots and facing shown on the ground while aiming or dragging an **Order** before it is given.
_Avoid_: Placement preview, ghosts

**Order flag**:
The flag, bearing a **Group**'s colour and number, that marks the spot of its **Order**: carried by the aim while the **Order** is placed, then shown whenever the **Group** is away from that spot, for as long as it keeps the **Order**.
_Avoid_: Destination plate, waypoint, banner

**Command line**:
The line painted on the ground from a **Group** to where its **Order** takes it, shown for a few seconds after the **Order** is given.
_Avoid_: Route line, order line, ribbon

**Tree**:
A tree on the map, whatever its shape. It stops walking but not shots or sight; it weakens ranged damage through it and makes a **Group** among it **Concealed**.
_Avoid_: Pine (one shape of **Tree**); calling a **Tree** solid cover

**Hidden**:
A **Group** that a **Team** cannot see, for any reason.
_Avoid_: Invisible

**Concealed**:
A **Group** that trees make harder to spot. It is not necessarily **Hidden**: an enemy close enough still sees it.

**Spotted**:
A **Group** seen because an enemy **Group** is close enough, with nothing solid in between.

**Revealed**:
A **Group** seen because it attacked, at any distance.

**Last-seen marker**:
The mark left for a short while where a **Group** became **Hidden**.
_Avoid_: Ghost, sighting

**Forecast**:
The verdict on a fight between one of your **Groups** and one enemy **Group**, judged one on one as they stand: win, lose, both fall or cannot hurt it. A win or loss is _barely_ one when the winner would be left with less than a quarter of its full health. It promises nothing about how long the fight takes or what else joins.
_Avoid_: Prediction, odds

**Unit sandbox**:
A practice fight, outside a match, between one chosen **Unit type** and the enemies picked for it.

**Patrol**:
A sandbox enemy **Group** that walks back and forth about the spot where it started.

**Advance**:
A sandbox enemy **Group** that walks toward the player's end of the map.
_Avoid_: Hunt, charge

**Host**:
The player whose machine runs a two-player match.
_Avoid_: Server

**Guest**:
The player who joins the **Host**'s match.
_Avoid_: Client

**Drop**:
A player's disappearance from a two-player match without choosing to go: a lost connection, a crash or a closed window. A **Guest** who drops may return for a short while.
_Avoid_: Leave, quit, disconnect

**Leave**:
A player's choice, made in a menu, to go from a two-player match. It ends the match with no result, and there is no way back in.
_Avoid_: Drop, quit; giving up (that is a loss)

## Flagged ambiguities

- "Selection" meant both a bought unit and the picking of recipients. It now means only the act of picking **Recipients**.
- A Commander or other single figure in a match is also a **Group**.
- "Stance" (lasting) and "Order" (one-off, after which the Stance resumed) are now one idea, **Order**. A **Group** that finishes a Move or Scout stays on **Defend**; one that finishes an attack order stays on **Attack**.
