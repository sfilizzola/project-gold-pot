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

## Team creation (rules implemented, no UI yet)

The model is chess-like: both players get the same budget and every character of a size has identical stats, so results should come from positioning, movement and coordination, not from build tricks.

Each player has 1,200 points (configurable). Sizes can be mixed freely, unused points are allowed. The maximum per size is derived (budget / cost, rounded down), not stored.

| Size | Cost | Max per team | Ranged | Melee | Defense | Speed | HP |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Small | 50 | 24 | 2 | 3 | 5 | 6.0 m/s | 12 |
| Medium | 100 | 12 | 4 | 6 | 12 | 4.5 m/s | 27 |
| Large | 200 | 6 | 8 | 12 | 18 | 3.0 m/s | 54 |

These are starting values for balancing. They have not been validated through play. Not part of this version: stat upgrades or custom allocation, equipment, progression, random stats, a team creation UI, combat resolution. Combat will have to define how Defense reduces Ranged and Melee damage, and what the attack numbers mean (damage per hit, rate of fire, range); none of that is decided.

Speed is stored in Unreal's unit, cm/s (6.0 m/s = 600). The values live in Project Settings > Game > Skirmish Team Rules and are saved to Config/DefaultGame.ini.

## Open design questions

- What orders should unselected units accept, and how should they execute them?
- How do combat numbers use Attack, Defense and HP? (Team building and stats are defined above.)
- What are the match objectives and victory conditions?
- Should multiplayer be online, local, or both? How many players per match?
- How should switching interact with orders already in progress?

These decisions can be made after the movement sandbox is playable.
