# Group engagement and orders to the Controlled group: design

Status: **grilled and ready for implementation planning (2026-12-29)**. Nothing here is built. Uses the glossary terms in `CONTEXT.md` (**Group**, **Team**, **Order**, **Controlled group**, **in hand**, **Recipients**, **Order preview**, **Command line**).

## Intent

- A **Group** fights as one: if any of its Characters qualifies, the whole Group engages the same target.
- **Defend** is disciplined and reacts to a near zone. **Attack** is aggressive and reacts to all the Group sees or reaches.
- All order inputs also command the **Controlled group** (including the Commander) when **Recipients** is empty.

## Owner's decisions

| Topic | Decision |
| --- | --- |
| Guard zone of a melee Group on Defend | Half its own Sight distance (Army Rules setting, default 0.5) |
| Attack zone & boundary | `max(Sight, Range)` (covers Marksmen whose Range > Sight), with a +2 m break-off margin; never breaks off while in melee contact |
| Sight rule for engagement | **Team sight** across Defend, Attack and Attack-move (removes the current discrepancy where Attack-move checks direct line of sight) |
| Defender shot from outside its zone | Holds its ground |
| Placing an Order | Press `E`, `C` or `V` to arm, then Left-click (drag to face). Same for Recipients and Controlled group |
| `E` + Left-click on a visible enemy | **Attack target** (chases and focuses that enemy Group); ground places **Attack-move** |
| Right-click with no Recipients | Smart Order for the Controlled group (ground = Move, enemy = Attack target, friendly = Follow) |
| Controlled group: in hand vs Order | **In hand** is its own state, separate from **Defend**; a Group in hand moves only on WASD |
| Switching control into a Group | Keeps the Group's current **Order** until WASD, `X`, or a new Order; returning to a Group left in hand puts it back in hand |
| WASD during an Order | Cancels **Move**, **Scout** or **Follow** and puts the Group **in hand**; keeps **Defend** or **Attack** (dropping any Move/Attack-move/Attack-target journey) and re-posts 0.5 s after the last movement input |
| `X` key | For Recipients: **Defend** where each stands. For Controlled group: stops and puts it **in hand** |
| HUD & Order preview | Order bar is always shown (for Recipients if selected, else Controlled group). For Controlled group, **Order preview** shows only while armed (`E`/`C`/`V`) or holding Right-click |
| Arranging phase | Requires **Recipients** (no fallback to Commander); Commander starts the match **in hand** |

## Approach

One Group-level target decision in `Orders/`, with **Attack** as a new `EGroupOrder` value beside **Defend**.

Rejected:
- Widening each Character's own checks: formation members could still split over several enemies (as `SkirmishCharacter::Tick` allows today on `Defend`, where `bMayMove` is true for formation members).
- A separate Stance stored beside the Order: brings back the two-layer state that could disagree and was removed on 2026-12-25.

## Engagement

| Order | Melee Group (Range 0) | Group with Range > 0 |
| --- | --- | --- |
| **Defend** | Leaves its post for an enemy inside half its Sight, then returns | Shoots enemies within weapon Range without leaving its post |
| **Attack** (new) | Leaves its post for an enemy inside its Sight, then returns | Leaves its post for an enemy inside `max(Sight, Range)`, closing until able to shoot (or melee if `Melee > Ranged`), then returns |

- **Zone measurement.** Measured from the Group's post (its expected formation spots at the post), not from where a chase has taken it: an enemy Group is inside when any of its Characters is within the zone distance of any of those spots. Weapon Range is measured between Characters as `SkirmishBattleComponent` already does.
- **Break-off margin.** Once chasing a target on **Defend** or **Attack**, the Group keeps pursuing until the target dies, becomes **Hidden**, or moves more than `zone + 2 m` from the post — and never breaks off while in melee contact (`bReached`).
- **Team sight.** Any enemy Group seen by the **Team** (`IsSeen()`) qualifies across **Defend**, **Attack** and **Attack-move**. On **Defend**, ranged Groups still do not move, so they fire only when at least one Character has a clear shot.
- **One target per Group.** The Group picks one enemy Group and all Characters act on it. Priority order: ordered or picked enemy Group, current target while it still qualifies, nearest with a clear line, nearest.
- **Moving as one.** The Group's anchor moves to engage while formation members follow in formation (no formation member breaks off to chase a different enemy). If any Character in the Group already has a valid strike (clear shot within Range for a shooter, or melee contact for melee), the anchor stops so the Group strikes immediately rather than walking further.
- **Clear lines.** One Character with a clear shot is enough for the Group to strike at full damage, as today. Blocked Characters do not visibly shoot.
- **Hold fire** prevents both **Defend** and **Attack** from engaging on their own; an enemy that reaches the Group is still fought in melee.
- **Attack-move.** Keeps its distances on the march (weapon Range for shooters, Sight for melee), but checks all Characters of the Group using Team sight rather than only the anchor's direct sight.
- **How Orders end.**
  - **Attack-move** and **Attack target** end in **Attack** (replacing the 2026-12-27 decision that made **Defend** use full sight).
  - If an **Attack target** becomes **Hidden**, the Group switches to **Attack-move** toward its last-seen spot (then ends in **Attack**).
  - **Move** and **Scout** (on arrival with no contact) still end in **Defend**.
- **Follow**, Commander bodyguards, **Scout** return, and **Unit sandbox** posts (`Stand` with explicit leash) keep their current behaviour.
- **Computer opponent.** Uses the same rules. `USkirmishOpponentComponent` must recognize `EGroupOrder::Attack` (not only `Defend`) as a finished `AttackMove` so it does not re-issue orders or stall its route.

## Who receives an Order

- When **Recipients** is non-empty: those Groups (and **Recipients** clears after a valid Order, as today).
- When **Recipients** is empty during a match: the **Controlled group** (including the Commander).
- While **Arranging**: **Recipients** is required (no fallback to the Commander).

| Input | For the Controlled group (when Recipients is empty) |
| --- | --- |
| `E`, `C`, `V` | Arms the order (see below) |
| Right-click | Smart Order (press, drag to face, release): ground = Move, enemy = Attack target, friendly Group = Follow |
| Left-click (action view, not armed) | Picks an enemy Group to prioritize without moving the Group (`PickEnemy`), as today |
| `X` | Stops the Group and puts it **in hand** |
| `F` | **Follow** the Commander; refused with a notice when controlling the Commander |
| `H` | Toggles **Hold fire**, as today |

## Placing an Order (`E`, `C`, `V`)

Applies identically to **Recipients** and to the **Controlled group**:

1. Pressing `E`, `C` or `V` arms the verb and shows the **Order preview** (in both action view and tactical view; toggling tactical view with `Q` keeps it armed).
2. Left-click places it; holding Left-click and dragging (or turning in action view) sets the facing, and releasing commits.
   - `E` + Left-click on a visible enemy issues **Attack target** (no drag).
   - `E` + Left-click on ground (or friendly) issues **Attack-move**.
   - `C` + Left-click issues **Defend** at that ground.
   - `V` + Left-click issues **Scout** to that ground.
3. Right-click or `Esc` disarms without giving any Order.

- **Same key pressed again while armed** (no time limit):
  - `E` gives **Attack** at each Group's current spot.
  - `C` gives **Defend** at each Group's current spot.
  - `V` disarms.
- Another of `E`/`C`/`V` switches the armed verb.
- Number keys `1`–`7` / `0` change **Recipients** while staying armed; double-tapping a number (switching control) disarms.
- While armed, Left-click does not pick an enemy, click-select, box-select, or drag a Group during Arranging.
- A refused placement shows the reason and stays armed.
- Opening the match menu disarms.
- Right-click (when unarmed) and gamepad buttons keep press, drag, release.

## Controlled group: in hand or carrying out an Order

| State | Behaviour |
| --- | --- |
| **In hand** (match start on Commander, after `X`, or after WASD interrupts Move/Scout/Follow) | Only WASD moves the Group. Characters shoot or fight back when reached or in Range, but never leave formation to chase. Leaving the Group puts it on unattended **Defend** (or **Attack target** if it had a seen picked enemy, as today); returning to a Group left in hand puts it back **in hand** |
| **Carrying out an Order** (after any Order given to it, or after switching into a Group that already had an explicit Order) | The Group executes the Order by itself, drawing its **Command line** and destination marker. The camera follows and the player looks freely |

- **WASD** takes over immediately:
  - From **Move**, **Scout** or **Follow**: cancels the Order and puts the Group **in hand**.
  - From **Defend**: keeps **Defend**, suspends AI movement while moving, and re-posts **Defend** at the Group's new spot 0.5 s after the last movement input.
  - From **Attack**, **Attack-move** or **Attack target**: drops the journey/target, keeps **Attack**, suspends AI movement while moving, and re-posts **Attack** at the Group's new spot 0.5 s after the last movement input.
- Jump and crouch are ignored while carrying out an Order.
- **Switching away** from a Controlled group that has an explicit Order keeps that Order running.
- **Switching into** a Group keeps its explicit Order until WASD, `X`, or a new Order.
- If the lead Character falls, the next Character takes up the same state (**in hand** or the current Order).

## HUD and feedback

- **Order bar**: always visible during a match. Shows Recipients when selected, otherwise the Controlled group. Lights the active Order (none lit when **in hand**), highlights an armed `E`/`C`/`V` button, and dims `F` when controlling the Commander with no Recipients.
- **Order preview**: shown continuously while **Recipients** are selected (as today); for the **Controlled group** (no Recipients), shown only while armed (`E`/`C`/`V`) or holding Right-click on ground.
- **Group card & world**: shows `Attack` as its own Order state/icon, and draws the **Command line** and destination marker for the Controlled group whenever it has a destination Order.
- **Key guide & prompts**: updated for armed `E`/`C`/`V` + Left-click, double-press `E`/`C`, and ordering the Controlled group.

## Where it goes

| Area / File | Change |
| --- | --- |
| `Army/ArmyRules` | Add `GuardZoneFraction` (default `0.5f`) and `EngageBreakOffCm` (default `200.f`) in settings |
| `Orders/GroupOrders` | Add `EGroupOrder::Attack` at the end of the enum |
| `Orders/GroupEngagement` (new) | Pure Group-level zone check and target selection (keeps `GroupCommandComponent` under 600 lines) |
| `Orders/GroupCommandComponent` | Drives each Group's target and anchor; supports **in hand** vs explicit Order for the Controlled group (including per-Group explicit-order tracking so returning to an unattended Group left in hand restores **in hand**); handles WASD pause/re-post |
| `Characters/SkirmishAttackComponent`, `SkirmishCharacter` | Follows the Group-assigned target; formation members no longer break formation on `Defend`; stops anchor once any Character can strike |
| `Match/SkirmishOpponentComponent` | Treat `EGroupOrder::Attack` as a finished `AttackMove` alongside `Defend` |
| `Player/SkirmishOrderInputComponent` | Armed `E`/`C`/`V` state machine, Left-click place/drag/enemy-target, double-press `E`/`C`/`V`, Right-click/`Esc` cancel, Controlled-group fallback and preview gating |
| `Player/SkirmishSelectionComponent` | Keep explicit Orders across control switches; clear/restore **in hand** state |
| `Game/SkirmishController` | Bind `E`/`C`/`V` press (no release needed), Left-click confirm/drag, WASD takeover notification |
| `Match/SkirmishRequests`, `Match/SkirmishSideView`, `Player/SkirmishLinkComponent` | Replicate `EGroupOrder::Attack`, hand-driven flag, and Guest take-over (`WASD` / `X`) request |
| `UI/SkirmishHudState`, `SkirmishHudWidgets`, `SkirmishHUD` | Always-on order bar, armed highlight, `Attack` text/icon, Controlled-group **Command line**, updated key guide |

## Two players (Host / Guest)

In Unreal 5.9, a remote Guest's possessed Character uses client-predicted movement; server-side `AddMovementInput` on a client-possessed Character fights client prediction.

- When a Guest gives an Order to its Controlled group (or switches into a Group already carrying out an Order), the Host validates and applies the Order, unpossesses the Anchor on the Guest's controller (leaving the Guest's camera on it via `SetViewTarget`), and drives the Group on the Host like any other Group.
- When the Guest presses WASD or `X`, the Guest sends a take-over request; the Host cancels or pauses the Order per the WASD/`X` rules and re-possesses the Anchor so client-predicted movement resumes.
- If the Guest had **Defend** or **Attack** paused by WASD, 0.5 s after the Guest stops moving the Host re-posts the Order and resumes driving it.
- Host validation on sides, sight, goals and Arranging stays authoritative.

If unpossess/re-possess causes any camera snap or stutter on the Guest, report it before working around it.

## Checks

Automated tests (red then green):
- Melee **Defend** ignores an enemy between half and full Sight, engages inside half Sight, holds through the +2 m margin / melee contact, and returns when cleared.
- **Attack** engages inside `max(Sight, Range)` (including Marksmen where Range > Sight) and returns.
- Team sight engages behind an obstacle on Defend, Attack and Attack-move.
- Only a non-anchor Character is in zone/range: the whole Group engages the same target, formation members do not split, and the anchor stops as soon as any Character can strike.
- Ranged **Defend** shoots in Range without moving and ignores seen enemies out of Range.
- Defender shot from outside its zone stays put.
- **Attack-move** and **Attack target** end in **Attack**; a lost **Attack target** switches to **Attack-move** to last-seen; computer opponent advances past finished Attack-moves.
- `E`/`C`/`V` arm, Left-click places (drag sets facing), `E` + Left-click on enemy issues **Attack target**, `E` twice gives **Attack** here, `C` twice gives **Defend** here, `V` twice / `Esc` / Right-click cancels.
- With empty **Recipients** in a match, `E`/`C`/`V`/Right-click/`X`/`F`/`H` act on the Controlled group (including Commander, with `F` refused); in Arranging, empty **Recipients** is refused.
- Controlled group starts **in hand** (does not charge on WASD stop); switching into a Group with an Order keeps it; switching away keeps explicit Orders; WASD cancels Move/Scout/Follow to **in hand** and re-posts Defend/Attack after 0.5 s; `X` returns Controlled group to **in hand**; losing the anchor preserves state/Order.
- Two-player Host/Guest: Guest orders its Controlled group, watches it move, takes over with WASD and `X`, and cannot order the Host's Groups.

Final verification: full `scripts/ue test`, `-DisableAdaptiveUnity` build, two-player run, and manual play check by the owner.

## Documents to update when built

`docs/game-design.md`, `docs/game-rules.md`, `docs/architecture.md`, `docs/code-map.md`, `docs/decisions.md`, `docs/current-state.md`.
