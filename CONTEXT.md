# Skirmish Sandbox

The language of a small tactical skirmish match, where a player moves one formation directly and gives orders to the others.

## Language

**Army**:
The people a player chooses to play: Dwarves, Orcs & Goblins or Elves. It sets the Commander and the look.
_Avoid_: Faction, race; "army" for what is on the field (that is a **Team**)

**Team**:
Everything one player brings to a match: up to eight **Groups**.
_Avoid_: Squad, roster

**Role**:
The job a **Unit type** does: Guards, Warriors, Archers, Riders, Brute or Commander. It sets the general strengths.
_Avoid_: Class, category

**Unit type**:
An entry in an **Army**'s list, with a name, a price and stats, and exactly one **Role**. It is bought when building a **Team**; the Commander comes with the **Army** and is never bought.
_Avoid_: Selection, selection type, version

**Group**:
The characters that occupy one **Slot** and move as one, including a lone Commander or Large Unit.
_Avoid_: Selection, squad

**Slot**:
The number, 1 to 8, that identifies a **Group** for the whole match, through casualties.
_Avoid_: Command slot

**Controlled group**:
The one **Group** the player moves directly.
_Avoid_: Active group, selected group

**Recipients**:
The **Groups** that will get the player's next **Order**. Giving it empties the set. Never includes the **Controlled group**.
_Avoid_: Command group, selected groups

**Order**:
What a **Group** is doing, from the moment the player gives it until another replaces it. A **Group** has one at a time.
_Avoid_: Stance, command, mode

**Follow**:
The **Order** to trail a leader: the Commander, or one named **Group**.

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

## Flagged ambiguities

- "Selection" meant both a bought unit and the picking of recipients. It now means only the act of picking **Recipients**.
- The game being played today still offers Small Group, Medium Group, Large Unit and Commander as its **Unit types**, until the new rules replace them.
- A Commander or other single figure in a match is also a **Group**.
- "Stance" (lasting) and "Order" (one-off, after which the Stance resumed) are now one idea, **Order**. A **Group** that finishes going somewhere stays there defending.
