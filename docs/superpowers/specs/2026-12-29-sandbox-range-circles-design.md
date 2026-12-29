# Sandbox range circles

Debug circles on the ground showing how far a unit sees and how far its weapon reaches. Unit sandbox only. Approved by the owner on 2026-12-29; not yet built.

## What is drawn

Each living figure has two circles, and each Group shows one outline per kind: the parts of a figure's circle that lie inside another figure's circle of the same Group and kind are left out.

| Circle | Colour | Distance |
| --- | --- | --- |
| View | Cyan | Open-ground spotting distance: `SkirmishSpotCm` with no trees and no higher ground |
| Weapon | Orange | `SkirmishRangeCm` for a unit that shoots (Range and Ranged above 0), otherwise the contact distance (1.5 m) |

The game measures between body edges, so a circle's radius is that distance plus the figure's own body radius (`SkirmishBodyRadiusCm`). An enemy is in reach when the edge of its body touches the circle.

Your circles are solid lines and enemy circles are dashed, in the same two colours. They follow the ground, as the order routes do, and show through walls and hills.

## Keys

| Key | Circles shown |
| --- | --- |
| U | Your unit |
| I | All enemy Groups |
| O | Yours and all enemy Groups |
| P | None |

The keys work only in a sandbox fight, the held start included. Each shows a short notice. They are listed in the sandbox key guide. There is no gamepad binding.

A new fight starts with your unit's circles on. Restarting with R keeps the current choice.

I and O include Hidden enemies, so they give away where those stand. Only your screen changes: the enemies stay Hidden, and G still decides whether their figures are drawn.

## What the circles do not show

- Trees around or in front of a target take 66% off the spotting distance.
- Higher ground adds 25% to it.
- Walls, rocks and hills block sight and shots.

So an enemy inside a circle can still be unseen or out of shot. The course is 50 m wide and each Sight point is 16 m, so large view circles run past its edges.

## Code

No new files.

| Part | Job |
| --- | --- |
| `Sandbox/SandboxTestComponent` | Holds the choice and returns the circles to draw: centre, view and weapon radius, side and Group for each figure |
| `UI/SkirmishHUD` | Draws them |
| `Game/SkirmishController` | Binds U, I, O and P |
| `Player/SkirmishGamepadComponent` | Adds the keys to the sandbox hint text |

A figure that dies drops out of the list. Outside a sandbox fight the list is empty.

## Checks

- Tests in `Sandbox/Tests/`: the default choice, each key, R keeping the choice, keys ignored outside a sandbox fight, and the radii for a unit that shoots and one that does not.
- `scripts/ue build`, the full `scripts/ue test`, and the build with `-DisableAdaptiveUnity`.
- A screenshot of a sandbox fight, to check the colours, the dashes and the merged outline.

When built, add the keys to the sandbox table in [game design](../../game-design.md#sandbox) and record the result in [current state](../../current-state.md).
