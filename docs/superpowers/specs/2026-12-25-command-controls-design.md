# Commander-first controls: design

Status: **approved for planning** (2026-12-25). Lines marked *(call)* were filled in by the agent; the owner has not confirmed them.

## Intent

The player is a commander who also fights, leading one army against another (against a person or the computer). Today it is hard to control squads and give them orders while advancing through the map: Defend does not fight back, nothing means "advance and fight", there is no scouting order, and picking recipients takes chords.

The player should be able to leave a squad defending, send another scouting and push a third forward, without stopping and without losing track of any of them.

## Goals

- Every common order takes two presses: choose a squad, then a verb aimed at a place.
- Each squad holds one clear standing order and carries it out alone until told otherwise.
- The player can always see what each squad is doing, where it is, and whether it is under fire.
- The commander fights under the player's hands.

## Non-goals

- Networked PvP, a computer opponent that manoeuvres, fog of war, match objectives.
- Game rules, including what the Commander's death means. The owner deferred them (2026-12-25); carrying on after it is a placeholder.
- A gamepad redesign, and a remapping or settings screen.
- Units avoiding each other (existing known limit; see current-state.md).

## Anti-goals

- Orders that require stopping, pausing or slowing time. Time never slows.
- A squad that stands and takes fire because its order says nothing about shooting.
- Building it so that only one side or only a human could issue orders.

## Constraints

- Keyboard and mouse lead. Gamepad is adapted later.
- Everything about playability may change, including the earlier accepted design in controls-and-camera.md, which this replaces where they differ.
- PC first, Unreal 5.9, C++. Gameplay stays independent of theme.
- Keep the existing camera, placement preview, pathfinding and formations.

## Approaches

| | What | Trade-off |
| --- | --- | --- |
| A. Extend today's scheme | Keep Shift+number selection, add the missing orders | Least work; ordering stays slow and keys get crowded |
| **B. Commander first (chosen)** | Numbers select squads; verbs are aimed at places; taking over a squad is a second tap | Fast orders; most order code and HUD hints change |
| C. Command map | A high view to draw routes and launch plans | Strongest planning; the commander stands exposed with no pause. Could be added to B later |

The owner picked B.

## Who you control

- You start as the Commander. A match needs a Commander to start *(call; the sandbox currently allows none)*.
- The other squads are numbered 1 to 7 in team order. The Commander has no number *(call)*.
- **Tap a number:** select that squad. The first tap acts at once.
- **Double-tap a number** (within 0.3 s, tunable *(call)*): take direct control of that squad.
- **Tab:** return to the Commander *(call)*. Shift+Tab is dropped.
- While you control a squad it cannot be selected or ordered. Your Commander holds where you left them (Defend) and shoots back like any defending squad. They cannot be selected or ordered; 0, click and box skip them *(call)*.
- A squad you leave takes Defend where it stands, dropping its old order and queue. The exception: if you attacked an enemy in the last 3 s and it is still alive, the squad takes Attack target on it, then Defends where it ends up.
- If what you control is wiped out, control passes to the Commander, or if the Commander is dead, to the next living squad, as today.

## Inputs (match)

| Input | Does |
| --- | --- |
| WASD, mouse, Space, Left Ctrl, wheel, middle click | As today: move, look, jump, crouch, zoom, recentre |
| 1-7 | Select that squad only |
| Shift + 1-7 | Add or remove that squad |
| 0 | Select all squads |
| Esc | Cancel the order being aimed, else clear the selection, else open the menu |
| Right click | Smart order: ground = Move, enemy = Attack target, friendly squad = follow it |
| E | Attack-move |
| C | Defend there |
| X | Stop: defend where each squad stands now *(call)* |
| V | Scout |
| F | Follow me: always the Commander, even while you control another squad |
| H | Hold fire on/off |
| Shift + order | Queue after the current order |
| Left click | Your controlled unit or squad attacks |
| Q | Tap toggles the tactical view, hold peeks *(call)* |

Removed: Z (Idle), G (duplicate of right click), R (replaced by 0), the instant B exit.

**One gesture for every placed order** (right click, E, C, V): press anchors the destination at the crosshair (cursor in tactical view), dragging or turning sets the facing, release commits. The existing preview shows the spots.

The selection clears after every order, including X, F and H; holding Shift keeps it. It also clears on Esc or when control changes. With nothing selected, an order does nothing and says "Select a squad first".

## Orders

Each squad has exactly one order, plus an independent hold-fire switch.

| Order | Behaviour | Ends |
| --- | --- | --- |
| **Defend** | Hold the spot facing the set direction. Ranged members shoot any enemy in range and sight. Melee members strike enemies that come within 3 m of their spot, then return *(call: distance)* | Until replaced |
| **Move** | Go there without attacking at all; shooting starts on arrival | Arrival, then Defend there |
| **Attack-move** | Advance; on meeting an enemy in weapon range and sight (melee: within 8 m *(call)*), stop and fight, then resume | Arrival, then Defend there |
| **Attack target** | Close on that enemy and fight it | Target gone, then Defend where it ends up |
| **Scout** | Move there at the squad's normal speed without firing. On first enemy seen within 25 m *(call)*, or on taking damage, mark the enemy, go back to the order it had before scouting (a follower rejoins its leader, a defender returns to its post) | Arrival or contact; contact also drops the queue *(call)* |
| **Follow** | Trail the Commander or a named squad, shooting what comes in range from the formation spot. Groups following the Commander also attack whatever the Commander attacks, running to it if it is within 8 m of the Commander, then return | Until replaced; a lost leader means Defend |

- Groups start a match following the Commander, so advancing needs no orders. Idle no longer exists.
- Hold fire: the squad never attacks on its own, under any order, until switched off. It stays set when you take control; your left click still fires. With nothing selected, H toggles the squad you control *(call)*.
- Queue: up to four orders per squad *(call)*. Defend and Follow never finish, so nothing queues after them. An order without Shift replaces the whole queue. Markers show the chain.
- Unreachable destinations are refused as today, for all recipients at once.

## Fighting

- **Left click** fires toward the crosshair at the unit's attack interval; melee strikes in front. While you control them, your Commander does not attack on their own.
- In a squad you control, the lead unit attacks on your click and the other members shoot at will *(call)*.
- Left click in the tactical view keeps its current meaning: select and box-select. You cannot attack from there *(call)*.

## Feedback

The point is not losing squads as you advance.

- Each squad card shows its number, order, members left, distance from you, hold-fire state, and an "under fire" alert when it takes damage.
- Each destination has a world marker with the squad number and order icon; queued orders are joined by a line.
- Off-screen squads get an edge arrow with their number *(call)*.
- The minimap shows squads, destinations and scout sightings.
- A scout sighting raises a short notice and a marker that fades after a few seconds *(call)*.
- A controls sheet is reachable from the menu, and on-screen hints name the new keys.

## Menu

Esc with nothing to cancel opens an overlay with Resume, Controls, Back to team builder (asks first) and Exit (asks first). The match keeps running behind it.

## Test enemies

Today enemies are static blocks that never fire, so the orders cannot be judged. Each test enemy gets one of four states:

| State | Moves | Fights |
| --- | --- | --- |
| Stopped | No | No |
| Stopped, fighting | No | Fires at the nearest unit in range and sight |
| Moving | Patrols 15 m side to side around where it started *(call)* | No |
| Moving, fighting | Walks toward the nearest unit, stops in range and sight to fire | Yes |

A match holds a mix of all four by default; a launch flag or a project setting picks one state for every enemy *(call)*. They stay as blocks and have no tactics: a real computer opponent is separate work. Since enemies are always visible today, Scout is only a probe until fog of war exists.

## Gamepad meanwhile

Existing pad bindings keep working where a command maps directly; orders with no pad button are keyboard only until the pad is redesigned *(call)*.

## Left to the builder

Class and file layout, how orders are represented, icons and marker art within menu-style.md and hud-assets.md, exact tuning beyond the values above, and the order of the phases. Each phase should be playable and leave the build and tests passing.
