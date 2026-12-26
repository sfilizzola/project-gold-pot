# Game design

## Direction

A third-person tactical skirmish game. Each player controls one small squad and can switch the directly controlled unit. The intended experience combines an over-the-shoulder perspective with the ability to issue tactical orders to other squad members.

Opposing players build squads using the same points budget. Matches take place on a generated battlefield (see below). The reference is tabletop skirmish play with a small number of units and meaningful positioning. See [art direction](art-direction.md) for the low-poly fantasy concept. The specific setting remains open.

## First playable milestone

- Spawn four simple dummies in a sandbox.
- Move the selected dummy using keyboard and mouse.
- Switch directly among the four dummies or cycle to the next one.
- Leave unselected dummies in place.

## Controls (implemented)

The controls are commander-first: you play the Commander, numbers pick groups and order keys are aimed at places. The design is [commander-first controls](superpowers/specs/2026-12-25-command-controls-design.md), which replaces the earlier [controls and camera](controls-and-camera.md) design where they differ. The bindings below describe the current prototype. In the editor's Play, Esc ends Play before the game sees it, so try Esc and the match menu in the game window ([how](development-workflow.md#build-on-macos)).

| Key | Action |
| --- | --- |
| WASD, mouse | Move, look |
| Space / Left Ctrl (hold) | Jump / crouch |
| 1-7 | Select that group only. The groups are numbered in team order; the Commander has no number |
| Same number twice within 0.3 s | Take control of that group |
| Tab | Back to the Commander. A notice says so if you already control the Commander |
| Mouse wheel | Move the camera closer or farther, within limits |
| Middle mouse | Turn the view back behind the group at the default pitch |
| Q | Tactical view: higher camera with a cursor while play goes on. A tap switches to it and back; holding Q for 0.25 s or more only peeks, until you let go. There, a middle click recentres, a middle drag orbits and the wheel zooms |
| Left click (action view) | The unit you control attacks toward the crosshair; hold to repeat at its attack interval. Ranged units fire up to their range, melee units strike the enemy in front. It works on hold fire too and does not end it |
| Right click | Smart order for the selected groups: ground moves, a visible enemy is attacked, a friendly group is followed |
| E / C / V | Selected groups: attack-move there / defend there / scout there |
| X | Selected groups: stop and defend where each stands |
| F | Selected groups: follow the Commander |
| H | Hold fire on or off, with a notice, for the selected groups (all hold if any of them was firing), or with none selected for the group you control. An attack-move or an attack on an enemy also switches it off for the groups ordered |
| Shift + 1-7 | Add or remove a group from the recipients |
| 0 | Select all groups but the Commander and the one you control |
| Esc | Drop a drag in progress, else clear the recipients, else open the [match menu](#match-menu) |
| Left click / drag (tactical view) | Select a friendly group / box-select. Shift toggles a click and adds a box. Empty ground clears |
| Placing an order | Right click, E, C and V work alike: press on the spot under the crosshair (action view) or cursor (tactical), drag or turn to set the facing, release to give the order. E, C and V aimed at an enemy or a friendly group go to the ground where it stands |
| Esc (menus, builder) | One screen back; on the main menu it does nothing |

The unit you control attacks only on your click; the other members of its group shoot at will unless the group holds fire. Groups following the Commander join its attack on an enemy within 8 m of it: melee groups run there, then come back once the enemy is gone or more than 8 m from the Commander. A group you leave within 3 s of your last attack goes on attacking that enemy while it lives; otherwise, or on hold fire, it defends where it stands. The Commander always defends where you leave it.

A group on Defend fights back from where it stands: ranged units shoot what they can see in range without moving, and melee units step out to an enemy within 3 m of their spot, then walk back. A match starts with you as the Commander, who is never a recipient: 0, click and box skip it, and it holds where you left it on Defend. If the group you control is wiped out, control returns to the Commander, or with the Commander gone to the next living group. The selection clears after every order, X, F and H included; it also clears on Esc and when control changes, and stays when an order is refused. A group has one order at a time, and a new one replaces it. A move, an attack-move (which stops to fight what it meets) or an attack on a named enemy ends in Defend. A group told to follow a named group stays with it, even while you control that group, and defends where it is if that group is wiped out. A group you take over drops its order. Every group but the Commander's starts a match following the Commander; a squad without one (a debug team) starts on Defend and F does nothing. A following group shoots what comes in range from its formation spot. It leaves the spot to fight only to join the Commander's attack (above), and never when it follows a named group. Losing the leader means Defend. A scouting group moves at its normal speed without firing; when a member sees an enemy within 25 m, or the group is hit, it records a sighting, a notice says which group saw the enemy (or was hit without seeing it), and it goes back to the order it had before (a follower rejoins its leader, a defender returns to its post), and if it arrives with no contact it defends there. V sends a scout. Recipients show a ring underfoot and `> <` round their order; the controlled group shows a diamond.

The screen shows what each group is doing. Its card has the order, members left, distance from you, and red "Under fire" (someone was hit in the last 3 s) and gold "Hold fire" plates, repeated over the group. Beyond 40 m only its tag shows there, without bars. A plate with number and order icon stands where each group is bound, joined to it by its route. A group off the screen gets an arrow with its number, red with `!` under fire. A sighting stays 5 s: `! Enemy` where the enemy was, or `? Hit here` where the scout was hit by something it did not see. The minimap shows the same places. A follower attacking along with the Commander has a plate with the attack icon on that enemy. The order bar has a button per order, lit when all the selected groups have it; Hold fire lights while everyone selected (or your own group, with none selected) holds fire.

You control a whole group, not a character: the third-person camera follows the centre of the group (6 to 9 m back, centred below the crosshair) or sits over the shoulder of a lone Commander or single unit (3.5 to 5 m). The other members keep formation around it (Dwarf Small and all Medium groups in triangles, other Small groups in squares, a lone Large Unit or Commander just itself). You cannot possess or switch to a member. If a member is lost the survivors re-form, so a group of 3 Small becomes a triangle; the group keeps its slot.

Gamepad (Xbox layout): left stick move, right stick look, A jump, B crouch, X smart order at the reticle (press, drag, release like RT), Y follow the Commander, LB / RB previous / next group (a carousel that wraps), D-pad Up attack-move (press, drag, release), D-pad Left stop, D-pad Right select all, Menu (Start) starts the match from the builder and opens or closes the match menu in a match.

Tactical on a gamepad: tap LT for the tactical view or hold it to peek, as for Q. Click L3 for the selection wheel, point the right stick at a group or All, A toggles it, B closes; letting the stick go keeps what was lit, and nothing else responds while the wheel is open. RT is the contextual order: press on the target, turn the view or move the reticle to set facing, release to give it; B cancels. R3 recentres. In the tactical view the right stick's left and right turns the view and up and down moves a reticle, because the screen centre is always your own group. The on-screen hints follow whichever device was used last.

The menus and the team builder work with mouse, keyboard and gamepad (D-pad or stick to move, A to press, B one screen back; Menu starts the match from the builder).

### Match menu

Resume, Controls (the keys, or the buttons if a gamepad was used last), Back to team builder and Exit. The last two ask first. The match keeps running behind it and your groups carry on, but you do not: opening it lets go of the attack button, a held order and movement. Esc and controller B go back one step, which on the menu itself resumes; controller Menu closes it from anywhere. The tactical view is still there afterwards if you had tapped it on, but not if you were only peeking.

### Placing groups

Ordered groups stand in a line abreast in their left-to-right order, a second row behind when the line passes 20 m. Without a drag each faces the way it walks. A preview shows every member's spot, the facing and the route: green solid `OK`, amber dashed `!` (moved up to 3 m, or slow ground), red crossed `X`. If any group cannot fit, nobody moves and earlier orders stay.

## Battlefield

Each match is played on a 200 x 200 m map: rolling hills, ponds or a river, dirt road, boulders, pines, ruins, fences, brush and rubble. The first match after New game uses the map previewed there; a rematch from the builder gets a new one. The seed is shown top right. The team starts at one end, the placeholder enemy blocks stand at the other.

- Hills can be walked up everywhere. They hide units and block shots. They give no combat bonus.
- Water, brush and rubble halve walking speed, the controlled unit's too. A group moves at its slowest member's speed.
- Boulders, pines, ruin walls, arch pillars and fences block movement. Units ordered or following walk round them.
- Units fire only at what they can see. A blocked leader that may move goes until it can see; blocked members hold fire in formation.
- Fences block sight and shots only up to their own 120 cm height.
- Invisible walls stop units at the map edge.

No person has judged the look, the feel or the fairness of these maps. They are not mirrored or balanced.

## Test enemies

Ten red blocks stand in for an opponent. Each has one of four states. They have no tactics.

| State | Moves | Fights |
| --- | --- | --- |
| Stopped | No | No |
| Stopped, fighting | No | Shoots the nearest unit in range and sight |
| Moving | Patrols side to side, up to 7.5 m each way; neighbours in the way can cut it short | No |
| Moving, fighting | Walks toward the nearest unit and stops to shoot | Yes |

The picker beside Start match chooses one state for all of them, or Mixed, which deals the four in turn. Range is 10 m, a shot does 4 damage every 1.5 s and a moving block walks at 3 m/s (starting values, in Project Settings > Game > Skirmish Team Rules).

## Team creation

The model is chess-like: both players get the same budget and fixed stat presets, so results should come from positioning, movement and coordination, not from build tricks.

### Why a selection holds several characters

The player commands tactical selections, not individual characters. A Small Group (3 Berserkers in a triangle for Dwarves, 4 characters in a square for other armies) or Medium Group (3, triangle) is seen from behind and moved as one formation; the player never possesses or switches between its members. A Large Unit and the Commander are single characters. A team therefore has up to 8 *command slots* (controllable selections) but a varying number of characters (8 to 29). Each character has its own HP; a group shares nothing and, when it loses a member, keeps its command slot (survivors will later close the gaps).

### Rules

- 1,200 points and 8 command slots per player (both configurable).
- Exactly 1 Commander (mandatory, occupies a slot) plus up to 7 groups or units.
- Every army starts with its Commander already selected. It counts against the budget and slots (150 points, 1 slot), leaving 1,050 points and 7 slots. In the sandbox builder it can still be removed, like any selection.
- Every selection costs 150 points and uses 1 slot. A selection holds one size only: no mixed groups.
- The Commander is the only Medium character outside a group, and cannot be added as an ordinary Medium.
- Incomplete teams are allowed while editing. A team is ready for competitive play only with exactly 1 Commander, every slot filled and the whole budget spent (compared with the configured values, 8 and 1,200 by default).

| Selection | Characters | Size | Cost | Slots | Ranged | Melee | Defense | Speed | HP each |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Small Group | 3 for Dwarves, 4 otherwise | S | 150 | 1 | 2 | 3 | 5 | 6.0 m/s | 12 |
| Medium Group | 3 | M | 150 | 1 | 3 | 4 | 12 | 4.5 m/s | 18 |
| Large Unit | 1 | L | 150 | 1 | 8 | 12 | 18 | 3.0 m/s | 54 |
| Commander | 1 | M | 150 | 1 | 8 | 12 | 18 | 4.5 m/s | 54 |

The Commander row is a placeholder (the Large Unit's numbers at Medium size and 4.5 m/s), editable now and the future home of hero customization. Combined starting stats: 4 Small = 48 HP, 3 Medium = 54 HP, 1 Large = 54 HP; ranged 8 / 9 / 8; melee 12 / 12 / 12. All values are provisional and unplayed.

The Dwarves field three full-size Berserkers per Small Group. Seven such groups plus the Commander give 22 characters. Example complete teams for the other armies (Commander + 7): Swarm 7 Small Groups (29 characters), Balanced 7 Medium Groups (22), Heavy 7 Large Units (8), Mixed 3S/2M/2L (21), Mobile 5S/1M/1L (25), Defensive 1S/2M/4L (15). Not part of this version: stat upgrades, hero customization, equipment, progression, random stats, abilities.

### Flow in the sandbox (temporary)

The builder spawns the characters in each selection together. Each selection occupies one controllable group slot.

1. The game, provisionally named **Fantasy Battles**, opens on a main menu: New game, Settings (nothing to set yet) and Exit (asks first).
   - New game shows the army choice (Dwarves, Orcs & Goblins or Elves; Dwarves first, remembered until the game closes), a minimap of the next map, its seed and a button that makes another map. Continue opens the builder; Back returns to the menu.
   - The army sets your emblem and portraits only. All armies share the rules, the team and the placeholder figures, and you stay blue against a red enemy. A Dwarf player faces the Orc skull; Orc and Elf players face the Dwarf axes.
2. The team builder opens with the Commander already in an empty team: the army's name, points and command slots, one row per selection type with the army's portrait, its stats and - and + buttons, BACK, the enemy picker and START MATCH. The arrows of the picker go round Stopped, Stopped fighting, Moving, Moving fighting and Mixed (the four in turn) for the [test enemies](superpowers/specs/2026-12-25-command-controls-design.md#test-enemies). A refused addition switches + off and says why. Keys 1-4 add Small Group, Medium Group, Large Unit, Commander; Shift+1-4 remove; Backspace undoes; Esc goes back; Enter presses the focused button, which is START MATCH when the screen opens. Starting needs a Commander; competitive readiness is not required in the sandbox.
3. Start spawns each group in its formation, side by side in the start zone at the -X end, facing +X. You control the Commander.
4. Each character takes its size: body height Small x0.5, Medium x1.0, Large x1.5, walk speed and HP from its stats. Attacks use each size's damage and range settings; the Ranged, Melee and Defense ratings are stored but unused.
5. Back to team builder in the match menu (Esc) returns there with the same team. Keys 1-7 select the other groups and Tab returns to the Commander (up to 29 characters in 8 groups).
6. `-SandboxTeam=C1,S3,M2,L2` skips the menus and the builder (S Small Group, M Medium Group, L Large Unit, C Commander, each with a count). Without C it still spawns, for debugging: the first group is controlled and every group has a number.

Speed is stored in cm/s (6.0 m/s = 600). Values live in Project Settings > Game > Skirmish Team Rules (Config/DefaultGame.ini).

## Open design questions

The first match rules are being drafted in [game rules](game-rules.md).

- How do combat numbers use Attack, Defense and HP? (Team building and stats are defined above.)
- What winning conditions come after destroying the enemy Team ([game rules](game-rules.md#5-objective-and-victory))?
- Should multiplayer be online, local, or both? How many players per match?
- What does losing the Commander cost? It does not end the match; today control passes on, as a placeholder.

These decisions can be made after the movement sandbox is playable.
