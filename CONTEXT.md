# Skirmish Sandbox

The language of a small tactical skirmish match, where a player moves one formation directly and gives orders to the others.

## Language

**Team**:
Everything one player brings to a match: up to eight **Groups**.
_Avoid_: Squad, roster

**Unit type**:
An entry that can be bought when building a **Team**: Small Group, Medium Group, Large Unit or Commander.
_Avoid_: Selection, selection type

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
The **Groups** that will get the player's next order. Never includes the **Controlled group**.
_Avoid_: Command group, selected groups

## Flagged ambiguities

- "Selection" meant both a bought unit and the picking of recipients. It now means only the act of picking **Recipients**.
- "Small Group" and "Medium Group" are **Unit types**; a Large Unit or Commander in a match is also a **Group**.
