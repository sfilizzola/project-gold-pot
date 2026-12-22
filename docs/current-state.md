# Current state

Last reviewed 2026-12-17. Verification below was observed with `scripts/ue` on this date.

## Goal

Build a PC-first third-person tactical skirmish prototype. One player will eventually switch between members of a small squad and issue orders to units they are not controlling. Opposing players are intended to use squads built with equal points budgets. The [visual target](art-direction.md) is low-poly fantasy. [Dwarves and Orcs & Goblins](art-direction.md#faction-concepts) have initial concept sheets. Each unit in both rosters has a Tripo reference and prompt. The prototype still uses placeholder art. The final name remains open.

The [ruined gate handoff](maps/gate/README.md) is ready for a separate map study. The plan SVG parsed successfully and all 11 proposed scenery bounds cleared the outer wall faces in a Python coordinate check. No level or meshes have been built for this study. Unreal verification remains pending.

## Map generator (2026-12-22, in progress)

The plan step (`PlanMap`) and the build step (`AGeneratedMap`: ground, water, objects, edge walls, light; `MeshOverrides` in Project Settings > Game > Map Generator Rules) are in source. The game does not use them yet: play still starts on the flat arena.

`scripts/ue build` BUILD PASS and `scripts/ue test` TESTS PASS: 43 passed. In headless tests planning took 1-2 ms and building 10-36 ms (no rendering). The agent saw top and ground-level screenshots of seeds 5 and 12, taken with a temporary uncommitted game-mode hook. A person has not judged the look or walked a generated map.

UE 5.9 editor builds gave large procedural meshes each other's cached collision. `UMapMeshComponent` avoids this by naming its mesh after its collision triangles. Use it, not `UProceduralMeshComponent`, for generated geometry with collision.

To handle when the game starts using the map: SandboxArena.umap holds a placed arena actor (floor, walls, sun, sky light) that must be removed or skipped.

## Implemented in source

- A native Unreal Engine 5.9 C++ project named SkirmishSandbox.
- The runtime game mode creates a 40 × 40 meter enclosed arena (enlarged from 20 × 20 for longer walks; the placed SandboxArena actor in the map picks the size up from the class) and spawns four dummies.
- The controller supports WASD movement, mouse look, direct selection with 1–4 and cycling with Tab. F toggles follow mode: the other three dummies walk after the active one and hold spots behind it (the HUD shows F: follow ON/OFF); switching the active dummy re-targets them.
- Each dummy is the Fab "Free Pack - Stickman (Rigged)" skeletal mesh (Content/Fab), tinted per slot through its `BaseColorFactor` material parameter. The pack has no animations, so `scripts/create_stickman_anims.py` generates Content/Characters/Stickman/A_Stickman_Walk and A_Stickman_Idle from the skeleton. The dummy plays them in single-node mode: idle when still, walk above 10 cm/s, play rate scaled by speed. The same script generates A_Stickman_Melee (right arm winds up overhead and chops, 0.6 s), A_Stickman_Shoot (both arms point forward with a recoil kick, 0.5 s) and A_Stickman_Defend (forearms folded up in a guard, looping). The dummy picks the sequence in `UpdateAnimation`: an attack in progress (played once when the hit lands or the shot leaves), then walk, then the guard for an AI dummy in the Defend stance, then idle. The state dump reports each dummy's `anim`; `-SandboxDefend` puts the AI groups in Defend like `-SandboxAttack` does for Attack.
- Space jumps and hold Left Ctrl crouches (capsule shrinks, mesh squashes; Defend dummies crouch on their own).
- Dummies the player is not controlling take a stance: Z idle, X defend, C attack, F follow. Shift + 1-8 selects which groups the orders reach (default none; a plain group switch clears it). G sends that group to the point under the crosshair; a move order beats the stance until arrival. Attack has no enemy to act on yet. See docs/decisions.md.
- The HUD shows a squad strip (slot colour, stance, YOU), stance tags over AI dummies, move-order flags and lines, a crosshair and key hints.
- The default and editor startup map is Content/Maps/SandboxArena.umap. It holds a placed SandboxArena actor (floor, walls, sun, sky light) and four SandboxDummy actors with Slot 0–3, all visible in the editor viewport. Play uses the placed actors; if a level has none, the game mode spawns them as before.
- An older editor preview level exists at Content/Maps/SandboxPreview.umap.
- scripts/create_sandbox_preview.py can create the preview through Unreal's Python plugin when the level does not already exist. It does not overwrite an existing level.

- Team creation rules (C++), revised 2026-12-15: 1,200 points, 8 command slots, exactly one Commander plus Small Groups (4 characters), Medium Groups (3) and Large Units (1), 150 points each. `FSkirmishTeam` adds, removes, counts (points, characters, slots), validates for editing and checks competitive readiness; `BuildRoster` expands selections into characters. Presets, costs, slots and character counts are editable in Project Settings > Game > Skirmish Team Rules (Config/DefaultGame.ini); invalid values are reported. See game-design.md and architecture.md.
- Group control: the player controls a whole group (keys 1-8, Tab). The group's anchor is possessed and the other members hold a square (Small Group) or triangle (Medium Group) around it; orders go to other groups as a whole; formation re-forms to the surviving member count. See decisions.md.
- Not implemented: collision-aware formation movement, Commander customization, combat (so no member can actually die in play), abilities, a full team UI, a second team and victory conditions.

- Team builder and sized spawning: play opens on a team builder screen (points bar, command slots, one row per selection type with stats, +/- buttons, Start). Start expands the selections into characters and spawns them; Small is half height, Large 50% taller, walk speed and HP come from the stats. B returns to the builder. Up to 29 characters; keys 1-9 and Tab select. Launch flags: `-SandboxTeam=C1,S3,M2,L2` (S/M/L groups and units, C Commander) skips the builder, `-SandboxOverview` views the squad from a fixed camera.

- Combat (2026-12-17): the game mode places 10 stopped red enemy blocks (100 HP, destroyed at 0) along the +X wall. A non-controlled unit whose stance is Attack targets the closest block: ranged units (Small, Medium, Commander by default) walk into range (10 m) and fire projectiles; melee units (Large by default) walk up to it and hit when adjacent. Group members shoot from their formation spot while the anchor steers. Damage, range, attack interval, melee reach, projectile speed, enemy count and enemy HP are in Project Settings > Skirmish Team Rules (`bRangedEnabled`, `bMeleeEnabled`, `RangedRangeCm` 1000, `RangedDamage`, `MeleeDamage`, `AttackIntervalSeconds`, `MeleeReachCm`; `EnemyCount`, `EnemyHitPoints`, `ProjectileSpeedCmPerSecond`). Defaults are guesses: damage S5 / M10 / L25 / Commander 10, 1 attack per second. Enemies do not fight back. The HUD shows each block's HP.

## Verification

Added 2026-12-17 (combat): `scripts/ue build` BUILD PASS (0 errors, 0 warnings), `scripts/ue test` TESTS PASS: 28 passed (new: Combat.AttackStanceHitsClosestEnemy: default attack types and 10 m range, ten 100 HP blocks at the edge, closest target, out-of-range walking, projectile fired and damaging, attack timer, melee only when adjacent, dead block removed). `scripts/ue run` RUN PASS. Not observed: a person playing it, a screenshot of the blocks or projectiles, group members shooting during play (the test world does not tick components, so projectile flight was stepped by hand).

Added 2026-12-15 in worktree camera-group-third-person: the camera is third person on the controlled group. `ASandboxController::UpdateGroupCamera` (every tick) orbits the centre of the active group and sets the arm length: a Commander or single unit gets 300 cm x body scale (close), a group gets 440 cm x scale + 1.6 x the formation radius (further back), eased with `FInterpTo`; the arm has camera lag (7) and collision. `scripts/ue build` BUILD PASS and `scripts/ue test` TESTS PASS: 27 passed (Team.PlayerControlsWholeGroups now checks a group camera is at least 1.3x a Commander's arm). Not observed: the look of the camera (`scripts/ue shot` failed in the worktree because LFS assets were not pulled: StickMan_M.uasset has an invalid package tag), or a person playing it. Distances and lag are first guesses to tune by feel.

Added 2026-12-15 in worktree group-control: `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 27 passed (new: Team.PlayerControlsWholeGroups, which spawns a Commander, a Small Group and a Medium Group, checks the anchor is the possessed pawn, that selecting a member selects its group, that the group keeps within 400 cm of the anchor while it walks 5+ m, that Tab cycles groups, that stance and move orders reach whole other groups, and that a destroyed member leaves three survivors; Team.FormationShapes). Two older tests were adjusted: the four-dummy fixture is now four independent Medium dummies again, and follow spots grew for bigger groups. Not observed: the game window, the look of groups in formation, the camera behind a group, or a person playing it.

Added 2026-12-15 in worktree team-selections (selection-based team rules): `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 25 passed. The 15 `Team.*` pure-rules tests cover the ten requested cases (Commander + seven Small / Medium / Large groups, mixed teams, second Commander, ninth selection, over budget, removal recalculation, incomplete team, team without a Commander) plus default values, invalid selection types, configuration validation, readiness following the configured rules, and the roster. The existing sandbox team tests (spawn with real speed, builder flow, 29-character team) were updated to selections and pass. `scripts/ue run` was run in this worktree and returned RUN FAIL because the Git LFS assets (Stickman, SandboxArena map) are unfetched pointers here; this is the known worktree limitation and not caused by this change, so the in-game run and screenshot of the new four-row builder were NOT observed. Not observed: the Project Settings page in the editor UI and a save to DefaultGame.ini. Stat values are untested design guesses. The earlier verification entries below describe the previous per-character rules.

Added 2026-12-15 in worktree team-spawn: `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 17 passed (new: Team.ParsesAndPrintsTeamText, Team.SpawnsSizedDummiesWithRealStats, Team.BuilderFlowAndBudget, Team.BiggestTeamsFitTheArena). The sized-spawn test measures real speed (walks each size for 1.5 s: within 5% of 600, 450, 300 cm/s). `scripts/ue run` (now with `-SandboxTeam=S2,M1,L1`) RUN PASS: scale 0.5/0.5/1/1.5, HP 12/12/27/54, resting heights 50/50/98/146. Screenshots observed by the agent: the builder screen (empty team, Start greyed) and a six-character overview showing S, M and L heights side by side with HUD cards. Not observed: a person clicking the + / - / Start buttons or pressing the keys in the builder (the click hit-test and cursor mode are untested; the controller calls behind them are tested), the B key, the look of 24 characters on screen, and walking or jumping feel at each size. A later run on merged dev found Team.BuilderFlowAndBudget failing (the test assumed an empty starting team; the builder reopens with the current team). The test was fixed and the full suite re-run: 17 passed. The overview shot was taken with a debug camera; the default follow camera still looks almost straight down.

Added 2026-12-15 in worktree team-creation: `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 13 passed (6 new `SkirmishSandbox.Team.*`: costs and derived maximums, single-size teams filling the budget, mixed teams including 4S+4M+3L and 12S+4M+1L, rejection over budget, removal, validation). A headless `scripts/ue py` read the settings default object and printed budget 1200 and HP/cost/speed for the three sizes (12/50/600, 27/100/450, 54/200/300); that script's exit still reported PY FAIL because the Stickman mesh is an unfetched Git LFS pointer in the worktree (SandboxDummy CDO load errors), unrelated to this change. Not observed: the Project Settings page in the editor UI, and a save of edited values to DefaultGame.ini. The stat values are untested design guesses.

Added 2026-12-15 in worktree jump-crouch-orders: `scripts/ue build` BUILD PASS and `scripts/ue test` TESTS PASS: 7 passed (new: Move.JumpAndCrouch, Stance.GroupOrdersAndPosture, Orders.MoveToPoint). A `scripts/ue shot` shows the new squad strip and hint lines. Not observed: a person pressing Space, Ctrl, Z/X/C, Shift+number or G; the camera-aim trace in `OrderMoveToAim` and the move-order flags in the HUD (tests call `OrderMoveTo` with a fixed point); the look of the squashed crouch.

| Check | Status |
| --- | --- |
| Editor target build | `scripts/ue build` returned `BUILD PASS` (0 errors, 0 warnings) with the current source, Xcode 27.3, UE 5.9. |
| Game launch and spawn | `scripts/ue run` returned `RUN PASS`: 4 dummies spawned inside the arena and slot 0 was possessed. |
| Automated play checks | `scripts/ue test` returned `TESTS PASS: 4 passed` (spawn inside arena, switching by index and Tab-cycle, only the possessed dummy moves, followers end within 450 cm of the leader and stop after toggling off). A `-SandboxAutoWalk -SandboxFollow` screenshot shows the three followers walking beside the leader with HUD "F: follow ON". The F key itself was not pressed by a person. The tests tick the movement components explicitly, because the bare test world did not run the engine's actor ticks. They verify the movement setup, not the engine scheduler. |
| Screenshot | `scripts/ue shot` captured the running game: HUD reads "Sandbox \| Active dummy 1 / 4" and a dummy stands on the checkered floor. |
| Editor view | Verified 2026-12-15 by opening the project in Unreal Editor 5.9: it loads SandboxArena.umap, map check reports 0 errors and the Stickman assets load. Placed dummies used to show the raw T-pose in the editor viewport; they now show the idle pose (checked through the live bridge: left hand z 131 before, 78 after). |
| Stickman walk cycle | Verified 2026-12-15 with `-SandboxAutoWalk` screenshots (side-on, mid-walk): legs stride with the knee flexing, arms hang and swing against the legs, the idle pose has arms down. Foot and hand shape, stride length and speed match have not been tuned. A person has not judged it. |
| Manual play check | Not done by a person. Colors, the walk cycle, mouse look and real keyboard input have not been judged. |
| Preview level | The .umap file exists in the workspace. Its appearance and contents have not been independently verified in this review. |
| Preview script | Python syntax was checked. `scripts/ue py` shows headless Python runs in this project, but the preview script itself has not been executed. |
| Live editor bridge | Verified 2026-12-15 against a real open editor (UE 5.9, pid from bridge.json): `live status` reachable; `live py` ran Python on the game thread and reported a raised exception with traceback and exit 1; wrong token and malformed requests were rejected; `live dump` returned an empty state outside Play and 4 dummies during Play (started via `LevelEditorSubsystem.editor_request_begin_play`); `live shot` failed outside Play ("no screenshot appeared", expected) and saved a correct screenshot during Play. `scripts/tests/selftest.sh` returned ALL PASS (live no-editor test skipped because an editor was open). |

## Observed during verification

- The first screenshot shows the camera looking almost straight down at the dummy, not over the shoulder. Not investigated yet.
- In the state dump, the possessed dummy rests at z = 98 while unpossessed dummies stay at their spawn height z = 110. Unpossessed characters appear not to settle onto the floor, likely because movement does not tick without a controller. Not investigated yet.

## Important distinctions

- Verified 2026-12-15 in a separate worktree: `scripts/ue build` PASS, `scripts/ue py scripts/create_sandbox_map.py` PASS, `scripts/ue test` 3 passed, and `scripts/ue run` loaded /Game/Maps/SandboxArena with the four placed dummies at z=98 (its only errors were port 8000 held by an open editor). The editor viewport itself was not screenshotted.
- The Entry map is still empty by design. Use SandboxArena.
- SandboxPreview is a separate editable inspection map. The current game mode still creates its own arena and dummies during Play, so playing the preview can produce duplicates. Use Entry for the current gameplay test.
- Preview dummies have default materials. Runtime colors are assigned by SetSlot.
- Stances and move orders exist, but there is no opponent, points system or network replication yet. Dummies do not path around obstacles.

## Next work

1. Open SandboxPreview in the Content Browser and inspect the figure proportions and arena scale.
2. Build the current editor target and run the manual play check in development-workflow.md using Entry.
3. Fix any visual or movement issues found and record the results here.
4. Agree on the first tactical order and its behavior before implementing it.

## Workspace notes

- The project is a Git repository. Git attributes for Unreal asset LFS are present. Config/DefaultEngine.ini carries an uncommitted local Android File Server section with a security token; keep it out of commits.
- Binaries, Intermediate, Saved and DerivedDataCache are generated locally and ignored.

- Sky: `ASandboxArena` now has a SkyAtmosphere component and flags its Sun as the atmosphere sun light, so the real-time-captured SkyLight has a sky source (fixes the "skylight requires a skyatmosphere, volumetric cloud or isSky mesh" editor warning). Build passes; the warning was not observed in the editor.

Added 2026-12-15 in worktree group-cohesion-commands: group speed cap and velocity feed-forward following (cohesive movement), and a command selection that starts empty with Shift + number adding groups. `scripts/ue build` BUILD PASS; `scripts/ue test`: TESTS PASS, 27 passed. The camera-arm assertion in Team.PlayerControlsWholeGroups had been failing before these changes because the bare test world never runs `PlayerTick`; the test harness now calls `UpdateGroupCamera` (made public) each frame. New or changed assertions that pass: orders reach nobody with an empty selection, a plain group switch clears the selection, only the selected group obeys, members' speed stays at or below the group's slowest, worst spread while walking under 320 cm. Not observed: a person playing it, so the feel of the group moving together is untested.

Added 2026-12-15 in worktree group-cohesion-commands: stances persist when control changes, and Z/X/C with no selection set the controlled group's stance. `scripts/ue build` BUILD PASS, `scripts/ue test` TESTS PASS: 27 passed (Stance.GroupOrdersAndPosture now checks: Attack set on the controlled unit survives switching away and back, a released defender crouches, selected-only orders). Not observed: a person playing it.
