# Squad engagement and orders to the controlled squad: design

Status: **design approved in outline by the owner (2026-12-29), written spec awaiting review**. Nothing here is built. Lines marked *(call)* were filled in by the agent. "Squad" means a Group.

## Intent

- A squad fights as one: if any of its figures can engage, the whole squad does.
- Defend is disciplined and reacts to a near zone. Attack is aggressive and reacts to all the squad sees.
- The order keys also command the squad the player controls, the Commander included.

## Owner's decisions

| Question | Decision |
| --- | --- |
| Guard zone of a melee squad | Half its own sight distance |
| Placing an order | Press E, C or V, then click. Same for selected squads and the controlled one |
| WASD during an order | Cancels the journey, keeps the stance, which restarts where the squad stops |
| A defender shot from outside its zone | Holds its ground |

## Approach

One squad decision in the order code, with Attack as a new order kind beside Defend. Rejected: widening each figure's own checks (figures could still split over several enemies), and a stance stored beside the order (order and stance could disagree, the reason stances were dropped on 2026-12-25).

## Engagement

| Order | Melee squad (no Range) | Squad with Range |
| --- | --- | --- |
| **Defend** | Leaves its spot for an enemy within half its sight distance, then returns | Shoots within weapon range and never leaves its spot |
| **Attack** (new) | Leaves its spot for an enemy within its full sight distance, then returns | Same distance; a squad that prefers shooting closes only until it can shoot, others walk in |

- **Zone.** Measured from the squad's post, not from where a chase has taken it: an enemy is inside when any of its figures is within the distance of any of the squad's formation spots. Weapon range is measured from the figures themselves, as the battle does now.
- **Visible enemies only.** The enemy must be seen by the Team, as now.
- **One target.** The squad picks one enemy squad and all figures go for it. Order of preference: the ordered or picked enemy, the current target while it still qualifies, the nearest with a clear line, the nearest.
- **End of a chase.** When the target dies, is lost from sight or leaves the zone, the squad takes another in the zone or returns to its post.
- **Clear lines.** One figure with a clear shot is enough for the squad to strike at full damage, as now. A figure without a clear line does not visibly shoot.
- **Hold fire** stops both stances from engaging, as now. An enemy that reaches a squad is still fought.
- **Attack-move** keeps its distances on the march (weapon range for shooters, sight for melee), but any figure's sighting counts, not only the lead figure's.
- **How attacks end.** An attack-move and an attack on a named enemy end in Attack, not Defend *(call)*. If the named enemy is lost from sight, the squad attack-moves to where it was last seen *(call)*. Move and Scout still end in Defend.
- Follow, bodyguards and Scout otherwise keep their behaviour.
- Both sides use these rules, the computer opponent included.

This replaces the decision of 2026-12-27 that a melee defender engages at its full sight distance. That behaviour becomes Attack. Because attack orders end in Attack, the fault reported then (melee squads standing idle after an attack order) does not return.

## Who receives an order

The selected squads. With none selected, the squad the player controls. While arranging, a selection is still required.

| Input | For the controlled squad |
| --- | --- |
| E, C, V | Placed as below |
| Right click | Ground: move there. Enemy: attack it. Friendly squad: follow it *(call)* |
| X | Stops, and puts the squad back in the player's hands *(call)* |
| F | Follows the Commander; refused with a notice for the Commander itself *(call)* |
| H | Hold fire, as now |

## Placing an order

1. E, C or V arms the order and shows the existing placement preview.
2. Left click places it. Dragging before letting go sets the facing.
3. Right click or Esc cancels, and gives no other order.

- **Same key again while armed:** E gives Attack and C gives Defend, each squad where it stands. V cancels. There is no time limit.
- Another of the three keys changes the armed order. Number keys change who receives it.
- While armed, left click does not pick an enemy, select or start a box.
- A refused spot shows the reason and stays armed.
- Switching control or opening the match menu disarms.
- Right click as an order, and the gamepad buttons, keep press, drag, release *(call)*.

## Controlled squad: in hand or under orders

| State | Behaviour |
| --- | --- |
| **In hand** (start of a match, on taking control, after X) | As today: only WASD moves it. Figures shoot and fight back, but none leaves the formation |
| **Under orders** (after any order that moves it or sets a stance) | It carries out the order by itself. The camera follows and the player can look around freely |

- **WASD** takes over at once. A Move, Scout or Follow in progress becomes Defend; an attack becomes Attack. Half a second after the last movement input *(call)*, the stance restarts with its post where the squad now stands.
- Jump and crouch do nothing under orders *(call)*.
- **Leaving a squad under orders** keeps its order *(call)*. Leaving one in hand gives it Defend, or the attack on its picked enemy, as today.
- **Taking control** still drops the squad's order and puts it in hand, as today.
- If the lead figure falls, the next one takes up the same state and order.

## Where it goes

| Part | Change |
| --- | --- |
| `Orders/GroupOrders` | New kind `Attack`, added last so existing values keep their numbers |
| `Orders/GroupCommandComponent` | The zone and target of each squad; accepts orders for the controlled squad; in hand or under orders. It is already over 500 lines, so choosing the squad's target gets its own file in `Orders/` |
| `Characters/SkirmishAttackComponent` | Goes for the target it is given instead of choosing one |
| `Player/SkirmishOrderInputComponent` | Arming, confirming, cancelling, same key again |
| `Player/SkirmishSelectionComponent` | Recipients fall back to the controlled squad; leaving keeps the order |
| `Game/SkirmishController` | Bindings; movement input takes over |
| `Match/SkirmishRequests`, `Match/SkirmishSideView` | The new kind, a request for taking over, and the state sent back |
| `UI/` | Attack state on card, marker and order button; order buttons for the controlled squad; key guide and hints |

The sandbox can already leave a possessed figure to act alone (`SetReleased`, `IsHandDriven`). Under orders reuses that. The sandbox's own Tab release stays as it is.

The guard zone fraction (0.5) is a field in Army Rules, so it can be tuned without a build.

## Two players

This is the main risk. The guest's controlled figure uses predicted movement, and today the host refuses orders for a controlled squad. Now:

- The guest asks for the order; the host accepts it for that player's own controlled squad, then walks it.
- The guest's WASD sends a take-over request. The host stops the order, and the guest's movement counts again.
- The host's checks on goals, targets and sides apply unchanged.

If host-driven movement of a possessed figure stutters on the guest, report it before working around it.

## Checks

Automated, first failing and then passing:

- Melee Defend ignores an enemy between half and full sight, engages inside half, and returns.
- Attack engages at full sight and returns.
- Only a rear figure qualifies: the whole squad engages the same target.
- Ranged Defend shoots in range, does not move, and ignores a seen enemy out of range.
- A defender shot from outside its zone stays.
- Attack-move and attack on an enemy end in Attack.
- E twice gives Attack in place; E then click gives an attack-move; Esc and right click cancel.
- With none selected, orders reach the controlled squad and the Commander; with some selected, only those.
- WASD cancels the journey, keeps the stance and moves its post.
- Leaving keeps the order; losing the lead figure keeps it.
- A guest can order its controlled squad and take over again; it cannot order the other side's.

Then the full `scripts/ue test`, a build with `-DisableAdaptiveUnity`, the two-player run, and a manual play check by the owner. Existing tests that expect full-sight Defend, or Defend after an attack, are changed on purpose and listed in the report.

## Out of scope

- A new gamepad scheme.
- Queued orders.
- New tactics for the computer opponent. Its attacks now end in Attack, so its matches should be watched for changes in behaviour.
- Balance changes other than the guard zone.

## Documents to update when built

`game-design.md` (controls and orders), `game-rules.md` (Defend), `architecture.md`, `code-map.md`, `decisions.md` and `current-state.md`.
