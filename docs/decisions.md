# Project decisions

## The image-to-3D skill is part of the army guide (2027-01-01)

The owner added the `blender-image-to-3d` skill while the new army process was being built, and asked for the process to use it without losing our own findings. Each stage now names the techniques to take from it ([how](../SourceArt/Armies/Toolkit.md#use-the-blender-image-to-3d-skill)). Our stages, owner gates, 95% outline, facet rule, centimeter scale, vertex colors, bone names and export stay, because they come from owner decisions or tests in the game. Two of its scripts are used; the others expect meters, Pillow or its own file format. The skill itself is not edited, so it can be updated.

## Characters are rebuilt facet by facet (2027-01-01)

The owner asked that an approved drawing be treated as a render of a lost 3D model, and that our model look like another render of it. Visible faces, edges and bevels are now part of the match, not only outline, sizes and colors ([rule](../SourceArt/Armies/Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet)). The Battle Orc rebuild showed why: it passed every automatic check while the back of its head had a grid of shallow faces instead of the drawn planes.

Gates, limits, triangle ranges, materials and rigs stay as they were. Facets are judged by eye at stage 2b, with no new gate or score.

No 3D model in any army counts as approved under this standard, including the Berserker rebuild that had passed stage 2b. Each one is rechecked against its new turnaround images as they arrive. Earlier approvals stay on record as history, and the current units stay in the game until replaced. Approved drawings and heights are not affected.

For the Battle Orc the rule replaces the simplifications approved on 2026-12-31: small teeth, left fist and belt holes are modeled as drawn.

## Dense forest cover and Brutes (2026-12-30)

Grow connected woodland around reserved terrain while preserving the intended area. Forests replace overlapping obstacles to keep approaches open. Weighting growth by elevation caused a cross-map movement failure, so elevation does not affect the outline. Brutes keep full speed and ranged protection in forests but gain no tree concealment.

## Ground orders use flags and temporary routes (2026-12-30)

A player needs a destination reference after the route fades. Keep a flag at the chosen formation centre and draw a short-lived strip on terrain so trees and figures can cover it. Only the flag shows faintly through scenery. Keep this feedback local so another player cannot see orders through these meshes. See the [design](superpowers/specs/2026-12-30-order-ribbon-design.md).

## Playing over Steam, and a guest who drops (2026-12-30)

Agreed with the owner, not built yet ([plan](superpowers/plans/2026-12-30-multiplayer-stage3-steam.md#agreed-with-the-owner-2026-12-30)).

- With Steam running a guest joins by invite only; joining by address remains only without Steam. The host's network driver can listen on one of the two, and one way in keeps addresses private.
- Only invited friends can join. Open to all friends, anyone could take the single seat before the one invited.
- Closing the window is a drop, not leaving: it looks like a crash to the host, and an accidental close can be undone.
- A drop pauses arranging and fighting only, for a fresh 60 s each time. Meanwhile the host can only leave, so that nobody returns to a prepared attack. A fight resumes after a 3 s countdown.
- Rejected: automatic reconnecting (a Rejoin button covers a crash too) and one 60 s allowance for the whole match (it punishes a bad connection).

## The full test suite runs only for a release (2026-12-30)

The owner's choice: daily work runs only the tests of the areas a branch touched, found by comparing with `dev`; the full suite runs on `staging` and again on `main` before the push, in case a hotfix or something unusual reached it. This replaces the full run at the end of each feature. The cost is that a break in an area the table does not link, or from a `Config/` or `Content/` change, shows only at the release ([how tests are chosen](development-workflow.md#choosing-tests)).

## Git flow with visible worktrees (2026-12-30)

Decided with the owner ([design](superpowers/specs/2026-12-30-git-flow-design.md)): `main` for releases, `staging` for the release under test, `dev` for approved features and plans. Each feature, fix or art piece gets its own branch in `worktrees/<name>`, so art, code and planning can run at once, and is merged locally into `dev` only after the owner approves. [How to work with it](development-workflow.md#branches-and-worktrees). This replaces the ban on worktrees.

Rejected: pull requests (the owner prefers a local merge), a second clone (needs push and pull between copies), hidden worktrees such as `.claude/worktrees/` (the owner could not follow them) and one shared folder with rules only.

## The order bar is the order menu, and Charge is its own order (2026-12-30)

The owner asked to move toward Mount & Blade II: Bannerlord ([design](superpowers/specs/2026-12-30-order-menu-design.md)).

- Seven orders, one letter each, no submenus: `T` Move, `E` Attack-move, `V` Scout, `C` Charge, `X` Stop, `F` Follow, `H` Hold fire. A placed order is confirmed by the same letter or a left click. Placing Defend and the double press are gone.
- Charge is apart from Attack, which stays as the state an attack-move ends in (hold a spot and return). If those ended in a charge, every attack-move would become a hunt and the computer opponent's march would change.
- Hold fire is a toggle, not an order: it keeps the selection.
- A charging Group sent to scout defends where it is on contact; it never charges again by itself.
- A charge with no enemy seen waits, with a notice. An enemy that reaches a charging Group becomes its target.
- Picking an enemy without sending the Group is removed (`PickEnemy`, the battle's picked and preferred enemy, the guest's `Pick` request). This replaces the pick on right click in the 2026-12-27 rules.
- Every given order ends in `USkirmishSelectionComponent::OnOrderIssued`, so a later timed selection changes one function.
- A movement direction already held when an order reaches the Group in hand does not interrupt it; only one pressed afterwards does. Without this, pressing `C` on the run did nothing. It covers every order, not only Charge. The owner has not confirmed it.

## A Group fights as one, and orders reach the Controlled group (2026-12-29)

One enemy Group is chosen per Group; Defend reacts to a near zone, the new Attack order to all the Group sees or reaches; `E`/`C`/`V` arm an order placed with the left button; with no recipients an order goes to the Controlled group, which is either in hand or carrying out an Order. The owner's choices and the rejected alternatives are in the [design](superpowers/specs/2026-12-29-squad-engagement-and-orders-design.md). Attack-move and Attack target now end in Attack, replacing the full-sight Defend of 2026-12-27.

## A guest lets go of its figure while its Group carries out an Order (2026-12-29)

A possessed Character moves only as its player's machine says, so the host cannot walk a guest's figure. While the guest's controlled group carries out an Order, the host unpossesses the Anchor and drives it like any other Group; the guest's camera stays on it (`ASkirmishCharacter::GetViewRotation` gives a watched figure with no controller the player's own look, where the engine would give it the spectators' blend and ignore the mouse). On `X` or movement input the guest asks for it back and the host possesses it again ([design](superpowers/specs/2026-12-29-squad-engagement-and-orders-design.md#two-players-host--guest)).

- **Take-over costs one round trip.** The guest's figure starts to move only once the host has possessed it again.
- **Held keys are reported, not streamed.** While a Defend or Attack waits on movement input, the guest says so every 0.15 s; the host takes the Order up 0.5 s after the last it heard, so 0.35 to 0.5 s after the last input. These repeats are not counted in the view's `Answered`, or a walking guest would take no view.
- **Look freezes for 1 s on the guest** when the host lets go, by an engine default (`GetMinRespawnDelay`) for a controller with no pawn. Found by reading the engine, not yet seen in play; not worked around until the owner has seen it.

## Playable Elves (2026-12-29)

Elves join Dwarves and Orcs & Goblins as a playable army with High Archer (Commander), Woodland Swordsman 01 (Warriors) and Ranger 02 (Archers, Marksmen, Pathfinders), while Guards, Riders and Brute stay unoffered until their models are ready ([design](superpowers/specs/2026-12-29-playable-elves-design.md)).

- **Full hurried shot clip.** Both archers play the full 80-frame `Shoot` clip scaled to the unit's blow interval (`PlayRate = ClipLength / BlowInterval`), releasing `SM_ElfArrow` on zero-based clip frame 57 and rearming on frame 76. If the quiver reach looks frantic in play, starting the clip at the nock (zero-based frame 35) is the agreed fallback.
- **Shot reused up close.** Ranger 02 and High Archer reuse `Shoot` for close-range attacks until dedicated melee animations exist; up close they spawn no projectile, while `arrow` still hides across zero-based frames 57–76 so the clip's preview flight never appears.
- **Export `arrow` under `spine_02`.** The Blender masters keep the `arrow` bone under `root`, but `scripts/export_armies.py` reparents `arrow` under `spine_02` while preserving world transforms so the bone blends with the upper-body attack slot and Unreal can hide it cleanly while the projectile flies.

## Army scale (2026-12-29)

The owner approved [30 visual heights](images/scale/README.md), with the 180 cm Human Swordsman as the baseline. Each army keeps one front view per squad on a shared centimeter grid. Update both the army lineup and the combined height comparison with every new squad. Modelers use these targets independently of collision capsules.

## Balance in settings, with one list of special rules (2026-12-29)

The owner asked to balance units and Armies without recompiling, and for a general system: a new advantage should be a new row, not new code ([design](superpowers/specs/2026-12-29-balance-rules-design.md)).

- Range is 5 m a point and Sight 6 m. Speed is 2 m/s a point up to 3, and 2.5 m/s a point for 4 and 5. These replace 8 m, 16 m and 1.5 m/s.
- Rate of fire is a stat of its own, and a faster unit does more total damage.
- Archers take 15% more from melee and normal damage from shots. Their 15% against Warriors and the Brute counts only while shooting. Riders are not strong against Archers.
- Rules that help friendly Groups nearby are built, with none switched on.

Call made while building, for the owner to revisit: "under attack" stays on a card for 1.5 times the slowest time between blows, so that it does not flicker under a slow attacker.

## Character art in gated stages (2026-12-29)

The owner chose to restructure the image to 3D to Unreal process as stages with approval gates, with a required animation research step and support for rebuilding existing units ([design](superpowers/specs/2026-12-29-character-art-process-design.md)). Agents keep building everything in Blender; outside generators and ready-made animations were passed over. The rules are in the [army art guide](../SourceArt/Armies/Army_Art_Standard.md).

The owner set a Stage 2a minimum of 95% silhouette intersection over union for each of the front, profile and rear views. Owner approval is still required.

Keep the [detail review](../SourceArt/Armies/Army_Art_Standard.md#required-detail-review) inside Stage 2b. The Berserker passed the outline threshold while its face, grip and hatchet still needed work. Reviewing close-ups with the whole model lets the owner approve one finished version before rigging.

## Two players on a local network (2026-12-29)

One player hosts and plays, the other joins by address; there is no server program and no match list ([design](superpowers/specs/2026-12-28-multiplayer-network-design.md)). The host decides everything, and a guest is never sent an enemy it does not see.

Calls made while building, for the owner to revisit:

- A rematch needs both votes. It is a new map only if both ask for one, else the ends swap with the same Teams and layouts.
- A guest that leaves ends the match with no result, and the host waits for another player.
- Cancel on the Host screen turns joiners away but leaves the port open, since closing it means reloading the map.
- Joining gives up after 15 s.
- An address needs a dot in it; the engine takes a bare name such as `localhost` for a map.

## Character triangle budgets (2026-12-28)

The owner asked to double the triangle budgets to bring models closer to their approved drawings. The [army production guide](../SourceArt/Armies/Army_Art_Technical.md#build-distance-versions) doubles the proposed LOD0 ranges for all five figure types and the previous standard infantry ranges at LOD1–3. The other figure types had no agreed distance ranges, so their estimates use 50%, 20% and 10% of LOD0. Preserve approved shapes during cleanup and measure the cost of representative formations in Unreal before treating these budgets as final.

## Four returning roles (2026-12-28)

The owner asked to make the four revised models playable. Keep the existing Guards, Brute and Riders IDs, prices, stats and group sizes. Show the unit names in the builder and sandbox. Both playable armies now offer every non-Elite role. The wolf bite is part of the rider’s single melee attack.

## Dwarf weapons (2026-12-28)

The owner ruled out spears for Dwarves. Use an axe for the Gate Warden and keep its blue and gold shield. This overrides earlier concept art.

## 2026-12-28: the C++ reorganisation is done and the freeze is lifted

All three phases are on `dev` and passed the owner's play checks, so features can start again.

## 2026-12-28: what was merged when the classes were split

- One function each now does the gap between two bodies (`SkirmishGapCm`), an Army's display name, the portrait of a role, the nearest foe in view and whether ground is open (`FMapPathfinder::IsOpen`). Each caller of the last keeps its own clearance and tolerance.
- `FindSeenEnemy` and `NearestFoeInView` stay two functions: one measures to the body's edge and needs a clear line, the other measures between centres and does not.
- The two Group footprints stay separate: formations need a box in the Group's own frame, arranging needs a circle and the figures' offsets.
- The table of extra test areas for mixed files is gone; a file now runs what its folder runs.

## 2026-12-28: a 600-line warning, not a failure

The owner wants to be told when a source file passes 600 lines, as a sign it probably needs a refactor, and wants new code written to stay under it. The boundary check will print the warning (phase 3, Task 1); nothing fails.

## 2026-12-28: a Game area assembles everything

The owner chose a new top area, `Game`, for the controller and the game mode, so that every other area follows the include order with no exceptions. It holds setup and input binding only, never game logic.

## 2026-12-28: a character's attacking lives in Characters

The owner chose `Characters` over `Combat` for what one character does to fight (pick an enemy, approach, find a vantage, give up). The character creates that part itself and may not depend on `Combat`; `Combat` keeps the Group-against-Group battle.

## 2026-12-28: organise the C++ before adding features

The owner's decisions; the design is [C++ structure and area-based testing](superpowers/specs/2026-12-28-cpp-structure-design.md). Planned, not built.

- No new features until the code is split into areas with one job per class. Organising it matters more now; bug fixes continue.
- One folder per area with its tests, in one Unreal module. Separate modules would let the build enforce the boundaries, but need much more untangling first.
- `Skirmish` names the game and `Sandbox` only the unit sandbox, so the other `Sandbox*` types are renamed, and `ASandboxDummy` becomes `ASkirmishCharacter`. It risks saved assets, which redirects and a check of every blueprint cover.
- `Army` means only an Army, as in the glossary. Battle, combat, sight, match and deployment code on the field takes `Skirmish` instead, in the same rename step.
- `Movement`, `Characters` and `Combat` are ordered in that direction, so a loop between them fails the include check.
- The debug state dump lives in `Player`: it dumps the whole game and works through the controller.
- `--changed` picks areas from a hand-kept table. Known gap: a break across areas the table does not link shows only at the full run that ends the feature.
- An include check keeps the areas' dependency direction; its list of today's violations may only shrink.
- Each step runs only the changed areas' tests. The full suite runs once, as the last step of each feature or reorganisation step, split across several editors.

## 2026-12-27: Light fog, and gray on the minimap by line of sight

- The owner chose distance haze with a touch of mist over the water. No volumetric fog: it costs more, and it ignores the start distance and opacity limits that keep the fighting clear.
- The minimap grays ground nobody has seen, by true line of sight. Plain Sight circles were simpler, but would show ground behind a hill as seen while an enemy stood there unspotted. Seen ground stays clear for the match.
- The gray is on the minimap only. The battlefield is not shaded, and the quiet-spell reveal shows enemies, not ground.

## 2026-12-27: the unit sandbox

- A fixed 50 x 50 m course rather than a small random map: the owner wants to repeat a test of line of sight or cover and get the same ground.
- Releasing control keeps the unit possessed, so the camera and order keys stay as they are; only the figure's own AI is switched back on. A spectator pawn would have needed a second camera and a second way to give orders.
- The fight waits for Enter, so the unit can be placed first. Enemy spots are fixed and cannot be dragged.
- The G view fades Hidden enemies with its own material and leaves them Hidden, so it cannot change the outcome of a sight test.

## 2026-12-27: Map surfaces are PBR detail under the palette

The owner found the flat colours plain and wanted depth while staying low-poly. Textures (ambientCG, CC0) add normals, roughness and light and dark mottling; the colour still comes from the gate kit palette in code. Passed over: textures that supply colour (a bigger change of style, units could look pasted on) and no textures at all. The mottling is worked out in the material from each colour map's brightness around its mean. Broadleaf trees are grown in C++ at map build, not modelled, so every one differs.

## 2026-12-27: Trees stop walking, not shots or sight

The written rules already said so (a Tree on the line cuts damage and Conceals; only walls and rocks block), but the built-in pine also blocked shots and sight, because it was part of the solid map mesh. The owner chose to follow the rules. Pines are now in their own mesh that ignores the visibility trace. Pine groves are no longer hard cover.

## First version roster (2026-12-27)

The owner removed, for the first version, every Elite Unit type and every Unit type without a model of its own. That leaves Dwarves with Warriors, Berserkers, Marksmen, Pathfinders and Riders, and Orcs & Goblins with Warriors, Archers, Marksmen, Pathfinders and Brute, each with its Commander. Elves have no models, so they are not offered.

Made by the agent: entries are switched off (`bInGame` on the Unit type), not deleted, so a role comes back when its model arrives. Launch flags and tests can still field them.

## Army models in play (2026-12-27)

The owner chose Goblin Spearmen as the Orc & Goblin Archers and asked for the new models to replace the placeholders in their armies.

Made by the agent, open to change: every Unit type of a role shares its model; models show at native size; Orc Archers keep the name and stats of the basic Archers until the unit list is cleaned up.

## Army assets (2026-12-27)

Keep one Blender master per unit in SourceArt/Armies and import into Content/Characters/Armies. Bake each rider and mount onto one hierarchy so their seat, grip and attack timing stay together. The original playable Berserker has a different bind pose and clip names. Preserve its assets and gameplay references until the animation blueprint migration.

## Dwarf Small Groups (2026-12-26)

A Dwarf Small Group fields three Berserkers in a triangle at the model's native height. Small still selects the same points cost, command slot and per-character stats. The other armies keep their four half-size Stickmen. Formation spacing follows standing capsule height independently of mesh scaling.

## First match rules (2026-12-26)

- Moving the game to the new rules: the new squads and the new fighting arrive together (steps 5a and 5b merged), so no temporary translation into the old combat is built. Sight (5c) and setup (5d) follow.

- The Berserkers are the Dwarf Archers: short-range skirmishers, the first difference between Army lists.

- Match, proposed in the step 4 design and approved with it: the start area is the one each map already has (20 m by 40 m); arranging has no time limit (the owner added first Orders to spot and facing); the quiet clock starts with the match.

- A quiet match is kept from stalling by showing every Group to both sides until the next hit. Revealing only a last Group, or deciding by surviving points, was rejected.

- Sight, proposed in the step 3 design and approved with it: a Group in close combat is always seen; trees and higher ground multiply; higher ground does not lengthen Range.

- Trees cut the distance from which a Group can be spotted by 66%.
- A Group on higher ground spots 25% farther downhill. Groups see all around.
- Sight is 10 m a point and Range 5 m a point, chosen over a shorter and a longer scale.
- A start area is whatever the map generates, hiding places and water included, not a cleared flat rectangle.
- A Group with no chosen first Order holds its arranged spot until the Commander first moves or fights.
- After the first hand-played match (2026-12-27): Sight 16 m and Range 8 m a point, keeping their proportion, and damage 15 a point so equal basic Warriors fall in 20 s.

- Attacking from the side does 25% more damage, and from behind 30% more.
- Damage lands as regular blows, once a second, resolved together. A steady drain was rejected because swings and arrows would not match it.

Decided with the owner; details and open points in [game rules](game-rules.md).

- A side wins by destroying the whole enemy Team. Other conditions may come later.
- No time limit in normal play; official competition may set one.
- Up to 8 Groups a side. A Group has one health bar; every Group fights at full strength until it dies, and its figures are looks only. Weakening damaged Groups was agreed at first and then set aside on 2026-12-26.
- The Commander is the main piece, but its death does not end the match, so it can be sacrificed.
- Six roles (Guards, Warriors, Archers, Riders, Brute, Commander), shared by all armies; each army has its own Commander stats, a Role can have several ready-made Unit types the player picks, stronger ones costing more points (chosen over spending points on stats), and further army specialties come later.
- Seven stats: Health, Melee, Ranged, Range (weapon reach), Defense, Speed, Sight (spotting).
- Equal basic Warriors fight for about 30 s. Defense cuts 10% a point; height +25% damage; trees -25% ranged damage; walls and rocks block.
- Each Army has its own list of squads, identical for now, so that Armies can differ later (chosen over one shared list).
- A player spends up to the points, not exactly them, so that no price can trap anyone.
- No luck in combat.
- Sight is shared across the Team; seeing an enemy and being able to hit it are separate. A concealed Group is revealed while it attacks.
- The Commander comes with the army (one per army for now). Both sides get the same points; the player sees only what is left after the Commander. Round numbers.
- No basic or elite tiers. A Unit type's price follows its strength. Starting prices are 100 or 200 (Brute 200 or 300); hundreds are not a fixed rule. Size and figure count are cosmetic.
- Points and values will be re-evaluated.

## Commander-first controls (2026-12-25, built 2026-12-26)

Decided with the owner. Design: [spec](superpowers/specs/2026-12-25-command-controls-design.md), [plan](superpowers/plans/2026-12-25-command-controls.md). Built on branch `command-controls`.

- Commander first: you start as the Commander, numbers select groups and verbs are aimed at places; a double tap takes control of a group. Chosen over extending Shift+number and over a command map.
- One order per group replaces stances plus one-off orders, so a group stays where it was last sent. A scout is the exception: it returns to its previous order.
- Groups start following the Commander, and followers join the Commander's fight within 8 m.
- A group left after hand control defends where it is, or finishes the enemy the player was fighting.
- The selection clears after every order. No order queuing in the first version.
- A radial order wheel is still not built. Orders have their own keys; the only wheel is the gamepad's L3 group selection.
- Test enemies have four states (stopped or moving, fighting or not) and fighting ones shoot on sight.
- Game rules, including the Commander's death, are deferred.

After the owner's first play test (2026-12-26):

- An explicit attack-move or attack order releases hold fire. Before, the order was accepted and the group did not shoot.
- The team builder has an enemy-state picker: the four states or Mixed.
- The owner dropped the pause after the first six tasks and asked for the rest to be finished before testing again.

## Commander selected by default (2026-12-22)

The owner asked that every army start with its Commander selected. The builder adds it whenever it opens on an empty team (now the second step after New game), so a team being edited is left as it is. It stays removable, because the sandbox still starts incomplete teams. `FSkirmishTeam` itself still begins empty. `-SandboxTeam=` fields exactly what it lists.

## Main menu (2026-12-22)

The owner asked for New game, Settings and Exit, an army choice, a minimap with its seed and a regenerate button, under the provisional name Fantasy Battles. The owner picked the flow (army and map, then the existing team builder) and UMG screens over the current level rather than a separate menu level or canvas drawing.

Made by the agent, open to change:

- The army changes emblems and portraits only; you stay blue and the enemy red whatever the army.
- Elves are the third army. They entered the wiki after the design was approved, and the owner's request named them.
- Orc and elf portraits are crops of the concept art, placeholders like the dwarf ones.
- Settings is a panel saying there is nothing to set yet. Exit asks first, with Cancel focused.
- Esc or controller B goes one screen back; on the main menu it does nothing.
- The team builder kept its canvas look and gained only a Back button (replaced the next day, below).
- Menu sizes are the style guide's reference px x 1.5.

## Team builder screen (2026-12-23)

The owner asked for the team builder in the new style. It is now a UMG screen; the canvas builder is removed. Rules, team and keys are unchanged, and a gamepad can now compose a team. Made by the agent: the panel is centred; a switched-off button passes focus to the other button of its row, never to Start match; Enter presses the focused button.

## Menu and dialog style

Extend the match HUD's iron and bronze frame and Alegreya SC Bold to future screens. Use mixed-case Alegreya Regular for longer messages and editable values so player-entered capitalization stays clear. Keep the [shared UI reference](menu-style.md) independent of the game name and startup flow.

## Player view and group commands

Partly replaced on 2026-12-25 by [commander-first controls](superpowers/specs/2026-12-25-command-controls-design.md).

Adopt [Controls and camera](controls-and-camera.md) as the target design. Keep the player with one formation in elevated third person. A temporary, group-bound tactical view supports precise orders while play continues. Team sight governs competitive enemy visibility so raising the camera cannot scout past cover.

Separate direct control from command recipients. Preserve keyboard shortcuts, add contextual orders and preview whole formations with facing before committing. Plan for controller selection and adjustable camera motion. Aim for hybrid combat with player-directed movement and stance-based engagement. Controlled-group firing needs its own combat rules.

On 2026-12-22 the owner limited the implementation plan to phases 1–5 (camera, tactical view, recipients and orders, placement, gamepad). Player-editable settings wait for a later settings screen on the [roadmap](roadmap.md). Competitive visibility moved to the [match prototype milestone](roadmap.md), because no second team or match rules exist to test it against.

These decisions guide [future implementation](controls-and-camera-plan.md). Earlier entries remain a record of prototype behavior. Camera numbers and proposed bindings are provisional until playtested.

## Gameplay before theme

The user wants a small tactical skirmish game inspired by tabletop skirmish play and third-person squad games. Keep movement and command rules independent of the setting and final name.

The user chose the [low-poly fantasy concept](art-direction.md) as the visual target on 2026-12-21. Its camera framing and distinct group markings help players read formations from ground level.

## PC first

Target PC initially. Keep future consoles in mind while deferring platform-specific work until the gameplay is clearer.

## C++ foundation with room for Blueprints

Use a native C++ runtime module for the prototype's movement, possession and game rules. Introduce Blueprints when visual tuning or authored presentation becomes useful. The figures now use the Fab Stickman skeletal mesh (replacing the engine-shape figures) and generated walk/idle animation sequences (scripts/create_stickman_anims.py), because the pack ships no animations.

Figure gait (2026-12-25): Small and Medium move at running speeds (6.0 and 4.5 m/s), so they jog; Large (3.0 m/s) walks. A walk at those speeds would either slide or scurry. Movement speeds were not changed.

Animation Blueprint and strike timing (2026-12-25): the figures moved from single-node playback to `ABP_Stickman` for blending and upper-body attacks. Melee damage is applied by an anim notify at the strike, not when the swing starts, so it can miss a target that has left reach; attack stats are unchanged. The blueprint's graph is kept in `scripts/create_stickman_animbp.py`; change it there and rerun, or the script overwrites hand edits.

## Shared agent context

AGENTS.md is the shared entry point. CLAUDE.md and the Cursor project rule direct their tools to it. Durable design, architecture and verification details live in this wiki.

## Separate preview level

Keep the runtime sandbox usable in Entry and provide SandboxPreview for viewing geometry in the editor. The preview is currently intended for inspection. Integrating placed actors with runtime spawning remains future work if we want to play that map directly.

## Agent verification tooling

On 2026-12-15 we chose a command-line layer (`scripts/ue`: build, test, run, screenshot, headless Python) plus a live bridge to the open editor. The bridge is our own loopback-only server started by a Content/Python script, with a per-session token. Engine Python remote execution was tried and rejected on 2026-12-15: its multicast discovery only works on macOS when the editor binds 0.0.0.0, exposing code execution to the local network. A third-party Unreal MCP server was rejected: it is a large unvetted dependency, likely behind UE 5.9, and it would hide how Unreal works from a developer who is learning it. A visible game window during `run` and `shot` is acceptable. Design: docs/superpowers/specs/2026-12-15-agent-verification-tooling-design.md.

## Open decisions

- How do combat numbers (Attack, Defense, HP) turn into outcomes? Points, sizes and squad composition are decided (see below).
- What winning conditions come after destroying the enemy Team?
- What multiplayer modes should the game support beyond two players on a local network?
- When should hand-authored animations replace the generated clips?

## Follow mode (2026-12-15)

F toggles a follow mode in the controller. The active dummy leads; the others walk to formation spots behind it using plain movement input from `ASandboxDummy::Tick`, with `bRunPhysicsWithNoController` so unpossessed dummies move. No AI controller or navmesh. Followers walked straight until 2026-12-22 (see Random map generator). The arena was enlarged from 20 m to 40 m for longer test walks.

## Controls, stances and move orders (2026-12-15)

Stances, Z/X/C, G and follow toggling were replaced by commander-first controls (top of this page).

Chosen after a HUD/controls discussion; all implemented in source.

- Jump is Space (gamepad A); crouch is hold Left Ctrl (gamepad B). The Stickman has no crouch animation, so crouching shrinks the capsule (96 to 60 cm half height) and squashes the mesh to 65% height. Replace with a real animation later.
- Dummies the player is not controlling have one of four stances: Idle, Defend (holds position, crouched), Attack, Follow. Hotkeys Z, X, C and F (F toggles Follow). Attack had no behaviour until enemies arrived (see Combat v1).
- Orders reach the "command group", revised 2026-12-15: it starts empty and Shift + 1-8 adds or removes a group, so F/G reach only the selected groups (never the controlled one), and Z/X/C reach the selected groups or, with none selected, the controlled group. Choosing a group with a plain number key or Tab clears the selection. Before this, it defaulted to everyone and Shift removed a group, which made Shift-selecting do the opposite of what players expect.
- G sends the command group to the point under the crosshair (floor only, normal.Z >= 0.7), spread on a 120 cm ring. A move order overrides the stance until arrival, then the stance resumes. A new stance order cancels a walk in progress. Dummies walked straight toward the goal; on generated maps they now path round obstacles (see Random map generator).
- Taking control of a dummy pauses its stance; it keeps the stance and resumes it when released. The Follow stance replaced the old separate follow flag.
- HUD: squad strip bottom-left (colour, slot, stance, YOU, "not commanded"), stance tag over each AI dummy, flags with lines for move goals, a crosshair and key hints.
- Not built: the Q radial order wheel from the proposal (hotkeys cover it for now) and a ground ring preview while aiming.

## Team creation rules (2026-12-15, revised: command slots and selections)

Supersedes the first version (per-character team, Small/Medium/Large at 50/100/200 points). Players now buy up to 8 selections (command slots) with 1,200 points: exactly one Commander plus groups and units, each 150 points. A selection spawns several characters (Small Group 4, Medium Group 3, Large Unit 1, Commander 1) because the player commands whole formations, not individuals; character count per team varies (8 to 29) while controllable selections stay at 8. See game-design.md.

- A selection holds one size only; mixed-size groups are impossible by construction. Each selection type carries one character stat preset. The Commander has its own preset (Large numbers, Medium size, 4.5 m/s) so customization can replace it later without changing the structure.
- The Commander is its own selection type, so it is never an ordinary Medium; at most one per team is enforced in `TryAdd`.
- Editing allows incomplete teams (`Validate`); `IsReadyForCompetitivePlay` additionally needs one Commander, all slots filled and the whole budget spent, compared with the configured `MaxCommandSlots` and `PointBudget` rather than literal 8 and 1200.
- Add rejection order: invalid selection, second Commander, no free slot, over budget.
- The presets and the budget live in a `UDeveloperSettings` class (Project Settings, saved as text in Config/DefaultGame.ini) rather than a Data Asset. Reason: no binary asset to merge or track in LFS. Switch to a Data Asset if different rulesets per match are needed.
- Rules are passed into each `FSkirmishTeam` call instead of read from a global, so tests and future match code can use any budget.
- Configuration is validated by `FSkirmishRules::Validate` (positive budget, slots, costs, counts, HP, speed; Commander is one Medium character; size matches the type). It is checked in team validation and logged when edited in Project Settings. An invalid add is refused rather than clamped.
- Speed is stored in cm/s (Unreal's unit); `GetSpeedMetersPerSecond()` converts.
- Stat values are first guesses from the design brief and need playtesting. Stat meanings for combat are undecided.
- The sandbox keeps controlling characters individually: the builder and `-SandboxTeam=` (now selection syntax, e.g. `C1,S3,M2,L2`) expand selections into characters through `BuildRoster`. Group control, formations and following cameras are not built. The sandbox no longer requires a complete team.

## Group control (2026-12-15)

The player controls a whole selection, not a character. Implemented as: the group's anchor (first living member) is the possessed pawn and carries the camera; every other member follows the anchor at an offset from `SkirmishFormationOffsets` (square for 4, triangle for 3). Orders (stances, Follow, move) are given to the anchors of commanded groups and members follow them, so the existing order code stayed; command-group membership is now per group.

- Reason for anchor-as-pawn instead of a new group actor: smallest change that gives group movement with the existing character movement, camera and tests. A dedicated formation-anchor actor can replace it when the camera should sit behind the group centre; `UpdateFollow` and the group accessors are the seam.
- Formation shape follows the *current* member count, so survivors re-form after a loss; nothing removes members yet (no combat).
- Colours, card numbers and the 1-8 keys follow groups (command slots). Characters in a group share the group's colour.
- The no-builder default (and most pre-existing tests) still spawns four independent Medium dummies, each a group of one.
- Known limits: members use simple follow-the-spot movement (no collision avoidance or rotation to the group heading), the anchor stands at the front corner of its formation, the camera is not centred on the group, and a loss of the anchor has no hand-over because nothing can die yet.

## Team builder screen and sized spawning (2026-12-15)

- The builder is a HUD-drawn screen (canvas rectangles and text, mouse hit boxes stored per frame, plus keyboard shortcuts), matching the existing HUD. No UMG widgets: simpler to read and test, can be replaced when a designed UI is wanted.
- Size scale is S 0.5, M 1.0, L 1.5, from the request. A Medium is the old dummy (450 cm/s, 96 cm half-height), so the old sandbox is "four Mediums".
- A stat is the real speed: `MaxWalkSpeed` equals the stat in cm/s, and the old follower speed bonus (520 vs 450) was removed. A Large leader will outrun nobody and a Small follower can outrun a Large leader.
- Jump velocity scales with the square root of body scale so jump height follows size; camera arm length scales linearly. These are presentation calls, easy to change in `ApplySize`.
- Characters are numbered by team order (slot = index); colours cycle through eight. Placed-in-level dummies are removed at match start so the team is the whole squad.
- Not built: a live 3D preview while building, a second team, saving teams.

## Group third-person camera (2026-12-15)

The camera orbits the centre of the controlled group, not the anchor, and its distance depends on the group: Commander and single units close (300 cm x scale), groups further back (440 cm x scale + 1.6 x formation radius). Camera lag gives it body-like weight. The numbers live in `ASandboxController::UpdateGroupCamera` and are untested by feel.


## Group cohesion (2026-12-15)

A group moves as one body: every member's walk speed is capped at the slowest member's (`SetGroupSpeedCap`, refreshed every controller tick so a lost member updates it). Followers steer by the anchor's velocity plus a correction toward their formation spot, so they match its pace with no steady-state lag, and get a 30% catch-up boost when more than 1.2 m off the spot. Previously members followed at their own speed with distance-proportional input, so they trailed about 2 m behind and faster ones outran slower ones.


## Stances persist (2026-12-15)

A stance is set by an order and stays until another order replaces it, whether or not the player is controlling that group. Taking control of a group no longer resets it to Idle; it only cancels a move order in progress. With no groups Shift-selected, the stance keys act on the group the player controls (so "control unit 2, press Attack, switch to unit 5" leaves unit 2 attacking); with a selection they act on the selected groups only. Follow and move orders still need other groups selected. A Defend group the player is walking keeps its members standing, so the group keeps pace, and they crouch again when released. The HUD card of the controlled group shows its stance.

## Gamepad bindings

The Xbox layout is in `Config/DefaultInput.ini`. LB and RB cycle groups through `SelectPrevious` / `SelectNext`, which wrap like a carousel. The right stick uses separate `LookYawRate` / `LookPitchRate` axes (140 and 100 deg/s at full deflection, times delta time) instead of the mouse `LookYaw` / `LookPitch`, because a mouse sends per-frame deltas and a stick sends a held deflection. Menu is one handler (`GamepadMenuPressed`) that starts the match in the builder and returns to it in a match: two separate bindings on one key would fire both in a single press. Builder button clicks stay mouse only; group selection has the L3 wheel and D-pad Right (see gamepad, phase 5).


## Combat v1 (2026-12-17)

Attack stance now does something. Enemies are static `ASandboxEnemy` blocks spawned by the game mode (not combatants). Ranged attacks are real projectiles (`ASandboxProjectile`), as requested; ranged units walk into range, then stand and fire; melee units walk until adjacent. Per-size damage, range and attack toggles live in `FSkirmishCharacterStats` so they can be tuned in Project Settings without code. Only AI-driven units attack; the unit the player controls does not. Group anchors steer, members shoot from their formation spot. Projectiles fly straight at the target's position at fire time and ignore pawns.

## Random map generator (2026-12-22)

Every match is played on a new 200 x 200 m map. Spec: docs/superpowers/specs/2026-12-22-map-generator-design.md.

- Own C++ generator, not PCG graphs or hand-built chunks. The map is plain data first, so hundreds of seeds are tested without opening the game.
- A free random map: nothing is mirrored or balance-scored. Two start zones, an 8 m route between them and a connectivity check keep every seed playable.
- The seed is shown on screen and logged. Maps are not saved; the seed is enough for the same build and rules.
- The flat arena stays behind `-SandboxFlatArena` and in most tests.
- Scenery is built from simple shapes in the gate kit's colours. `MeshOverrides` swaps a kind for a real model without touching the planner.
- A* over the plan's own 1 m cells, not a navmesh. The plan already knows every blocker and slow cell, so paths can be computed from data and tested without a world. It needs no navigation build after each new map and no AI controller, which the dummies do not have. The cost: paths know only planned objects and living enemy blocks, not anything else placed in the world, and units do not avoid each other.
- Slow ground: water and brush or rubble patches halve speed, for the controlled unit too. A group goes at its slowest member's speed. Paths go round slow ground when that is quicker.
- Line of sight: a unit attacks only what it can see. A blocked leader moves until it can; blocked members hold fire in formation. There is no bonus for high ground; hills just hide and block.
- Fences block sight and shots only up to their own 120 cm height. Taller lines pass over.
- Water is shallow (bed -50 cm) and can be walked through anywhere.

### Choices made while building it

The agent made these while carrying out the plan; the project owner reviewed the list and asked for it to be recorded on 2026-12-22. Each can be overruled. The last sentence of a point says what changing it takes.

How the game plays:

- The 8 m route and the start zones are kept clear by exact distance to each object's footprint, not by map cells. Changing it allows slightly more objects near the route.
- Path clearance is measured from an obstacle's real footprint, not from blocked cells, so every unit size can use a legal 4 m gap. Changing it means reworking the path grids.
- A move order is dropped after 3 s without progress, so no unit pushes forever. Since 2026-12-25 a friend in the way is stepped round first, up to four times without getting 2 m nearer the goal. Followers have no such limit. Remove the limit in `ASandboxDummy` to change it.
- A unit searches for a new route at most every 0.5 s, or when its goal moves more than 2 m, even after a failed search.
- A follower keeps its normal formation spot whenever the ground there can be stood on, even if another group's unit is on it. It may push against that unit.
- A leader without a clear shot searches for a nearby spot that has one, and rests when there is none. Walking straight at the enemy never gains sight on the flat arena. Removing the search brings that back.
- In a ranged group often only the leader is close enough to fire, because it stops at the edge of its range. This rule is older than the map work and was left alone. Stopping the leader one formation depth closer would let the others fire; that is an open balance choice.
- A map is generated behind the first team builder screen. It does not use up the next match's seed. Remove the `EnsureBackdrop` call to change it.

How it is built:

- Road, river and pond sizes and the noise values are constants in `MapTerrain.cpp`. Only the limits named in the design are in Project Settings. Move them there if they need tuning.
- `FMapRules::Validate` caps the map size, the object counts and the slope (44 degrees), so bad settings cannot hang the game or make hills units cannot climb. Raise the caps if a larger map is wanted.
- The flat arena and the generated map share one lighting setup, `CreateSandboxSky`.
- Frame rate was measured in matches started with `-SandboxTeam=`, because pressing Start needs a person. Measure again by hand to confirm it.
- Small issues found in review and judged harmless were left. The noticeable ones are in the known limits of [current state](current-state.md).

How the work was done:

- It was built directly on `dev`, without a worktree, as AGENTS.md requires.
- While commit signing was locked, work continued on staged snapshots that were reviewed first and committed later. Because of this, 6b2a1a0 and 6857701 may not build from a clean checkout; 1bb6522 fixes that.
- The documentation commit was checked in the final review of the whole feature, not in a review of its own.

## UMG match HUD (2026-12-22)

The owner asked for the in-match HUD to be built with Unreal's widget editor, following the skirmish concept. C++ base classes hold the data and `WBP_*` assets hold the look, so the layout can be restyled without code. This replaces the canvas squad strip; the team builder stays on the canvas for now. Python cannot edit a widget tree, so an editor-only module generates the first version of each asset and never overwrites one. The order buttons show the real orders rather than the concept's abilities, and are key-driven because the mouse steers the camera. Score, timer and objectives are left out until match rules exist.

## Action camera, phase 1 (2026-12-22)

- Framing comes from the expected formation, not from where members are, so a straggler changes nothing but a bounded part of the focus. This replaces the distances in the 2026-12-15 entry.
- The controller does zoom, switch travel, recentre and wall avoidance itself; each character keeps its own spring arm. A dedicated camera actor was not needed.
- Near switch: within 15 m and nothing on the camera channel between the two views. Anything else cuts. Both numbers are tunable.
- Characters ignore the camera channel.
- Zoom is a position between the default and the limits, so it carries over between groups and never has dead notches. A new match resets it.

## Tactical view, phase 2 (2026-12-22)

- One camera for both views: the tactical view blends distance, framing and pitch on the group's spring arm. No second camera, possession change or time change.
- Cursor mode is Unreal's "game and UI" input mode, so game keys stay live. The cursor hides only during a drag.
- Tactical pitch is remembered between entries within a match. Heading is shared by both views.


## Recipients and contextual orders, phase 3 (2026-12-22)

- Recipients remain the controller's command mask. A named follow leader is stored per group beside it; the stance stays Follow.
- A priority attack lives on each member of the group and ends with the anchor's: target gone, or nowhere to attack it from. A new move or stance, or taking control, drops it.
- Priority targets need sight from any living friendly unit, at any range. An unseen enemy reads as whatever is behind it, so the cursor gives nothing away.
- Clicking your own group changes nothing. Shift toggles a click and adds a box.
- The left button selects only in tactical view; in action view it is left free (since 2026-12-26 it attacks there).

Sandbox visibility gaps: every enemy block, its health bar and its minimap dot are still shown whether or not anyone can see it. Competitive visibility belongs to the match prototype milestone.

## Placement and facing, phase 4 (2026-12-22)

- One function plans the preview and the order; the order is planned again at release, never from the cached preview.
- A facing lasts after arrival until a new order, stance or possession; settled members turn with their anchor.
- Stationary non-recipient groups take room. The controlled group and groups on the move do not.
- Playtest values: 1 m between footprints, 20 m line width, 3 m adjustment, 1 m of drag before it counts as facing.
- Arrival tolerance is that of movement: an anchor stops within 50 cm of its spot.
- G keeps the centre-screen shortcut and has no preview.
- The flat test arena has no path data: only its edge, units and enemy blocks are checked there.

## Gamepad, phase 5 (2026-12-22)

- In the tactical view the right stick's up and down moves an aim reticle along the screen's centre line, not the camera's tilt: the centre is always the controlled group, so no ground order could be aimed there. Tilt stays on the mouse.
- Unreal's viewport negates `Gamepad_RightY`, so with the mapping's -1 scale `LookPitchRate` receives +1 for stick up.
- The wheel is aimed once both stick axes have arrived, so releasing a diagonal keeps the lit entry.
- A stick or trigger below 0.3 does not count as using the controller.
- An arrival facing gives way to attacking and to following a group that moves off.
- Where the mouse is not captured (tactical view, builder), 4 pixels of cursor travel hands control back to the mouse.
- A held order takes its facing only from the device that pressed it.
- Travel direction for placement is measured from the formation's middle; under 1 m of travel a group keeps its facing.

## Match menu and tactical tap (2026-12-26)

The [design](superpowers/specs/2026-12-25-command-controls-design.md#menu) sets the four entries, that the match runs on, and that Q taps or peeks. Made by the agent, open to change:

- The controller's Menu button opens the match menu instead of leaving at once: it was the pad's only way out.
- Q held for 0.25 s or more is a peek. Any press while the view is up leaves it at once.
- Opening the menu ends a peek, because the release of Q goes to the menu.
- `bTacticalViewToggle` is gone from the project settings; tap and hold replace it.
- In the editor Esc still ends Play. That is an editor shortcut handled before the game, and the game does not override it.

## Left click attacks (2026-12-26)

The [command controls design](superpowers/specs/2026-12-25-command-controls-design.md) left these open; the owner has not confirmed them.

- A shot by hand ends at the unit's ranged reach, like the units' own fire. Without that the player could hit enemies across the map.
- Leaving a group on hold fire always means Defend, even in the middle of a fight: hold fire means it never attacks on its own.
- The Commander always defends where it is left, never chasing the enemy it last attacked.
- Bodyguards stop once the enemy is more than 8 m from the Commander, and join again on its next attack.
- A bodyguard that finds no way to attack an enemy leaves that enemy alone for 10 s, then may try again.
- A Commander left on Defend shoots on its own, and its followers join those attacks too: the design says they attack whatever the Commander attacks.
- Only the player's own clicks count as "you attacked" when a group is left; what its units shot on their own does not.

## 2026-12-27: how the new rules run in the game

Calls made while building, for the owner to revisit:

- Nothing is struck through something solid, contact included, and a Group shoots with whichever figure has a clear line.
- A right click or controller order on an enemy with no Group selected picks it as the controlled Group's target.
- Standing enemy figures block the player's paths; the enemy plans on the bare map.

## 2026-12-27: melee Groups engage what they see

The owner reported melee units standing in guard after an attack order while enemies were in view. The cause was two first-guess limits: a melee defender (which every finished attack order becomes) left its spot only for an enemy within 3 m, and a melee attack-move stopped only for one within 8 m. Both are now the unit's own sight distance (16 m per Sight point), for enemies the Team sees. A defender measures it from its post, which bounds the chase, and returns when nothing is left there. Followers still keep their formation spot, ranged units still hold theirs, and Hold Fire still stops everything. This replaces the 3 m and 8 m figures in the command controls and core rules adoption specs.

## Stickman removed (2026-12-27)

The owner asked for the Stickman to be removed completely and for the models to stand in a lineup on the initial screen, read as the editor's startup level. A unit with no model borrows the Dwarf Warrior at the plain dummy's size, so capsule, spacing and speeds are unchanged and Elves stay usable from the command line and tests. The earlier Stickman entries above are history.

## 2026-12-28: match HUD redesign

Owner's choices: the "Battle Captain" layout ([design](superpowers/specs/2026-12-28-hud-battle-captain-design.md)), a forecast with verdict and reasons only, "barely" under a quarter health, seen enemies named, no figure counts, keyboard and mouse first, the flanking rule unchanged for now.

Calls made while building, for the owner to revisit:

- The key guide's state is kept while the game runs and is not saved.
- The forecast sits lower than planned so that a full enemy list does not cover it.
- The controlled Group's card reads "You" rather than what it is doing.
- Enemies over heads show their name and a bar, no longer health numbers.

## 2027-01-01: Skeleton Archer 03 rough shape

The owner approved the silhouette and proportions. The front and profile drawings rule; the rear drawing does not mirror them, so its 95% overlap gate is waived for this unit.

The owner passed the finished model "for now" the same day. The differences in the unit README (jaw line, brows, straight fingers, faint bands) are accepted and may be revisited.

## 2027-01-01: Skeleton Archer 03 key poses

The owner approved the key poses and chose the Elf archers' shot timing (80 frames, release at frame 58) over a shorter one, so the existing arrow hide and fire frames in Unreal apply.

## 2027-01-01: Skeleton Archer 03 motion

The owner passed the full motion "for now". Known at approval: the string crosses the drawing forearm at Shoot frames 33 to 35, and the fingers open as one stiff piece.

## 2027-01-02: Skeleton Archer 03 in Unreal

The owner started stage 7 with this model as the Undead archer. The game has no Undead army, so the class exists without an army role; adding the army (rules, menu button, emblem, portraits) is a separate decision still open.

## 2027-01-02: Skeleton Archer 03 merged as it is

The owner asked to finish and merge the unit as it is, without an Undead army or a temporary way to play it. The stage 7 play test was not done.

## 2027-01-02: Boar Rider from a Meshy model

The owner made the Boar Rider model with Meshy, counts its modeling as approved and asked to run the remaining stages on it as a test. This is an exception to the art standard's rule against generated meshes, for this unit only. In the game it keeps Meshy's texture in a material of its own, as the Ent does: one color per face broke up the rune emblems unless the triangles were more than doubled, and still left them jagged. The owner approved it in game on 2027-01-02.

## 2027-01-02: The Ent is the Elves' Brute

The owner supplied a finished Meshy model as approved, then approved its key poses and full motion, with arms brushing his own leaves accepted. For him only, the art standard's ban on generated meshes is lifted and a third worktree was allowed. In the game he needed three things other units do not: his own textured material, because face colors lost his eyes; his attack layered from `pelvis`, because the smash drops the hips; and an exporter that accepts a unit with no separate gear. Play approval is pending.
