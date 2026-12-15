# Game design

## Direction

A third-person tactical skirmish game. Each player controls one small squad and can switch the directly controlled unit. The intended experience combines an over-the-shoulder perspective with the ability to issue tactical orders to other squad members.

Opposing players build squads using the same points budget. Matches take place in an arena. The reference is tabletop skirmish play with a small number of units and meaningful positioning. The setting and visual theme remain undecided.

## First playable milestone

- Spawn four simple dummies in a sandbox.
- Move the selected dummy using keyboard and mouse.
- Switch directly among the four dummies or cycle to the next one.
- Leave unselected dummies in place.

## Controls (implemented)

| Key | Action |
| --- | --- |
| WASD, mouse | Move, look |
| Space / Left Ctrl (hold) | Jump / crouch |
| 1-4, Tab | Switch dummy |
| Z / X / C / F | Idle / Defend / Attack / Follow for the command group |
| Shift + 1-4 | Add or remove a dummy from the command group |
| G | Send the command group to the point under the crosshair |

Gamepad: A jump, B crouch, X move order.

## Open design questions

- What orders should unselected units accept, and how should they execute them?
- How should points, unit roles and squad composition work?
- What are the match objectives and victory conditions?
- Should multiplayer be online, local, or both? How many players per match?
- How should switching interact with orders already in progress?

These decisions can be made after the movement sandbox is playable.
