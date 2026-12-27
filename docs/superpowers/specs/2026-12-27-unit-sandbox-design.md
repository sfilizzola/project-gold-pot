# Unit sandbox

Status: approved by the owner on 2026-12-27, with the addition of releasing control.

## Intent

The owner wants to test one unit at a time, without building a Team and playing a match: for example "Dwarf Berserkers against Orc Warriors, no move, no attack", or "Dwarf Commander against any squad". The test map is tiny so that line of sight and similar rules can be checked quickly.

## Goals

- Pick your unit, the enemy, the number of enemy squads and their behaviour. Anything not picked is random.
- Two ways in that set up the same fight: a Sandbox screen in the main menu, and launch flags (for "run sandbox with X, Y and Z").
- A fixed 50 x 50 m test course, the same every time.

## Not wanted

- No change to the normal match, its 200 m generated map or `-SandboxTeam=`.
- No computer opponent: enemies have no tactics.
- No points budget, arranging step or Victory/Defeat screen in the sandbox.
- No random test map and no map editor.

## The fight

- **Your side:** one Group of any Unit type that is in the game (`bInGame`), or a Commander. No Commander comes with it. You control it directly, as you control a Group today, or release it (below).
- **Enemy:** 1 to 3 Groups. A Group is what the owner calls a squad. Each is of the chosen type, or a random non-Commander type of the chosen army ("Any"). A Commander can be picked by name. With no enemy army chosen, a random one, which may be yours.
- **Attacks: No.** The Group never strikes or shoots, not even when reached or hit, and does not turn to face you, so side and rear bonuses can be tested against it.
- **Attacks: Yes.** It fights what it can reach: ranged Groups shoot from where they are when they see you; melee Groups strike what reaches them.
- **Moves: No.** It never leaves its spot, even to fight.
- **Moves: Patrol.** It walks side to side, 5 m each way from its spot. With Attacks Yes it stops to fight; a melee Group may step out after a unit it sees within 8 m of its patrol spot, then returns and resumes the patrol.
- **Moves: Advance.** It walks to your starting spot, bound by the sight rules: seeing you, it goes for you; losing sight, it goes where it last saw you; finding nothing, it stops and holds there.
- An enemy Dwarf Commander, who both strikes and throws, throws from where it is like other ranged Groups.
- Moves is No, Patrol, Advance or Random; Attacks is Yes, No or Random. Random is rolled separately for each enemy Group.
- Sight, hidden enemies, damage and movement work as in a match.
- A key toggles a view of Hidden enemies: faded figures tagged "Hidden", on your screen only. No unit can see, target or shoot them because of it. Off when a fight starts.
- The match rule that reveals everyone after a long quiet spell is off.

## Starting a fight

A fight is held when the map appears: enemies stand still and nobody strikes or shoots. You walk your unit where you want it and may release it. Enter starts the fight.

## Releasing control

Sandbox only; a normal match is unchanged, and there you always control a Group.

- Tab releases the unit, and Tab again takes it back. A notice and the on-screen hint say which.
- A released unit acts like any Group you do not control: it defends where it stands and fights by its own rules.
- You can order it (select with 1, a click or 0, then right click, E, C, V, X or H), so attack-move and scout can be tested with one unit. This includes a Commander, which a match never takes as a recipient.
- The camera stays on the unit and follows it. Releasing raises the tactical view, for the cursor; Q still switches.
- The setup screen and the flags choose how the fight starts: you in control (default) or the unit on its own. Restart keeps that starting choice.

## Combat log

A sandbox panel with one line per blow: the time, attacker and target, damage, whether it was melee or a shot, and which rules applied (side or rear, higher ground, trees). It shows the fight time, which starts at Enter and stops when one side is gone.

## Restart and end

- R restarts the same fight: same types, count and rolled behaviour, everyone at full health. It is held again, with your unit where you placed it and in the same control state.
- The match menu (Esc) has Restart test and Back to sandbox setup in place of Back to team builder.
- When one side is destroyed a notice says so and names R. Nothing else opens.
- Start on the setup screen rolls the random picks anew.

## Setup screen

A new main menu entry, Sandbox, following [the UI style guide](../../menu-style.md). The screen keeps the last picks until the game closes.

```
SANDBOX
Your unit    < Dwarves >    < Berserkers >
Enemy        < Random >     < Any >
Squads       < Random | 1 | 2 | 3 >
Moves        < Random | No | Patrol | Advance >
Attacks      < Random | Yes | No >
Control      < You | On its own >
                         [Back]  [Start]
```

Fields cycle through their values. With Enemy army Random, the enemy unit is Any.

## Launch flags

| Flag | Values | When absent |
| --- | --- | --- |
| `-SandboxUnit=` | `Army:Unit`, such as `Dwarves:Berserkers` or `Dwarves:Commander` | no sandbox; the game starts as today |
| `-SandboxFoe=` | `Army:Unit` or `Army:Any` | random army, any type |
| `-SandboxFoes=` | 1, 2 or 3 | random |
| `-SandboxFoeMoves=` | `no`, `patrol` or `advance` | random |
| `-SandboxFoeAttacks=` | `yes` or `no` | random |
| `-SandboxControl=` | `you` or `free` (the unit on its own) | `you` |

`-SandboxUnit=` goes straight into the fight. A bad value logs a warning naming it, and that field falls back to its absent value (a bad `-SandboxUnit=` opens the main menu). Ignored in Shipping builds. Army names are those `-SandboxTeam=` takes.

## Test course

A hand-written 50 x 50 m plan, built and drawn by the same code as the generated map, so sight, shots, paths and the minimap behave the same. You start at the south edge. Enemy spots are three fixed points near the north edge: one squad takes the middle, two take the sides, three take all.

```
+--------------- enemy ----------------+
|   pines                  small hill  |
|                                      |
|        ====== ruin wall      rock    |
|   water            brush             |
|          open lane    | fence        |
+---------------- you -----------------+
```

The wall hides the middle enemy spot from your start. At least one lane stays clear from south to north, to check range.

## Approaches

**Way in**
- Flags only: quickest, but every change of matchup needs a relaunch.
- Screen only: self-serve, but "run sandbox with ..." would not work.
- **Both (picked):** one setup description, two ways to fill it. Flags are built first.

**Map**
- **Fixed course (picked):** repeatable; a change in behaviour comes from the unit.
- Small random map: more variety, but a run may have no wall or hill to test.
- Both: most work.

## Left to the builder

Class and file layout; where the course numbers live; how the no-attack and no-move rules are expressed; hill height and object sizes within the existing map rules.

## Verification

Automation tests: flag parsing; random picks stay within bounds; a no-attack Group deals no damage when reached; a no-move Group stays on its spot; a moving Group patrols and returns; restart restores the same fight; a released unit fights and takes orders, a Commander too, and control can be taken back; the course is fully connected and its wall blocks sight from the start to the middle spot. Then `scripts/ue build`, `test`, and a screenshot of the course and the screen. A person's play check is the owner's.
