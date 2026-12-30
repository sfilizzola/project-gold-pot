# Game design

## Direction

A third-person tactical skirmish game. Each player controls one small squad and can switch the directly controlled unit. The intended experience combines an over-the-shoulder perspective with the ability to issue tactical orders to other squad members.

Opposing players build squads using the same points budget. Matches take place on a generated battlefield (see below). The reference is tabletop skirmish play with a small number of units and meaningful positioning. See [art direction](art-direction.md) for the low-poly fantasy concept. The specific setting remains open.

## First playable milestone

- Spawn four simple characters in a sandbox.
- Move the selected character using keyboard and mouse.
- Switch directly among the four characters or cycle to the next one.
- Leave unselected characters in place.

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
| Left click (action view) | Places a waiting order. With none waiting it does nothing |
| Right click | Quick order: ground moves, a visible enemy is attacked, a friendly group is followed (hold and turn for the facing). It goes to the selected groups, or with none selected to the group you control. With an order waiting it puts that away |
| T / E / V, then the same key or left click | Move / attack-move / scout: the first press makes the order wait and shows its preview; press the same key again or left click to place it (hold and turn or drag for the facing). Another of the three switches the waiting order. `E` on a visible enemy attacks that group |
| C | Charge, at once: the selected groups, or with none the one you control, go after the nearest enemy Group your Team sees. With none seen they wait, and a notice says so |
| X | Selected groups: stop and defend where each stands. With none selected, the group you control stops and is in hand |
| F | Follow the Commander. Refused with a notice if only the Commander would get it |
| H | Hold fire on or off, with a notice, for the selected groups (all hold if any of them was firing), or with none selected for the group you control. It is a toggle, not an order: the selection stays. An attack, an attack-move, an attack on an enemy or a charge also switches it off for the groups ordered |
| Shift + 1-7 | Add or remove a group from the recipients |
| 0 | Select all groups but the Commander and the one you control |
| Esc | Put away an armed order or drop a drag in progress, else clear the recipients, else open the [match menu](#match-menu) |
| Left click / drag (tactical view) | With no order waiting: select a friendly group / box-select. Shift toggles a click and adds a box. Empty ground clears; an enemy does nothing |
| Placing an order | Right click (no order waiting), or the same key again or left click once `T`, `E` or `V` is waiting: press on the spot under the crosshair (action view) or cursor (tactical), drag or turn to set the facing, release to give the order. A waiting order shows its preview, survives `Q` and number keys that change the recipients, and stays waiting if the spot is refused; right click, `Esc`, `C`, `X`, `F`, `H`, a pad order, losing every selected Group it was waiting for, taking control of another group or opening the match menu puts it away. While it waits, the left button selects and drags nothing. `T` and `V` aimed at an enemy or a friendly group, and `E` at a friendly one, go to the ground where it stands |
| Esc (menus, builder) | One screen back; on the main menu it does nothing |

A Group must stand still to strike. Ordered to attack, a Group whose Ranged is at least its Melee stops within its range and shoots; one with higher Melee walks in. A Group that an enemy reaches fights it in melee. With a picked target out of reach it strikes others. Groups following the Commander join whoever the Commander strikes within 8 m of it. A following or attack-moving Group that is reached stops until the enemy dies or leaves. Hold fire stops shooting, not fighting back when reached.

You see an enemy only while one of your Groups can see it, as the [rules](game-rules.md) set out; the enemy is bound the same way. An unseen enemy is not drawn, has no dot or bar, and cannot be picked or shot. An attack on an enemy that goes out of sight becomes an attack-move to where it was last seen, which ends in Attack. A notice says when each enemy Group is first seen.

A Group fights as one: it picks one enemy Group its Team sees, and if any member can act on it they all do. On **Defend** a Group with a range shoots what comes in range without leaving its post, and a melee Group goes after an enemy within half its own sight distance of its post. On **Attack** every Group leaves its post for an enemy within its sight distance, or its range if longer. Either breaks off once the enemy is 2 m beyond that distance, never while in melee contact, and then walks back. Hold fire stops both from engaging on their own. An attack-move turns a shooting Group aside for an enemy within range and a melee Group for one within its sight.

A **Charge** goes for the nearest enemy Group the Team sees, at any distance, then the next; it has no post and does not walk back. It keeps its target until that Group is destroyed, Hidden or cannot be reached, but an enemy that reaches it in melee takes over, even one it had given up on as unreachable, so a charge can be intercepted. A shooting Group stops once it can shoot; the others close to melee. With no enemy seen it stands, and sets off when one appears; it does not search. Hold fire switched on during a charge makes it stand until switched off. It lasts until another order replaces it, and the computer opponent does not use it.

Selecting a group alone shows no placement preview. Arm a ground order or hold the placement button to see a flag at the centre of each formation, along with figure circles, facing and placement warnings. A planted flag carries the group colour and number (C for the Commander). It disappears when the group stops within 2 m of its assigned spot and returns if the group leaves while keeping the order. An attack on a specific enemy keeps the enemy marker instead.

The command line follows the terrain for three seconds and fades out over half a second. Orders placed while arranging show their lines again at match start. Selecting a group or changing the camera does not restart the timer.

The controlled group is either **in hand** or carrying out an order. In hand it moves only on your movement keys and never leaves formation to chase. It takes orders while no other group is selected, the Commander included. Under an order it acts by itself. Jump and crouch do nothing until it is back in hand. Moving it cancels Move, Scout, Follow or Charge and puts it in hand. A direction already held when an order is given does not count; let go and press again. Moving it on Defend or Attack (including an attack-move or an attack on an enemy, which become Attack) keeps the order and takes it up again where you stop, 0.5 s after your last input. Switching into a group keeps its order, and switching away leaves it running. A group you leave in hand defends where it is, and is in hand again when you return.

A match starts with you as the Commander, in hand, which is never selected: 0, click and box skip it. If the group you control is wiped out, control returns to the Commander, or with the Commander gone to the next living group. The selection clears after every order, C, X and F included (H is a toggle and keeps it); it also clears on Esc and when control changes, and stays when an order is refused. A group has one order at a time, and a new one replaces it. A move ends in Defend; an attack-move (which stops to fight what it meets) or an attack on a named enemy ends in Attack. A group told to follow a named group stays with it, even while you control that group, and defends where it is if that group is wiped out. Every group but the Commander's starts a match following the Commander; a squad without one (a debug team) starts on Defend and F does nothing. A following group shoots what comes in range while it stands. It leaves its spot to fight only to join the Commander's attack (above), and never when it follows a named group. Losing the leader means Defend. A scouting group moves at its normal speed without firing; when it is first of your Team to see an enemy, or is hit, it records a sighting, a notice says which group saw the enemy, and it goes back to the order it had before (a follower rejoins its leader, a defender returns to its post), and if it arrives with no contact it defends there. A charging group sent to scout does not charge again on contact: it defends where it is. V sends a scout. Recipients show a ring underfoot and `> <` round their order; the controlled group shows a diamond.

The screen shows what each Group is doing and why.

- **Cards**, top left, one per Group by number, the Commander first: portrait, role icon, number and name, health bar, distance, order icon and a state line. The state is "Fighting X", "Shooting X", "Under attack", "Moving", "In hand" (the group you control, with no order running) or the order, then one thing that helps or hurts: attacked from behind, flanked, attacking from behind, flanking, high ground or in cover. "Under fire", "Hold fire" and "Concealed" plates stand beside the card. The group you control shows no distance, and no order icon while in hand. A lost Group keeps its card, grayed.
- **Alerts**, top centre, three at most for 8 s each: a fight starting on a Group you are not controlling, a flank or rear attack, a Group wiped out, an enemy Group destroyed or first seen. **Z** looks at the latest.
- **Enemy seen**, top right: name, role and health of each enemy Group in view.
- **Forecast**, under it while you aim at a seen enemy, with a dashed line between the two: you win or lose ("barely" under a quarter of full health), both fall or cannot hurt it, and the reasons. It is one on one and gives no time or damage figures.
- **Order buttons**, bottom right, always in a match, are the order menu: `T` Move, `E` Attack-move, `V` Scout, `C` Charge, `X` Stop, `F` Follow, `H` Hold fire. The line above them says who the next order is for: `ORDERS FOR: YOUR GROUP (name)` with nothing selected, else the number and name, the numbers, or `ALL GROUPS`; while an order waits it names it and says how to place or cancel it, and the other buttons dim. A button is lit when all the Groups concerned have that order (an attack on an enemy and Attack light `E`; Defend lights none) or while that order waits. While your Group is in hand with no order to take up again, `X` is greyed; an Attack paused by your movement keeps `E` lit, with `X` offered. `F` is greyed when only the Commander would get it. A pad shows its own buttons; Move, Scout and Charge have none.
- **Minimap**, bottom left, with Group numbers, over a light gray where none of your Groups has looked yet; a hill or wall keeps the ground behind it gray until you go round, and seen ground stays clear for the match.
- **Keys**: the guide and map seed are open at first. **K** closes or opens them, and once closed they stay closed until you quit.
- **In the world**: a role icon on a blue or red plate, the Group number or enemy name and a health bar over heads (beyond 40 m your own show the number only). A plate with number and order icon stands where each Group is bound, joined to it by its route. A Group off the screen gets an arrow with its number, red with `!` under fire. A sighting stays 5 s: `! Enemy` where a scout saw the enemy; `?` marks where an enemy was last seen. A follower attacking along with the Commander has a plate with the attack icon on that enemy.

You control a whole group, not a character: the third-person camera follows the centre of the group (6 to 9 m back, centred below the crosshair) or sits over the shoulder of a lone Commander or single unit (3.5 to 5 m). The other members keep formation around it (a pair, a triangle or a square for two to four figures; a Brute or Commander just itself). You cannot possess or switch to a member. If a member is lost the survivors re-form, so a square of four becomes a triangle; the group keeps its slot.

Gamepad (Xbox layout): left stick move, right stick look, A jump, B crouch, X smart order at the reticle (press, drag, release like RT), Y follow the Commander, LB / RB previous / next group (a carousel that wraps), D-pad Up attack-move (press, drag, release), D-pad Left stop (in hand for your own group), D-pad Right select all, Menu (Start) starts the match from the builder and opens or closes the match menu in a match.

Tactical on a gamepad: tap LT for the tactical view or hold it to peek, as for Q. Click L3 for the selection wheel, point the right stick at a group or All, A toggles it, B closes; letting the stick go keeps what was lit, and nothing else responds while the wheel is open. RT is the contextual order: press on the target, turn the view or move the reticle to set facing, release to give it; B cancels it, or an order armed from the keyboard. The pad's order buttons go to the group you control when none is selected, and nothing on the pad arms an order. R3 recentres. In the tactical view the right stick's left and right turns the view and up and down moves a reticle, because the screen centre is always your own group. The on-screen hints follow whichever device was used last.

The menus and the team builder work with mouse, keyboard and gamepad (D-pad or stick to move, A to press, B one screen back; Menu starts the match from the builder).

The [command controls design](superpowers/specs/2026-12-25-command-controls-design.md) left these open; the owner has not confirmed them: bodyguards stop once the enemy is more than 8 m from the Commander; a bodyguard that finds no way to attack an enemy leaves it alone for 10 s.

### Match menu

Resume, Controls (the keys, or the buttons if a gamepad was used last), Give up, Back to team builder and Exit. The last three ask first. Giving up is a Defeat. The match keeps running behind it and your groups carry on, but you do not: opening it lets go of the attack button, a held order and movement. Esc and controller B go back one step, which on the menu itself resumes; controller Menu closes it from anywhere. The tactical view is still there afterwards if you had tapped it on, but not if you were only peeking.

### Placing groups

Ordered groups stand in a line abreast in their left-to-right order, a second row behind when the line passes 20 m. Without a drag each faces the way it walks. A preview shows every member's spot, the facing and the route: green solid `OK`, amber dashed `!` (moved up to 3 m, or slow ground), red crossed `X`. If any group cannot fit, nobody moves and earlier orders stay.

## Battlefield

Each match is played on a 200 x 200 m map: rolling hills, ponds or a river, dirt road, boulders, pines, ruins, fences, brush and rubble. The first match after New game uses the map previewed there; later matches get a new one. The seed is shown top right. Your Team starts at one end, the enemy Team at the other.

- Hills can be walked up everywhere. They hide units and block shots. Attacking from 1.5 m or more above the target does more damage.
- Water, brush, rubble and forest halve walking speed, the controlled unit's too. A Brute is slowed by water only. Trees never conceal a Brute, but still provide ranged cover. A group moves at its slowest member's speed.
- Boulders, pines, ruin walls, arch pillars and fences block movement. Units ordered or following walk round them. A pine on the line of a shot, or close to the target, cuts its damage but does not stop it.
- Units fire only at what they can see. A blocked Group that may move goes until it can see; blocked figures hold fire in formation.
- Fences block sight and shots only up to their own 120 cm height.
- Invisible walls stop units at the map edge.
- A light haze turns the far side of the map pale blue; within 40 m of the camera there is none. Thin mist drifts over ponds and rivers. Both are only looks: they change nothing about sight, range or movement.

No person has judged the look, the feel or the fairness of these maps. They are not mirrored or balanced.

## The enemy

The enemy is a random Team of a random Army each match, played by the computer opponent ([design](superpowers/specs/2026-12-28-computer-opponent-design.md)). It sets off at once by one of three routes picked by the map's seed, its Guards (else Warriors) in front and its shooters behind. When one of its Groups is fighting or being shot, the whole Team goes there and stays until that fight is over. It hunts for you where it last saw you, then across the map.

It is deliberately simple: it can be baited with one fast Group, walks into shooters blind, attacks good ground head-on, and plans its paths without your standing Characters as obstacles. The unit sandbox does not use it.

## Teams and fighting

The rules, numbers and Unit types are in [game rules](game-rules.md) and Project Settings > Game > Army Rules.

### Changing the balance

No build is needed. Open Edit > Project Settings > Game > Army Rules, change a number and start a new match. The values are saved in `Config/DefaultGame.ini` and from then on win over the starting ones in the code. A packaged game keeps the values it was packaged with, and two players need the same ones. A bad value is named in the Output Log.

| To change | Look under |
| --- | --- |
| One unit's ratings or price | Armies > the Army > Units |
| What a rating means for everybody | Field > Speed Cm, Combat > Seconds Between Blows, Sight > Sight and Range Metres Per Point |
| A strength, weakness or advantage | Special Rules |

A special rule is a row: who has it (Army, Role, Unit; "Any" or None for all), against whom and with which attack (damage only), the effect and the amount. For example, to have every Commander make friendly Groups within 10 m strike a quarter more often:

| Role | Effect | Amount | Nearby Metres |
| --- | --- | --- | --- |
| Commander | Rate of fire | 25 | 10 |

Amounts are percent, or centimetres for Sight and Range per point. Rows with the same effect add up. A new kind of effect needs code; a new row does not.

### Flow in the sandbox

1. The game, provisionally named **Fantasy Battles**, opens on a main menu: New game, [Sandbox](#sandbox), Settings (nothing to set yet) and Exit (asks first). New game shows the Army choice (Dwarves, Orcs & Goblins and Elves; Dwarves first, remembered until the game closes), a minimap of the next map, its seed and a button that makes another map. Dwarves and Orcs & Goblins offer all non-Elite roles; Elves currently offer Commander, Warriors, Archers, Marksmen and Pathfinders (Guards, Riders and Brute wait on their models).
2. The builder lists the Army's Unit types with their price and stats. The Commander is there and cannot be added or removed; the points shown are those left for the rest. Keys 1-9 add the first nine rows, Shift removes, Backspace undoes, Esc goes back and Enter presses START MATCH when the screen opens. Points may be left unspent.
3. START MATCH opens [arranging](#arranging): both Teams are on the map, nothing moves, and only your own side is shown. A second START begins the match. You control the Commander, and the other Groups follow it unless you gave them another first order.
4. The match ends on a Victory, Defeat or Draw screen with Rematch (same Team, new enemy and map, then arranging again with your layout kept) and Main menu.
5. `-SandboxTeam=Elves:Marksmen,Guards` skips the menus and arranging with that Team, and `-SandboxEnemyTeam=` sets the enemy's.

### Arranging

The camera looks straight down on your start area, outlined on the ground; the enemy's end is up. The area is generated like the rest of the map, so it may hold hills, water, rocks and trees. The screen names the enemy's Army and nothing else about them.

| Input | Action |
| --- | --- |
| Left drag on a Group | Move it. Released outside the area, on another Group or on a solid object, it goes back with a notice |
| Right drag on a Group | Turn it |
| Right click, T, E, V, C, F, X | Give a first order to the selected Groups as in a match; it is carried out once the match starts. With none selected no order is given |
| H | Hold fire on or off, for the selected Groups or else the one you control |
| Left click, box, 1-7, 0 | Select, as in the tactical view |
| Wheel, WASD | Zoom and pan |
| Enter or START, Menu on a gamepad | Begin the match |
| Esc or Back | Back to the builder, keeping the map, the enemy and your layout |

A Group left without a first order stands where you put it until your Commander moves, strikes or is struck, then follows. You cannot switch control until the match starts. A Group among pines shows "Concealed" while you arrange. The minimap has no gray yet; it comes when the match starts, and in the sandbox when you press Enter. A gamepad can only start with the layout as it stands.

## Sandbox

A place to test one unit, reached from the main menu or by [launch flags](development-workflow.md#unit-sandbox-flags). It is separate from matches.

The setup screen picks your unit (any offered type or the Commander, with no Commander beside it), the enemy (army and type, or random and any), 1 to 3 enemy Groups, whether they move (no, patrol, advance), whether they attack, and whether you control the unit. Anything left on Random is rolled for each fight; "any" never picks a Commander, though one can be chosen.

The fight is on a fixed 50 x 50 m course: pines, a ruin wall in front of the middle enemy spot, a hill, a boulder, a fence, brush and a pond. You start at the south end and the enemy at the north.

- **Held start.** Nothing fights or moves on its own until Enter, so you can place your unit first.
- **Moving enemies.** Patrol walks 5 m to each side of its spot and steps out to fight what it sees within 8 m. Advance walks to where you stood when you pressed Enter, attacks what it sees, goes to where it last saw you, and stops there. Enemies that do not move never leave their spot. Enemies that do not attack never strike and never turn to you.

| Key | Action |
| --- | --- |
| Enter, or Menu on a gamepad | Start the fight |
| Tab | Release your unit to act on its own, or take it back. Released, you give it orders like any Group |
| G | Show Hidden enemies faded and tagged. Only your screen changes: they stay Hidden |
| U, I, O, P | Range circles: your unit (on at first), enemies, all, off. Cyan is how far it sees on open ground, orange how far its weapon reaches; the enemy's are dashed. Hidden enemies get them too |
| R | Restart the same fight from the spot you chose |

A panel shows the fight time and the last 12 blows (`12s  Berserkers → Orc Warriors  18  shot, side`). There is no Victory or Defeat screen. The match menu offers Restart test and Back to sandbox setup. The rule that reveals everyone after a quiet spell is off.

## Open design questions

The first match rules are being drafted in [game rules](game-rules.md).

- What winning conditions come after destroying the enemy Team ([game rules](game-rules.md#5-objective-and-victory))?
- Should multiplayer be online, local, or both? How many players per match?
- What does losing the Commander cost beyond losing the Group? It does not end the match; control passes on.

These decisions can be made after the movement sandbox is playable.
