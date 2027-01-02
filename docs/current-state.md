# Current state

Last reviewed 2027-01-02. Each verification entry below says what was observed on its date; older entries describe the source as it was then.

## Dwarf Meshy models (2027-01-02)

The owner reports the Boar Rider and the Commander as done and approved. Warrior 02, Berserker 03, Gate Warden 04 and the Forge Golem were generated with Meshy (120 credits, [task log](../SourceArt/Armies/meshy_tasks.md)) and saved as new `_Meshy.blend` files, **approved by the owner** as static models. Their weapons and shield are built by [gear.py](../SourceArt/Armies/gear.py). Not rigged and not imported into Unreal.

## Orc and Goblin Meshy models (2027-01-02, approved)

**Approved by the owner** on 2027-01-02 as static models: [Battle Orc 01](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Battle_Orc_01_Meshy.blend) (9,342 triangles with axe), [Goblin Wolf Rider 01](../SourceArt/Armies/Orcs_and_Goblins/Goblin_Wolf_Rider/Goblin_Wolf_Rider_01_Meshy.blend) (20,502 with blade), [Troll](../SourceArt/Armies/Orcs_and_Goblins/Troll/Troll_Meshy.blend) (20,460 with club), [Tuskwall Orc 01](../SourceArt/Armies/Orcs_and_Goblins/Tuskwall_Orc/Tuskwall_Orc_01_Meshy.blend) (10,212 with shield and polearm), [Worg Commander](../SourceArt/Armies/Orcs_and_Goblins/Worg_Commander/Worg_Commander_Meshy.blend) (21,681 with mace), 30 credits each. Weapons were cropped from the Meshy input images, built in Blender and painted from the front drawings; their sides and the back of the shield are flat colour. Repaired in Blender without Meshy: faces on the Battle Orc, Tuskwall Orc and Worg Commander, new hands for the Worg Commander (separate objects), and small texture faults. Known: thin slits at the sides of the Battle Orc's mouth and faint lines on the Tuskwall tusks. Checked in Blender: files reopen and textures are packed. Not rigged, scaled or imported into Unreal.

## Undead Meshy models (2027-01-02, approved)

**Approved by the owner** on 2027-01-02 as static models. Six static `_Meshy.blend` files under `SourceArt/Armies/Undead/`, 30 credits each: Crypt Guard 01 (9,048 triangles with spear and shield), Dread Rider 01 (20,232 with sword), Necromancer (18,494 with staff; six-digit hands fixed in Blender with four new fingers per hand traced from front.png), Skeleton Archer 02 (8,984 with bow and arrow), Ghoul 02 (9,000), Flesh Golem (20,000). Weapons were cropped from the Meshy input images and built by [gear.py](../SourceArt/Armies/gear.py). Checked in Blender: files reopen, counts are within the role budgets, textures are packed. Not rigged, scaled or imported into Unreal.

## Five Elven Meshy models (2027-01-02)

**Approved by the owner** on 2027-01-02: [High Archer](../SourceArt/Armies/Elves/High_Archer/High_Archer_Meshy_2.blend), [Ranger 02](../SourceArt/Armies/Elves/Ranger_02/Ranger_02_Meshy_2.blend), [Woodland Swordsman 01](../SourceArt/Armies/Elves/Woodland_Swordsman_01/Woodland_Swordsman_01_Meshy.blend), [Stag Rider 02](../SourceArt/Armies/Elves/Stag_Rider/Stag_Rider_02_Meshy_2.blend), [Oak Sentinel 01](../SourceArt/Armies/Elves/Oak_Sentinel/Oak_Sentinel_01_Meshy_4.blend). Approval covers these model files. Weapons and shields are separate objects beside each character. The High Archer and Ranger 02 bows and arrows come from their current masters; the Stag Rider saber and the Oak Sentinel spear and shield were built from the drawings. Oak Sentinel 01 came out right only when its gear was cropped out of the input pictures. Not done: fitting the gear into hands, scaling to roster height, cutting the rider from the stag, rigging, distance versions, Unreal import. The files are not committed.

## Boar Rider rebuild from a Meshy model (2027-01-02)

**Approved by the owner** on 2027-01-02 and merged into `dev`, as a test of the workflow. The owner supplied the finished model. It is cut into boar, rider and hammer, rigged, and passed the bend test. The owner approved the key poses on 2027-01-02. The owner approved the full motion on 2027-01-02. The distance versions are made and the new model is imported into Unreal on this branch, where it replaces the former one: it keeps Meshy's texture, the army check and the 18 Characters tests pass, and game screenshots show it. Known: its hooves slide at riding speed, as the former unit's did. Left for the full run: its `Content/` files. See its [status](../SourceArt/Armies/Dwarves/Boar_Rider/Rebuild/README.md).

## Ent from a Meshy model (2027-01-02)

**Approved by the owner** on 2027-01-02 and merged into `dev`. The owner supplied the finished model and approved the full motion. He has four distance levels, is in Unreal and is the Elves' Brute, offered in the team builder and the sandbox. Observed 2027-01-02: editor build (also with `-DisableAdaptiveUnity`), `scripts/ue test --changed` 124 passed, and screenshots of him textured, advancing, attacking and on his own portrait card. Not checked: foot sliding in motion, the distance switches, performance. Left for the full run: `Config/DefaultGame.ini` and the changed `Content/` files. See his [status](../SourceArt/Armies/Elves/Ent/README.md).

## Meshy unit skill (2027-01-02)

On `feature/meshy-units`. The [meshy-units skill](../.claude/skills/meshy-units/SKILL.md) generates units with Meshy from their drawings. Its unit and import tests passed (Blender 5.3.1). A Dwarf Commander trial cost 30 credits and came out at 5,000 triangles; the 9,000 target has not been tried. Unreal import of textured units is not supported yet.

## Meshy drawing review (2027-01-02)

The owner approved the [six-view gallery](images/units/meshy/README.md) on 2027-01-02. It replaces the separate five-view sets. Each unit has front, left, right, back, top and bottom drawings with loose gear beside the character at the corresponding angle. All 372 PNGs decoded at 1024 × 1024. The silhouette check found at least 30 pixels of clearance between objects. All gallery links resolved. Some underside views are angled. No Meshy import or Unreal play check was performed.

## Skeleton Archer 03 draft (2027-01-01)

First Undead unit, Skeleton Archer 03, is merged into `dev`: Blender stages passed; imported into Unreal and in the editor lineup, not play-tested. There is no Undead army, so no match fields it. See its [review](../SourceArt/Armies/Undead/Skeleton_Archer_03/README.md).

## Detached turnarounds and head studies (2027-01-01)

The [review gallery](images/units/turnaround-review.md) pairs 56 approved turnarounds and six Human concept drawings with detached equipment and six-angle head sheets. The Troll and three Battle Orcs supplied the existing pairs. The owner approved the 58 new pairs on 2027-01-01. Human side and rear details are interpretations. The gallery links and PNG checksums were checked. All 62 detached sheets measure 2172 × 724 and all 62 head sheets measure 1536 × 1024. Blender and Unreal assets are unchanged.

## Dense forests (2026-12-30)

Approved for dev. Generated maps target 9–14 walkable forests with irregular outlines and occasional clearings. The Windows editor build and all 220 changed-area tests passed. Across 50 seeds, forest coverage ranged from 16.9% to 24.5%. Every tested forest cell had tree cover. The game launched for playtesting.

## Order flags and command lines (2026-12-30)

The owner approved the feature for dev. All 233 changed-area tests passed and the Windows editor build passed with adaptive unity disabled. Normal-camera screenshots on generated terrain showed the routes before the fade and the flags remaining afterward. A tactical screenshot in the flat arena showed groups 1 and 2 with matching ground strips meeting the bases of their numbered flags. Check steep terrain, visibility through trees, and orders placed during arrangement in play.

## Battle Orc baseline for Army Production V2 (2026-12-31)

On branch `art/army-v2`. The owner approved the baseline on 2026-12-31. The [Battle Orc rebuild](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md) is the pilot for a more faithful drawing-to-model process. A new Blender script, `SourceArt/Armies/review.py`, renders a unit from fixed cameras beside its drawing and measures the outline match. The current Orc scores 81.21% front, 80.34% profile and 80.69% rear against the 95% minimum. Blender 5.3.1 ran the script twice with identical output, and `verify_orc.py` passed on a temporary copy. The master, FBX files and Unreal assets are unchanged. Unreal was not opened.

`SourceArt/Armies/reference.py` turns positions read off a drawing into a [measured specification](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#drawing-specification) and reports where the views disagree. The Orc specification, its must-match features and the answers to those conflicts were approved on 2026-12-31. No modeling has started.

`review.py` now also checks landmarks, widths, equipment, hue and unexpected parts, and `SourceArt/Armies/review_test.py` proves it by damaging copies in memory. All nine deliberate mistakes were caught and the untouched copy had no failures (Blender 5.3.1, 2026-12-31). The current Orc has 67 failed, 50 passed, 7 not applicable and 4 blocked [checks](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#validation-checks). The owner approved the checks on 2026-12-31, with the limits provisional until the quality gates are set.

The rebuild's gray [rough shape](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#rough-shape) was approved on 2027-01-01 and is built on a copy. The drawing shows two axe sizes, so the owner chose the profile's and set the front and rear minimum to 92% for this unit. The [finished model](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#finished-model) is rebuilt to the [facet rule](../SourceArt/Armies/Army_Art_Standard.md#rebuild-the-drawing-facet-by-facet). The owner approved it on 2027-01-01, and the rig and bend test passed the same day. The key poses and full motion of seven new actions are approved. Three distance versions (2,980, 1,390 and 596 triangles) passed the agent gate. Outlines are 92.2% front, 95.1% profile and 92.1% rear (5,434 triangles). An [import into an empty test project](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#unreal-test-import) passed on 2027-01-01: bones, colors, actions and automatic switching work. He is now [in the game](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#in-the-game-on-this-branch), approved by the owner on 2027-01-01 and [compared with the former Orc](../SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/README.md#former-and-new-compared). The build and the character and army tests passed, and frame time did not change measurably.

Three project skills in `.claude/skills/` cover [reading the drawing](../.claude/skills/character-reference-analysis/SKILL.md), [modeling](../.claude/skills/character-modeling/SKILL.md) and [checking against the drawing](../.claude/skills/reference-validation/SKILL.md). `SourceArt/Armies/shapes.py` builds named, closed pieces and passes its own test. On 2026-12-31 two fresh agents were given ordinary requests and pointed at this branch. Both found the skills through AGENTS.md and finished their trial. Automatic listing of the skills in a new session has not been tested. The owner approved the skills on 2026-12-31.

`SourceArt/Armies/gate.py` runs the automatic checks for a stage of the art guide and keeps the gate closed while anything is open. [Quality gates](../SourceArt/Armies/Quality_Gates.md) lists the limits and their reasons. `gate_test.py` broke copies in 11 ways and each one tripped only the right check (Blender 5.3.1, 2026-12-31). The owner approved the gates and their limits on 2026-12-31.

The [army art guide](../SourceArt/Armies/Army_Art_Standard.md) is at version 2, with a [toolkit page](../SourceArt/Armies/Toolkit.md) for commands, resuming, diagnosing, the `blender-image-to-3d` skill and a proposed rollout. The owner approved it on 2027-01-01, with no next unit chosen yet. Every command in it up to the Unreal import was run on the Battle Orc on 2027-01-01 (Blender 5.3.1). That run found and fixed three faults: `gate_test.py` failed on the renamed `Original.blend`, one of its deliberate mistakes did nothing on the new Orc, and `motion.py` would have skipped the weapon check for anything not named "axe". The Orc's results did not change.

## Steam multiplayer and guest rejoin (2026-12-30)

Built on `feature/steam` from the [plan](superpowers/plans/2026-12-30-multiplayer-stage3-steam.md) and [multiplayer design](superpowers/specs/2026-12-28-multiplayer-network-design.md):
- Enabled `OnlineSubsystemSteam` and `SteamSockets` with `SteamSocketsNetDriver` primary and `IpNetDriver` fallback (`Config/DefaultEngine.ini`, `ProjectVersion=0.3.0` in `Config/DefaultGame.ini`, AppID 480 for testing).
- Added `USkirmishSteam` (`Player/SkirmishSteam.*`) for invite-only 2-slot Steam lobbies, the Steam invite overlay, relay-only connections (ICE disabled so IP addresses are not shared), and invite prompts while in a match. Local `scripts/ue` test commands pass `-nosteam` so they keep using `IpNetDriver`.
- Updated Host Wait (`WBP_HostWait`) with an **Invite friend** button and Steam/IP fallback copy, and Main Menu (`WBP_MainMenu`) with a **Rejoin match** button shown when a rejoin URL under 60 s is stored in `GameUserSettings.ini`.
- Added mid-match guest drop handling (`USkirmishVersusComponent::Drop`/`AdvanceAway`, per-match `?Rejoin=` token in `ASkirmishGameMode::PreLogin`/`AcceptGuest`, 60 s host pause with countdown notice, 3 s resume countdown after map checksum, intentional leave via `ServerLeaving`).
- Added `scripts/ue net --drop` (`cmd_net.sh`, `check_net.py`, `-SandboxNetRejoin`) to test hard-killing the guest mid-fight, host pause, rejoin from the main menu, kept figures, and resumed play.

The owner approved the merge into `dev` on 2026-12-30 to play test it on Windows. Nobody has played it yet, and it has not been built on Windows.

Observed on macOS in `worktrees/steam`:
- `scripts/ue build` passed (0 errors, 0 warnings); `-DisableAdaptiveUnity` build succeeded.
- `scripts/ue test --changed`: 303 tests run, 302 passed, 1 failed (`UI.Builder.Facts`, pre-existing on `dev`), 0 not completed. `BOUNDARIES PASS: 0 known violations`. Files left for the full run: `Config/DefaultEngine.ini`, `Config/DefaultGame.ini`, `Content/UI/WBP_HostWait.uasset`, `Content/UI/WBP_MainMenu.uasset`, `SkirmishSandbox.uproject`, `Source/SkirmishSandbox/SkirmishSandbox.Build.cs`.
- `python3 -m unittest scripts/tests/test_check_net.py`: 20/20 passed.
- `scripts/ue net 240`: `NET PASS` (83 cm max separation, 2.6 corrections/min, 4,824 B/s avg, 8,454 worst).
- `scripts/ue net 240 --lag`: `NET PASS` (222 cm max separation, 3.1 corrections/min, 5,439 B/s avg, 8,468 worst).
- `scripts/ue net 300 --drop`: `NET PASS` (host paused on `kill -9`, kept all figures, resumed on rejoin; 51 cm max separation, 0.0 corrections/min, 5,243 B/s avg, 8,325 worst).
- Screenshots inspected: `WBP_HostWait`, `WBP_Join`, `WBP_MainMenu` at 1280×720.

Not checked:
- Live Steam play test on Windows between two Steam friends (Host -> Invite friend -> Accept invite -> check `SANDBOX_STEAM connected relayed=1`, drop/rejoin over Steam, invite while in solo match).
- `Orders/GroupCommandComponent.cpp` (740 lines) is over 600 lines and probably needs a refactor.

## Windows and macOS launch workflow (2026-12-30)

After integrating dev 317d720, the clean Win64 editor rebuild passed with adaptive unity disabled. Git Bash ran `scripts/ue build`, `scripts/ue test --changed` (146 passed, including 98 with warnings) and `scripts/ue play` (WBP_MainMenu logged). The selector left Content/Maps/SkirmishArena.umap for the full run. Simulated Mac tools verified launcher arguments only. A native Mac build and play check remain open.

## 2026-12-30 — Arena shadows

The floor and walls no longer cast dynamic shadows. Shadow casting is disabled on the 15 editor lineup actors only. The Windows editor build passed with adaptive unity disabled after fixing MSVC name collisions and explicitly disabling pathfinder copies. A fresh headless editor verified all 20 settings and Map Check reported zero errors and warnings. The Windows Map and Characters automation run completed with exit code 0 (56 tests). Manual play was not checked.

## Order menu and Charge (2026-12-30)

Built from the [design](superpowers/specs/2026-12-30-order-menu-design.md): the order bar is the menu (`T` `E` `V` `C` `X` `F` `H`) with a title line, `T`/`E`/`V` are placed by the same key or a left click, `C` is the new Charge order, Hold fire keeps the selection, and picking an enemy without sending the Group is gone. The behaviour is in [game design](game-design.md).

Merged into `dev` on 2026-12-30 after the owner played it with `-SandboxStand` and approved it.

Observed:
- `scripts/ue test --changed`: 359 tests, 1 failed, 0 not completed. The failure is `UI.Builder.Facts`, which already fails on `dev`. Boundaries: 0 violations.
- The `-DisableAdaptiveUnity` build succeeded.
- `scripts/ue net 240`: passed; 0.0 Guest corrections a minute, at most 66 cm apart, host to guest 4329 bytes/s average and 8213 worst.
- One `scripts/ue shot` at 1280 x 720: seven buttons with their letters, the title over them, `X` and `F` greyed with nothing selected, clear of the minimap and the screen edges.

Final review fixes, same day: a charge turns on an enemy it had given up as unreachable once that enemy reaches it, and a direction already held when an order is given no longer cancels it (let go and press again). Both tests failed first. Observed: `scripts/ue test --changed` 359 tests, 1 failed (`UI.Builder.Facts`, as above); the `-DisableAdaptiveUnity` build succeeded; `scripts/ue net 240` passed with 0.0 Guest corrections a minute, at most 127 cm apart and 6235 bytes/s average (8335 worst). A held key on a Guest or a gamepad stick was not tried by hand.

Not checked:
- The owner did not report which orders were tried. No match against the computer opponent was played by hand.
- The Selected and Waiting looks of the bar were checked by tests, not seen.

## Git flow with visible worktrees (2026-12-30)

`scripts/ue test --changed` now runs only the areas a branch touched since it left `dev`, never the full suite, and the log fixtures of the script tests are tracked. Rules and steps are in the [workflow](development-workflow.md#branches-and-worktrees).

Merged into `dev` on 2026-12-30 after the owner's approval; old branches and worktree entries removed, `staging` created from `main` and pushed. `UI.Builder.Facts` must be fixed before the first release, which needs the full suite to pass.

Observed in `worktrees/git-flow`, before the merge:
- 760 LFS files downloaded, none left as a pointer.
- `scripts/ue build` passed; `scripts/ue run` passed with 9 figures.
- `scripts/ue test`: first run 466 listed, 3 failed, two of them on `CachedAssetRegistry` file errors in the new folder; second run 1 failed (`UI.Builder.Facts`, which already fails on `dev`).
- With a temporary edit in `Sight`, `scripts/ue test --changed` built and ran only the 32 `Sight` tests; all passed.
- With the worktree present, the main folder's `git status` was clean and `scripts/ue build` passed.
- `python3 scripts/tests/test_select_tests.py` passed; `bash scripts/tests/selftest.sh` had only the known `shot` failure.

Not checked: the owner has not opened the worktree's project in the editor. No release has gone through `staging`.

## Group engagement and orders to the Controlled group (2026-12-29)

Built from the [design](superpowers/specs/2026-12-29-squad-engagement-and-orders-design.md): a Group engages one enemy as one, the new Attack order, `E`/`C`/`V` armed and placed with the left button, orders to the Controlled group when nobody is selected (in hand, or carrying out an Order), the same for a two-player Guest, and the order bar, armed highlight and key guides to match. The behaviour is in [game design](game-design.md).

Observed on the final source:
- `scripts/ue build`: passed. Boundaries: 0 violations.
- `scripts/ue test`: 463 listed, 1 failed, 0 not run. The failure is `UI.Builder.Facts`, which already failed on `dev` after `d84a525` (it expects the old 6 m of sight per point).
- `"$ENGINE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" SkirmishSandboxEditor Mac Development -project="$PWD/SkirmishSandbox.uproject" -WaitMutex -DisableAdaptiveUnity`: succeeded.
- `scripts/ue net 240`: passed; 0.0 Guest corrections a minute, at most 119 cm apart, host to guest 5010 bytes/s average and 8449 worst.
- One `scripts/ue shot` of a match: with nobody selected the order bar shows with `F` and `X` greyed and nothing lit, and the new key guide is readable.

Not checked:
- No manual play check.
- The two-player run never orders the Controlled group, so a Guest's take-over (unpossess and possess again) is covered by single-process tests only. A Guest's look is expected to freeze for about 1 s when the Host lets go ([decision](decisions.md#a-guest-lets-go-of-its-figure-while-its-group-carries-out-an-order-2026-12-29)).
- The match menu's Controls popup and an armed button were checked by tests, not seen.

Review fix, same day: the Controlled group's card now reads "In hand" or its Order, with the order icon when it is not in hand, instead of "You". The card was checked by widget tests, not seen on screen.

Final review fixes, same day: an order armed for selected Groups is put away when none are left selected (`X`, `F`, `H` or wiped out), so the click does not go to the Controlled group; a pad order puts away an armed order; the Host tells a Guest whether each Order was given by somebody, so a Guest walking out of a Move that had just become Defend keeps the Host informed; a Defend whose walk is given up guards where it stopped. Observed: `scripts/ue build` passed; `scripts/ue test` 466 listed, 1 failed (`UI.Builder.Facts`, as above), 0 not run; the `-DisableAdaptiveUnity` build succeeded; `scripts/ue net 240` passed with 0.0 Guest corrections a minute, at most 92 cm apart and 5539 bytes/s average (7962 worst). No manual play check.

`Orders/GroupCommandComponent.cpp` (728 lines) and `Player/SkirmishOrderInputComponent.cpp` (720) probably need a refactor.

## Army Rules saved in config (2026-12-29)

`Config/DefaultGame.ini` now holds a saved copy of all the Army Rules, which wins over the starting values in the code. Sight is 8 m per point there; the code default, and the 6 m in [decisions](decisions.md), no longer apply in game. Editing a rule default in C++ has no effect while this section is in the file. Not tested: `scripts/ue test` refused to run because the editor had the project open.

## Playable Elves (2026-12-29)

Elves are now offered on the New Game screen, in the team builder (Commander plus Warriors, Archers, Marksmen and Pathfinders; Guards, Riders and Brute remain unoffered until their models arrive), as random computer enemies and in the unit sandbox ([design](superpowers/specs/2026-12-29-playable-elves-design.md)). Three Elf models are imported into Unreal with four distance levels (`LOD0`–`LOD3`), `ABP_*` blueprints and gameplay classes in `SkirmishArmyBodies`: [High Archer](../SourceArt/Armies/Elves/High_Archer/README.md) (`ASkirmishHighArcher`, Commander), [Woodland Swordsman 01](../SourceArt/Armies/Elves/Woodland_Swordsman_01/README.md) (`ASkirmishWoodlandSwordsman`, Warriors) and [Ranger 02](../SourceArt/Armies/Elves/Ranger_02/README.md) (`ASkirmishElfRanger`, Archers/Marksmen/Pathfinders). Both archers launch `SM_ElfArrow` from `hand_l` while hiding the `arrow` bone (reparented under `spine_02` at export) from zero-based clip frame 57 to frame 76. All eight Elf unit portraits (`T_Portrait_Unit_Elves_*`) and `T_Emblem_Elves_Red` are imported, and the `SkirmishArena` startup lineup shows all 15 models across three groups in two rows (Dwarves and Orcs & Goblins behind, Elves in front).

Observed:
- `Build.sh` with `-DisableAdaptiveUnity` succeeded.
- `scripts/ue test` passed all 442 tests (including new Elf model, bow-shot timing, close-range shot, interrupted shot, team offer, sandbox roll/cycle/log, portrait and red-emblem tests).
- `python3 -m unittest discover scripts/tests` passed all 65 tests; `scripts/ue py scripts/verify_armies.py` verified 113 sequences across all 15 masters; `SourceArt/Armies/Elves/verify_archers.py` passed all 485 frames across `LOD0`–`LOD3` for both `Ranger_02` and `High_Archer`.
- `scripts/ue net 240 -SandboxTeam=Elves:Warriors,Archers` passed (`NET PASS`: max separation 100 cm, 0.0 corrections/min, 5,931 B/s average).
- Reopening `Content/Maps/SkirmishArena.umap` confirmed 15 models and 3 labels carrying `EditorLineup`.
- Screenshots verified the New Game screen with three army buttons, High Archer camera framing clearing the crown, and Elf HUD unit cards displaying their imported portraits.

Not observed / awaiting owner approval in Unreal: manual play check of an Elf match and a match against Elves (foot contact at fast speeds for Pathfinders and Commander, hurried quiver reach and arrow launch, archers shooting up close, scale beside Dwarves and Orcs & Goblins, and LOD switching). Because `T_Portrait_Unit_Elves_Marksmen.png` arrived along with the other seven Elf portraits, the missing-portrait emblem fallback in the team builder is no longer exercised by a live unit test.

## Army height sheets (2026-12-29)

The [five army sheets](images/scale/README.md) and [combined lineup](images/scale/all-armies.png) cover all 30 approved heights. The owner approved all six Human front views. The [art standard](../SourceArt/Armies/Army_Art_Standard.md#army-height-sheets) requires updating both the affected army and the combined image with every new squad.

The combined PNG measures 18,732 × 1,720 pixels. All 30 rendered height marks matched the register from shortest to tallest. Regenerating the sheets produced identical files. The subsequent full run of `scripts/ue test` passed all 442 tests.

Earlier individual sheet checks covered the roster, heights and repeat rendering of the 4560 × 1720 PNGs. The editor build with `-DisableAdaptiveUnity` passed. With concurrent Elf gameplay work present, that run passed 441 of 442 tests. `SkirmishSandbox.Combat.Field.ElvesShootArrows` observed zero commander arrows. No manual play check.

## Balance rules (2026-12-29)

Speed, Range and Sight have new scales, each Unit type has a Rate of fire, and a list of special rules gives strengths, weaknesses and advantages ([rules](game-rules.md#7-combat), [how to change them](game-design.md#changing-the-balance), [design](superpowers/specs/2026-12-29-balance-rules-design.md)).

Observed: `scripts/ue test` passed 437 tests, and the build with `-DisableAdaptiveUnity` succeeded. `scripts/ue net 240` passed: figures at most 83 cm apart in the last run (34 cm in the one before), and about 4.6 KB a second to the guest. Sandbox screenshots showed the Marksmen's weapon circle outside their view circle and the Brute's 6 m view. The builder showed "1.25 s a blow" for the Gate Wardens. With two numbers changed as text in `Config/DefaultGame.ini`, the same build drew smaller circles; the file was put back.

Not observed: a person editing Project Settings or playing with the new numbers. Still to check by hand in the unit sandbox: each matchup, a fast and a slow unit, Archers when reached, and a Brute in brush and water. The Elves' rule is tested, but they are not playable yet. No screenshot was taken of a Brute crossing brush.

The engine sometimes stops as it starts, before any test runs (`pthread_rwlock_init failed with error: 16`); running again passes.

## Sandbox range circles (2026-12-29)

A sandbox fight draws how far each figure sees (cyan) and strikes (orange) ([design](superpowers/specs/2026-12-29-sandbox-range-circles-design.md), [keys](game-design.md#sandbox)). U shows your unit, I enemies, O all, P none.

Observed: `scripts/ue test` passed 410 tests, two of them new, and the editor build with `-DisableAdaptiveUnity` succeeded. Screenshots at 1024 x 576 showed one solid outline round your Group and dashed ones round two enemy Groups, with no stray lines. The keys were pressed only by a test, not yet by a person. At the 16 m a Sight point of that day, the view circle of a unit with Sight 4 lay mostly outside the 50 m course.

## Dwarf Berserker rebuild (2026-12-29)

The owner approved the [Berserker 01 Stage 2b finished model](../SourceArt/Armies/Dwarves/Berserker/Rebuild/README.md), revision 04 at `43c4242`. The 149 cm draft has 9,836 triangles. Silhouette IoU measured 95.48% front, 95.46% profile and 95.05% rear. The owner withdrew that approval on 2027-01-01, along with every other 3D model approval, until each model is [rechecked against its new turnaround images](decisions.md#characters-are-rebuilt-facet-by-facet-2027-01-01). Rigging waits for that. The live unit is unchanged. The [Stage 2b guide](../SourceArt/Armies/Army_Art_Standard.md#required-detail-review) now requires close-ups of facial features, weapons, grips, clothing, armor, markings and small parts before approval.

## Character art guide and export list (2026-12-29)

The [army art guide](../SourceArt/Armies/Army_Art_Standard.md) now takes a character from drawing to Unreal in stages with owner approvals, for new units and rebuilds ([design](superpowers/specs/2026-12-29-character-art-process-design.md)). The Berserker rebuild has completed Stage 2b.

`scripts/export_armies.py` and `scripts/create_army_animbps.py` now read the ready units from `SourceArt/Armies/units.json`, so unlisted Elf drafts no longer stop the export. Observed on a temporary copy with the Elf masters in place: `scripts/export_armies.py` exited 0, exported all 12 Dwarf and Orc & Goblin units with manifests identical to the checked-in versions, and created no Elf FBX folder. All 62 Python script tests (including `scripts/tests/test_export_armies.py`) passed. Earlier the same day, all 15 masters passed their own Blender checkers and `scripts/ue py scripts/verify_armies.py` passed with 86 sequences. `scripts/create_army_animbps.py` was syntax-checked and its JSON list verified, not rerun against `Content/Characters/Armies`.

## Dwarf and Orc turnaround references

The [Dwarves](images/units/dwarves/turnarounds/README.md) and [Orcs & Goblins](images/units/orcs-goblins/turnarounds/README.md) galleries each contain 14 sheets for future remakes. Visual review covered all three views per sheet. File checks confirmed 28 PNGs at 2172 × 724 and verified the gallery links. The owner approved all 28 sheets on 2026-12-29. The existing Blender and Unreal assets are unchanged.

## Woodland Swordsman 01 (2026-12-29)

[Draft 01](../SourceArt/Armies/Elves/Woodland_Swordsman_01/README.md) models the first approved Woodland Swordsman drawing. Blender 5.3.1 reopened the master and verified 9,912 triangles including the sword, contact with the right hand and 2.88 cm of blade clearance. Provisional height including the crest is 184.56 cm. The owner approved the silhouette, proportions and colors on 2026-12-29. Scene 02 retains that study.

Scene 01 opens on the [Motion 02](../SourceArt/Armies/Elves/Woodland_Swordsman_01/README.md#motion-02--approved-2026-12-29) strike. The 23-bone rig has seven actions and four levels with 9,952, 2,954, 1,368 and 580 triangles including the sword. Blender checked floor clearance, grip and planted travel across 410 frames per level. Walk and run use 133.9 and 309 cm/s. Motion 02 corrects the grip and diagonal cut. The hilt clears the wrist at every level. The walk and run retain all previous keyframes outside the right arm, hand and sword. (Approved and imported into Unreal later that day; see [Playable Elves](#playable-elves-2026-12-29).)

## Elven gait review (2026-12-29)

The [High Archer and Ranger 02 comparison](../SourceArt/Armies/Elves/Previews/Elves_Gait.mp4) shows revised Walk and Run actions with heel roll, weight transfer and running flight. Blender 5.3.1 checked all 485 frames per master, including bow clearance and foot contact at the [documented speeds](../SourceArt/Armies/Elves/Archery.md#walking-and-running). The owner approved both units’ in-place Walk and Run actions in Motion 02 on 2026-12-29. Unreal integration and playback remain unverified.

## Computer opponent (2026-12-28)

Matches are now played against a computer that moves and fights ([design](superpowers/specs/2026-12-28-computer-opponent-design.md), [plan](superpowers/plans/2026-12-28-computer-opponent.md), [behaviour](game-design.md#the-enemy)). `-SandboxStand` brings back the standing enemy; a `-SandboxTeam=` launch keeps it unless `-SandboxOpponent` is added.

Observed: automated tests show it attacking a Team that never moves on three maps, finding a lone Commander in a far corner, and two runs of the same match ending with every figure in the same place. A screenshot and state dump with seed 1 showed it marching with its Guards in front, then Commander and Warriors, then Archers. The owner played it on 2026-12-28 and reported all green; the game log of that launch holds two matches, both defeats. It was built before anybody had played a full match by hand.

## Multiplayer stage 1: separate the sides (2026-12-28)

The match moved from the player's controller to `ASkirmishGameState`, and can be played from either side ([plan](superpowers/plans/2026-12-28-multiplayer-stage1-sides.md), [architecture](architecture.md#sides)). There is no networking code. A normal match is side 0; `-SandboxSide=1` plays side 1.

Observed: `scripts/ue test` passed 337 tests, and the editor build with `-DisableAdaptiveUnity` succeeded. `scripts/ue shot` with seed 1 showed side 1 arranging in the far start area, and a side 1 match with its minimap turned and no enemy drawn; a side 0 match looked as before. The owner played a `-SandboxSide=1` launch on 2026-12-28 and reported that all seemed good, though nothing on screen told them which side they were on; its log holds one match and no rematch. The minimap frame's "N" badge still points up on side 1, where the map is turned.

## Multiplayer stage 2: two players on a local network (2026-12-29)

Built, and waiting for the owner's play test ([plan](superpowers/plans/2026-12-28-multiplayer-stage2-lan.md), [how it works](architecture.md#two-players)). Host and Join on the main menu lead through army, builder, a 90 s arranging phase, the fight and a result with a vote for swapped ends or a new map.

Observed on one Mac:

- `scripts/ue test` passed 403 tests, and the build with `-DisableAdaptiveUnity` succeeded.
- `scripts/ue net 240`: two processes played three matches with both kinds of rematch, and figures were at most 20 cm apart. With `--lag` they were at most 150 cm apart, with 3.1 corrections a minute to the guest's own figure. The host sent about 6 KB a second.
- Host and Join through the menu's own code between processes: joining, a joiner turned away with the reason, no answer after 15 s, and the host waiting again after its guest left. Screenshots of each new screen were looked at.
- A packaged Mac build showed the menu and a solo match, and a packaged host and guest played the same three matches.

Not observed: anything on Windows, including `package_windows.bat`; two real machines; a person playing; the guest's screen during a fight; the arranging time running out between two machines; the traffic of full Teams. If no port can be opened, Host returns to the main menu without a reason.

Seen in the runs and left alone: two opposing melee Groups can drift side by side and barely strike each other. It happens in solo matches too.

## Elven archer motion review (2026-12-28)

[Ranger 02](../SourceArt/Armies/Elves/Ranger_02/README.md) and the [High Archer](../SourceArt/Armies/Elves/High_Archer/README.md) now have separate rigged and static scenes. The [archery review](../SourceArt/Armies/Elves/Archery.md) covers the seven-action timeline and the separate Draw, Aim and Release actions. The right hand retrieves an arrow from the quiver. The left carries the bow. Release occurs at frame 58 of Shoot, or 8 of Release.

Blender 5.3.1 reopened both files and checked all 485 frames of each review. The Ranger has 9,114 triangles and the High Archer has 13,454 including gear. Motion approval, distance meshes and Unreal integration remain open. Preview flight must be removed before enabling a gameplay projectile. The editor build stopped at UnrealBuildTool log rotation and the test runner could not create its Git snapshot.

## Ranger 02 modeling review (2026-12-28)

[Ranger 02 draft 01](../SourceArt/Armies/Elves/Ranger_02/README.md) is the baseline used for rigging at the owner's request. The static master measures 174.57 cm to the hood at provisional scale and uses 8,882 triangles including equipment.

## High Archer modeling review (2026-12-28)

The revised [triangle budgets](../SourceArt/Armies/Army_Art_Technical.md#build-distance-versions) allow up to 24,000 triangles for a Commander at LOD0. High Archer draft 03 has 13,098 including gear. That count applies to the static study. The budget change affects authoring guidance only. Formation performance remains unmeasured.

The owner gave [High Archer draft 03](../SourceArt/Armies/Elves/High_Archer/README.md) initial visual approval. Keep the front and profile face comparisons as a baseline during cleanup. Blender 5.3.1 reopened the static model and checked the mesh and weapon clearance against the cape. The 193 cm height includes the crown and remains provisional. See the motion review above for rigging status.

## Undead reference drawings (2026-12-28)

The owner approved all 14 [Undead turnaround sheets](images/units/undead/turnarounds/README.md) as one set, covering 42 views across six roles. Both Dread Riders appear mounted. Track approval of each 3D model separately.

## Elven reference drawings (2026-12-28)

The owner approved all 14 [Elven turnaround sheets](images/units/elves/turnarounds/README.md), covering 42 views across six roles. The drawings establish relative proportions. Track approval of each 3D model separately.

## Unit inspect in the builder (2026-12-28)

Selecting a row or the Commander in the team builder now shows that Unit type's portrait, role, one-line summary and values beside the list. Observed in screenshots of the Dwarf builder at 1280x720 and 1920x1080. Not yet tried by hand with mouse or keyboard. The Orc Commander panel was seen with a temporary forced selection; other Orc rows were not.

Final checks for the HUD and builder together: `scripts/ue test` 325 passed, engine build with `-DisableAdaptiveUnity` succeeded. A fresh review found one fault, the builder list jumping back to the focused row when scrolled; fixed, with no test because the automated world has no laid-out window (46 UI tests pass). Left as they are: confirming **+** again after it switches off presses **-**; a card showing all three warnings is taller than the rest. Compare and matchup are not built.

## Match HUD redesign (2026-12-28)

The match HUD now has named Group cards, alerts with **Z**, an enemy list, a one-on-one forecast, a key guide on **K**, order buttons only with a selection, and the minimap bottom left with Group numbers ([what it shows](game-design.md)). Observed in screenshots at 1280x720 and 1920x1080 with seven Groups attacking: cards, a lost card, alerts, enemy list, orders, minimap. The forecast panel was seen only with its aim forced in a temporary build. Not yet played by hand: aiming, Z, K and the match menu's two new control lines. Gamepad got no new bindings.

## Four more playable units (2026-12-28)

Both armies have seven builder rows plus the Commander. Dwarves can buy Gate Wardens (1) and the Forge Golem (7). Orcs & Goblins can buy Tuskwall Orcs (1) and Goblin Wolf Riders (6). The same units are available in sandbox picks and random teams. IDs, prices and stats are unchanged. The Tuskwall Orc uses the original Guard capsule so a team of seven Guard groups fits in the start area.

The [army library](../SourceArt/Armies/README.md) contains 12 meshes and animation blueprints and 86 sequences. Unreal reloaded all sequences and checked all four detail levels of every mesh. The rider’s attack also blends the wolf’s head and jaw. The startup lineup includes both armies.

Both editor builds passed, including disabled adaptive unity. The full suite passed all 312 tests with one test shard after retrying a test listing crash. Unreal compiled 31 Blueprints and loaded both maps. The saved lineup contains all 12 distinct models. The animation graph readback confirmed both attack branches on the wolf rider. The normal game process exited cleanly, but desktop control timed out before visual verification. Live attack playback, distance transitions and performance remain unchecked.

## Blender character revisions (2026-12-28)

The Gate Warden chops on the axe side. The Goblin Wolf Rider now pairs the sabre strike with a bite. The Tuskwall Orc has a domed helmet and cheek guards. The Forge Golem has curved pauldrons, segmented fists and revised arm motion. See the [review files](../SourceArt/Armies/README.md#blender-review). These remain drafts.

Blender 5.3.1 checked the four detail levels, LOD0 floor clearance, axe edge alignment and the timing of both mounted hits. Temporary export produced 44 FBX files. Both editor builds and all 312 tests passed. The Golem now has 5,812 triangles at LOD0 and 1,836 at LOD3. Distance budgets need profiling. No Unreal import or play check for these models.

## Four Blender additions (2026-12-28)

The [army library](../SourceArt/Armies/README.md#blender-review) now has six masters per army. Gate Warden, Forge Golem, Tuskwall Orc and Goblin Wolf Rider are ready for art review. Each draft has a marked playback timeline, video and four review views. Owner approval of proportions and colors is pending. The Warden carries an axe. No Unreal imports or gameplay changes were made.

Blender 5.3.1 checked four detail levels per model and LOD0 floor clearance across all seven actions per unit. Front, profile, rear and motion samples were inspected. A temporary export produced 44 FBX files. Both editor builds and 312 Unreal tests passed. In-game scale, transitions and weapon contacts remain unverified.

## Repeated code and the HUD (phase 3), tasks 11–12 (2026-12-28)

The HUD widgets draw from `FSkirmishHudState`; repeated code has one home each (see [decisions](decisions.md)). `SkirmishOrderInputComponent.cpp` is still over 600 lines. Checked on `dev`: both builds, 312 tests, `scripts/verify_renames.py`, a game launch and one match screenshot looked at. An independent review of the whole phase found no changed behaviour; its four missing tests were added. **Owner play check (2026-12-28):** the owner reported that everything works. Phase 3 is complete and the feature freeze is lifted.

## Class splits (phase 3), tasks 6–10 (2026-12-28)

The game mode and the controller are split: the new `Game` area holds setup and input binding, and the camera, gamepad, selection, notices, order input, arranging, menu flow, team builder, unit sandbox and screens each have their own component. The include check lists no violations. `SkirmishOrderInputComponent.cpp` is over 600 lines. One regression from the split was found and fixed: leaving a sandbox fight kept the one-unit flags, so key 1 picked the Commander in the next match.

Checked on `dev`: both builds, 302 tests, `scripts/verify_renames.py`, a game launch, and screenshots of the main menu, arranging and the sandbox setup were looked at. **Owner play check (2026-12-28):** the owner reported that menus, arranging, orders, gamepad and the unit sandbox all work.

## Class splits (phase 3), tasks 1–5

The match loop, the roster, the sandbox posts, movement, attacking, thrown weapons and the camera arm now have their own components. Checked on `dev`: both builds, 299 tests, `scripts/verify_renames.py`, a game launch and one sandbox screenshot. **Owner play check (2026-12-28):** movement, attacks, thrown axes and camera work correctly.

## Area folders and names (2026-12-28)

Phase 2 of the [structure design](superpowers/specs/2026-12-28-cpp-structure-design.md): one folder per area with its tests, an include check with 19 listed violations for phase 3 to clear, and the renames to `Skirmish` (game), `Sandbox` (unit sandbox) and `Army` (an Army only). The maps are now `SkirmishArena` and `SkirmishPreview`; redirects in `Config/DefaultEngine.ini` cover the old class names.

Checked on `dev`: unity build passed, 294 tests passed, `scripts/verify_renames.py` loaded 27 blueprints and both maps, a game launch passed and one screenshot was looked at. **Owner play check (2026-12-28):** the owner played the game window and reported everything working (`git tag before-rename` marks the state before the rename).

Two intermittent failures of the full run were seen, both from the engine when several editors start together: a crash in the test-listing editor (`PThreadsSharedMutex`), and an error moving `CachedAssetRegistry` counted against whichever test was running. Each passed on a re-run.

## Testing by area (2026-12-28)

Phase 1 of the [structure design](superpowers/specs/2026-12-28-cpp-structure-design.md): tests are grouped by area, `scripts/ue test --changed` runs the changed ones, the full suite runs in several editors, and the state dump names all seven steps. No new features until the three phases are done.

On `dev`, `scripts/ue build` passed and all 294 tests passed; the 293 renamed tests matched one for one before and after. Wall times on the owner's Mac: full suite in one editor 77 to 102 s, in three 57 s, in five 58 s; the 32 movement tests alone 48 s; the 148 tests a `SandboxDummy` change selects 58 s. So selection saves little until the splits narrow it and while each run pays about 20 s of editor startup. One full run, the first through the new record, exited after 17 s without a report; its log was lost and six later single-editor runs passed, so the cause is unknown.

## Ambient fog and minimap scouting (2026-12-28)

Built: distance haze, thin mist over ponds and rivers, and a light gray on the minimap over ground none of your Groups has seen this match ([design](superpowers/specs/2026-12-27-ambient-fog-design.md), [plan](superpowers/plans/2026-12-27-ambient-fog.md)). Outside the map edge the void is now blue-gray where it was black.

On dev, `scripts/ue build` BUILD PASS; all 293 tests passed, run in five headless editors at once and counted against the source; `scripts/ue run 90` RUN PASS with 9 figures. Screenshots of seed 1 showed paler, bluer hills in the distance, an unchanged tactical view, gray at 5 s that a scout had partly cleared by 30 s, and no gray while arranging or in the New game preview. With `M_MapMist` removed the map loaded with no mist and no errors.

Frame time, seed 16, a fight, full screen 1352x878, three runs of 3600 frames each: average 8.4 to 8.6 ms before and after; 99th percentile 10.4 to 16.7 ms before, 14.0 to 16.7 ms after. The frame rate is held at the display's 120 Hz and that percentile varies this much by itself, so a cost of a millisecond or so would not show.

Not observed: the owner's judgement of any of it; mist in motion, or up close with a figure wading in it; the gray clearing behind a moving Group in play; a packaged build.

## Model lineup and Stickman removal (2026-12-27)

The startup level `SandboxArena` shows the eight army models in their idle poses, Dwarves left and Orcs & Goblins right, in place of the four dummies. The game removes the lineup when play starts. The Fab Stickman pack, `Content/Characters/Stickman` and the three Stickman scripts are deleted; units with no model (all Elves, Dwarf Guards and Brute, Orc Guards and Riders) now borrow the Dwarf Warrior. That stand-in has no slot tint. Older entries below that mention the Stickman describe the source as it was then.

On dev, `scripts/ue build` passed, `scripts/ue test` passed all 278 tests and `scripts/ue run` passed with 9 figures. A screenshot of the open editor showed the lineup with no overlap, and a flat arena game screenshot showed no lineup in the match.

## Unit sandbox (2026-12-27)

Built: the Sandbox screen and `-SandboxUnit=` launch flags, the fixed 50 x 50 m course, passive, rooted, patrolling and advancing enemies, a held start, releasing the unit (Tab), showing hidden enemies (G) and a combat log. See [game design](game-design.md#sandbox) and [the design](superpowers/specs/2026-12-27-unit-sandbox-design.md).

On dev, `scripts/ue build` passed, `scripts/ue test` passed all 277 tests and `scripts/ue run` passed with 9 figures. Screenshots showed the course, a faded Hidden enemy behind the wall, the combat log during a Berserkers against Orc Warriors fight, the main menu and setup screen, and a released unit. These ran in a copy of the project, because a game was open on the main checkout.

Not observed: nobody has played it by hand. Keys (Enter, Tab, G, R), mouse clicks on the setup screen and the match menu, and how patrol and advance look in motion are covered only by tests, not by eye.

## Per-figure throws (2026-12-27)

Berserkers and Goblin Spearmen each release one weapon from their right hand at the throw clip's release frame when they have a clear shot. The axe tumbles and the spear flies tip first. Group damage still resolves on the battle clock. See [architecture](architecture.md) for timings.

On dev, `scripts/ue build` passed and `scripts/ue test` passed all 248 tests. The new Field.EachFigureThrows check covers simultaneous three-on-three volleys, then three, two and one surviving thrower per side, release from the hand, mesh, rotation, rearming and no extra damage. A normal menu launch reached a generated match with four Berserker groups following the Commander. The visual check ended before combat. In-flight appearance and the rest of the manual checklist remain unverified.

## Thrown weapon assets (2026-12-27)

[SM_ThrowingAxe and SM_ThrowingSpear](../SourceArt/Armies/README.md#thrown-weapons) are ready in Content/Weapons/Projectiles. At the asset-only checkpoint gameplay still showed spheres. In a separate project copy, `scripts/ue build` passed and headless Unreal imported and reloaded both meshes. Checked dimensions, material and disabled collision generation. FBX round trips retained 128 and 144 triangles respectively and eight vertex colors each, with minor rounding. No in-game play check or visual review.

## Map surface detail and fractal trees (2026-12-27)

The generated map now has CC0 PBR detail under the same palette, blended ground, a little brightness variation between objects, a tuned sun, sky light and ambient occlusion, and broadleaf trees that grow in patches among the pines ([design](superpowers/specs/2026-12-27-map-surface-detail-design.md), [plan](superpowers/plans/2026-12-27-map-surface-detail.md)). Trees no longer block shots or sight ([decision](decisions.md#2026-12-27-trees-stop-walking-not-shots-or-sight)). The owner saw the checkpoint (grass, earth, stone and light) and said to continue; **nobody has judged the finished map or played it by hand**, and the new trees' shape has only been checked in screenshots.

Checked on a clone of the project, because the editor had it open: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 247 passed; `scripts/ue run 90` RUN PASS; no shader errors in the game log; with `Content/MapSurfaces` removed the finished map drew in flat colours, roads included. Seed 16 (124 tree spots), full screen 1352x878, a fight: average frame 8.6 ms; 99th percentile 16.6 to 16.8 ms against 16.5 to 17.9 ms for flat materials in the same session. That percentile swings between about 9.4 and 17 ms from run to run with every material, from a burst of slow frames as the fight starts, so it cannot show a small cost. Map build 27 ms (13 before). A packaged build was not made.

To rebuild the textures and materials: `python3 -I scripts/fetch_map_textures.py`, then `scripts/ue py scripts/create_map_materials.py`.

## Water look (2026-12-27)

Water has its own material: drifting ripples, pale shallows, a dark middle and a foam edge. The old "water" normal map was an ice scan with cracks and no waves, and is removed. Gameplay is unchanged. On a clone of the project, `scripts/ue build` passed, `scripts/ue test` passed all 278 tests, and close screenshots of seed 1 showed the new surface; `scripts/ue shot` itself reported FAIL there because the open editor held the MCP port. The movement of the ripples and the owner's judgement of the look are unchecked. Banks still step along the 2 m terrain grid.

## Melee engagement by sight (2026-12-27)

Melee Groups on Defend or attack-move now go for enemies within their sight distance ([decision](decisions.md#2026-12-27-melee-groups-engage-what-they-see)). Checked on a copy of the project, because the editor had it open: `scripts/ue build` BUILD PASS, `scripts/ue test` TESTS PASS 243, `scripts/ue run 40` RUN PASS. The extended `Command.DefendShoots` and new `Command.AttackMoveEngagesInSight` were seen to fail before the fix. Five older tests now hold fire on groups that would otherwise charge. Not yet judged by hand.

## Goal

Build a PC-first third-person tactical skirmish prototype. One player will eventually switch between members of a small squad and issue orders to units they are not controlling. Opposing players are intended to use squads built with equal points budgets. The [visual target](art-direction.md) is low-poly fantasy. [Dwarves, Orcs & Goblins, Elves, Humans and Undead](art-direction.md#faction-concepts) have six-role concept sheets showing full Groups with cosmetic variations, plus separate single-figure sheets. All 30 [individual PNG references](images/units) are grouped by faction alongside the [current rosters](images/rosters) and [earlier studies](images/archive). The Forge Golem reference uses the iron design with a furnace face. Model units locally using the [Blender workflow](../SourceArt/Armies/README.md). Four roles each of the Dwarves and Orcs & Goblins use their models in matches; the rest still use placeholder art. The final name remains open.

The [ruined gate handoff](maps/gate/README.md) is ready for a separate map study. The plan SVG parsed successfully and all 11 proposed scenery bounds cleared the outer wall faces in a Python coordinate check. No level or meshes have been built for this study. Unreal verification remains pending.

## Blender source library (2026-12-27)

The [master index](../SourceArt/Armies/README.md) links each unit’s editable file, review notes and concept. Each unit has a folder with a `Previews/` subfolder. The original Berserker studies are in `SourceArt/Archive/Berserker`. Existing FBX reimport paths are unchanged.

Blender 5.3.1 ran `scripts/export_armies.py` on a temporary copy with empty output folders. All eight masters exported, the 90 FBX paths matched and all eight manifests were byte-identical to the checked-in versions. No Unreal reimport or play test was run for this reorganization.

## Army character imports (2026-12-27)

[Eight editable Blender masters and export notes](../SourceArt/Armies/README.md) accompany 8 skeletal meshes, 8 skeletons, 58 sequences and one material under Content/Characters/Armies. They were wired into matches later the same day (next section).

The editor build passed. The Unreal import and a separate scripts/ue py scripts/verify_armies.py run passed with four authored LODs, vertex colors and the material assigned on every mesh. A one-time comparison of 59,454 bone positions across all clip frames found a maximum difference of approximately 0.05 cm after axis conversion. scripts/ue test SkirmishSandbox.Army passed 21 tests. Visual review in Unreal and gameplay integration were pending at that point.

## First version roster (2026-12-27)

The team builder, number keys, random enemy and new-game menu offer only Unit types marked `bInGame` ([decision](decisions.md#first-version-roster-2026-12-27)). Elves are hidden from the menu. `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 242 passed; screenshots showed two armies on the new-game screen and five Dwarf rows in the builder. Builder portraits still show one picture per size class, so all five Dwarf rows look alike.

## Army models in matches (2026-12-27)

Dwarf Commander, Warriors, Archers (Berserkers) and Riders, and Orc & Goblin Commander, Warriors, Archers (Goblin Spearmen) and Brute (Troll) now take the field with their own models at native size, each with an `ABP_<unit>` built by `scripts/create_army_animbps.py`. Every Unit type of a role uses the same model. Dwarf Guards and Brute, Orc Guards and Riders, and all Elves are still the Stickman. Stats and prices are unchanged.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 241 passed (new: `Field.ArmiesUseTheirModels`, seen to fail first). Two older tests now field Elves, because they assume the Stickman formation. Screenshots behind each Commander showed both models upright, coloured and facing forward.

Not observed: walking, attacks and throws in motion; followers, Riders and the Troll up close; a match played by hand.

Known gaps: Death and Hit clips are not played; a thrown axe or spear leaves when the clip starts, not at its release frame, and looks like the old projectile; fast groups play Run clips at up to 3.5 times speed, so feet may slide; the command bar covers the lower half of a Commander; model figures have no group colour tint.

## Next step

The owner plays [multiplayer stage 2](#multiplayer-stage-2-two-players-on-a-local-network-2026-12-29): set up Windows, run `scripts/package_windows.bat`, then play two copies on that PC and a match with a friend over Tailscale. The stage passes after that.

## Arranging the Team (2026-12-27)

START MATCH now opens a top-down arranging step: move and turn Groups inside your start area, give first Orders, then START ([design](superpowers/specs/2026-12-27-core-rules-arranging-design.md), [plan](superpowers/plans/2026-12-27-core-rules-arranging.md)). Start areas are generated like the rest of the map, and a map is made again if under half of either is open. How it plays is in [game design](game-design.md#arranging).

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 235 passed; `scripts/ue run 90` RUN PASS; a `scripts/ue shot -SandboxMenu=Arrange` screenshot at 1280 x 720 showed the panel, the outlined start area with three Groups and the Commander in it, the cards, the order bar and the minimap. Dragging, turning, clicking, zoom and pan have been run only by tests, not by hand, and no screenshot shows a Concealed Group. The final review found that the Commander swung back to its arranged facing after walking, that a mouse drag would stick to the figure under it, that a held Defend or attack-move was not drawn or counted, and that the menu camera could sit inside a hill; each now has a test that failed first (240 passed).

Known limit, now more likely since start areas hold objects: a follower can stop short when something solid stands between its place and its leader.

## First hand-played match (2026-12-27)

The owner played one match from the main menu to the Defeat screen (about 2 min 45 s; the log shows no crash or game error) and reported: fights look a bit slow; ranged attacks reach too short, and sight could grow in the same proportion; some other things are confusing, to be raised later. Sight was not tried on purpose. Since then, Sight is 16 m and Range 8 m a point, and damage is 15 a point (equal basic Warriors fall in 20 s); these values have not been played by hand. Behaviour tests keep their own fixed numbers. Rematch and the Victory and Draw screens have still not been seen by hand.

## Hidden enemies (2026-12-27)

A Team now sees only the enemy its Groups can see, both ways ([design](superpowers/specs/2026-12-27-core-rules-sight-adoption-design.md), [plan](superpowers/plans/2026-12-27-core-rules-sight-adoption.md)). Unseen enemies are not drawn and cannot be picked, ordered against or shot; a lost one leaves a "?" marker; scouts turn back for what they are first to see; a Group among pines shows "Concealed"; and a notice says when an enemy Group is first seen. `-SandboxRevealAll` (non-shipping) shows everything. Most older tests run with everyone visible; the `Sight.*` tests switch sight on.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 217 passed after the review fixes; `scripts/ue run 90` RUN PASS. The final review found that an attack-moving Group stayed halted on an enemy gone hidden, that switching Groups forgot a hidden pick, and that a hit scout could report the wrong enemy; each now has a test that failed first. A screenshot of a match start showed no enemy on the field or the minimap, and one with `-SandboxRevealAll` showed them on the minimap. The "Concealed" plate, the "?" marker, the notices and an enemy appearing or vanishing have been run only by tests, not seen on screen. These have not been checked by hand.

## The new rules are in the game (2026-12-27)

Matches now use the new [Teams and fighting rules](game-rules.md) ([design](superpowers/specs/2026-12-26-core-rules-adoption-design.md), [plan](superpowers/plans/2026-12-26-core-rules-adoption.md)). You build a Team from your Army's Unit types, face a random enemy Team that stands its ground, and the match ends in Victory, Defeat or Draw, or when you give up. The old test blocks, Small/Medium/Large Unit types and their settings are removed. Entries below that mention them describe the source as it was then. Arranging your Team before the match is not built yet.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 196 passed after the review fixes; `scripts/ue run 90` RUN PASS. The final review found that an enemy could not be picked by clicking or by gamepad, that a squad in contact would march out on a new attack-move, and that the Dwarf Commander threw instead of charging; each now has a test that failed first. Clicking has been run only by tests, not by hand. Screenshots of the game window showed the Dwarf builder (900 of 900 points), the Defeat screen, the match menu with Give up, the start of a match and one fight started unusually close (Group health down, two fallen archers, enemy health bars). The Victory and Draw screens and Rematch were only run by tests. Nobody has played a match by hand, so feel and balance are unjudged.

Known limits:

- A follower of a four-figure Group can end up stuck behind a neighbouring Group, because followers do not path round other Groups.
- A controller picks a target only through the order button with no Group selected.
- A follower next to an enemy across a fence or thin wall stops, and neither can strike.
- The view may jump behind the Defeat or Draw screen (seen in the code, not on screen).
- An Elf Commander shooting from beyond 8 m is not joined by followers.

## Dwarf Small Groups (2026-12-26)

Choose Dwarves and add Berserkers with the first builder row or key 1. Each selection adds a three-member group at native scale. The 149 cm mesh stands in a 150 cm capsule. The new animation blueprint uses the existing gait and attack system. Small Groups retain ranged stats and the sandbox projectile. The throw animation has a later release than the projectile launch, and the walk clip can slide at the current 6 m/s speed.

Verified with `scripts/ue build` and `scripts/ue test` (197 passed). The standalone menu check on seed 1169013927 showed four characters for the Commander plus one Berserker group. Double-tapping 1 and moving forward showed three dwarves in formation with 36/36 HP. Combat timing and the rest of the manual checklist were not checked in this run.

## Dwarven Berserker study (2026-12-26)

The [rigged Berserker](art-direction.md#rigged-berserker) has standalone Unreal sequences for movement, melee, throwing and guarding. The axe blade faces forward at contact. Blender checks found 8,004 triangles in one object with multiple closed shells and normalized weights. The limbs and equipment still intersect at joints.

Checked the four Blender actions from multiple angles. Unreal Editor imported the mesh and animation FBXs. The editor build passed. A headless `scripts/ue py` check sampled the clips at 30 fps and verified skeleton and material assignment, root stability, foot lift during movement, planted feet for the other clips, matching endpoints and axe visibility timing. This initial asset check preceded the Small Group integration above.

Original source preserved. Reopened and rendered the [Blender study](art-direction.md#blender-studies) in Blender 5.3.1. The posed character has 9,762 triangles across 162 mesh objects. It has no rig or Unreal import. No gameplay changes or Unreal checks.

## New rules, step 1: army data (2026-12-26)

The first of six steps that rebuild the [game rules](game-rules.md) is in source: `FArmyRules`, `FArmyTeam` and Project Settings > Game > Army Rules ([design](superpowers/specs/2026-12-26-core-rules-army-design.md), [plan](superpowers/plans/2026-12-26-core-rules-army.md)). The game does not use them yet, so nothing changed for a player, and nobody has opened the new settings page in the editor.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 193 passed (six new `Army.*` tests, each seen to fail to compile before its code existed).

## New rules, step 2: squad health and damage (2026-12-26)

Health, blows, the side, height and tree modifiers and simultaneous resolution are in source as `ArmyCombat` ([design](superpowers/specs/2026-12-26-core-rules-damage-design.md), [plan](superpowers/plans/2026-12-26-core-rules-damage.md)). Weakening was set aside and `FArmyRules::Weakens` removed. The game does not use any of it yet, so nothing changed for a player.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 196 passed (three new `Army.*` tests, each seen to fail to compile before its code existed).

## New rules, step 3: sight and concealment (2026-12-26)

Range, spotting with trees, height and obstacles, revealing by attacking and last-seen markers are in source as `ArmySight` ([design](superpowers/specs/2026-12-26-core-rules-sight-design.md), [plan](superpowers/plans/2026-12-26-core-rules-sight.md)). The game does not use it yet, so nothing changed for a player.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 199 passed (two new `Army.*` tests, each seen to fail to compile before its code existed).

## New rules, step 4: the match (2026-12-26)

Start-area fit, win, loss and draw, and the quiet-spell reveal are in source as `ArmyMatch` ([design](superpowers/specs/2026-12-26-core-rules-match-design.md), [plan](superpowers/plans/2026-12-26-core-rules-match.md)). The game does not use it yet, so a match still never ends. The arranging screen, first Orders and giving up come with step 5.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 202 passed (three new `Army.*` tests, each seen to fail to compile before its code existed).

For step 5's design, from the step 4 review:

- The starting layout must pass `ArmyCheckSpot`, which uses circles; today's `PackGroups` packs rectangles.
- `ArmyResolveBlows` does not say whether anything was hit, which the quiet clock needs.
- No rule yet turns Speed into cm/s, gives a Group's footprint or says how close counts as contact.
- When a hit ends a reveal, every unseen enemy leaves a 5 s last-seen marker. Confirm that is wanted.

## Commander-first controls: where they stand (2026-12-26)

**Owner play test (2026-12-26):** the owner played the game window on 70e6ea4 with a 25-item check list (orders, fighting, enemy states, screen and menu) and reported all items checked. No failures were reported. Statements below that say something has not been played by a person describe the state before this test. The gamepad and the editor's Play were not on the list.

Known small issues left open:

- One map test with random layouts (`MoveOrder.GeneratedMapArrivalAndCost`) fails now and then; the cause is unknown.
- A group following another follower can overlap groups behind the Commander.
- If the lead unit dies and you leave the group within 3 s without clicking again, the group defends instead of continuing the attack.
- On-screen marks and notices can overlap when crowded.
- In the editor's Play, `Esc` ends Play before the game can open its menu.

All the [planned](superpowers/plans/2026-12-25-command-controls.md) work on the [commander-first controls](superpowers/specs/2026-12-25-command-controls-design.md) is merged into `dev` (70e6ea4). The bindings are in [current controls](game-design.md#controls-implemented). The sections below record each step.

Run on 2026-12-26 at d77d1c3, before the fixes in the next section, with no editor or game open:

| Command | Output |
| --- | --- |
| `scripts/ue build` | `ERRORS: 0`, `WARNINGS: 0`, `CRASH: no`, `BUILD PASS` |
| `scripts/ue test` | `TESTS PASS: 184 passed` |
| `scripts/ue run` | `RUN PASS: 8 dummies, active slot 0` |

The owner played once, on the first six tasks, and reported: hold fire blocked a later attack, left click did nothing, Tab seemed dead, and only two enemies walked. The sections below say what was changed for each.

No person has played:

- the fixes to that report (hold fire released by an attack order, the Tab notice, the enemy picker);
- left click attacks, the group cards, markers, arrows and sightings, or the match menu and the Q tap (the last three tasks);
- any of it with a physical controller.

Still to judge by hand: how the drag to face and the double tap feel, the camera when control passes on a death, enemy balance, and the frame cost of the new marks.

To play it: use the game window, not the editor's Play, where Esc ends the session before the game sees it. Then defend one group, scout with another and attack-move a third while advancing ([manual play check](development-workflow.md#manual-play-check)).

## Fixes after the final review (2026-12-26)

On branch `command-controls`, newer than the table above:

- **Ctrl + click on a Mac:** Unreal took it for a right click, so a crouched player gave orders instead of attacking. The controller switches that off while a game runs and back on when it ends (the editor's own windows use it).
- Crouch no longer stays on after the match menu opens, or the window loses focus, with Ctrl held.
- The order prompt and a notice show on separate lines. Selecting a group ends the "Select a group first" notice.
- With nothing selected the order bar lights no order; Hold fire still lights for the group you control.
- A follower that joins the Commander's attack is marked on the enemy with its number and the attack icon, on the same plate as an attack order. It was `X 3`.
- A group holding fire during an attack on an enemy shows no route. The plate on its target stays.
- `MoveOrder.GeneratedMapArrivalAndCost` names its map seed when it fails. **Why it fails now and then is still unknown:** a sweep over fixed seeds was stopped before it gave a result.

Checked with the probe removed: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 187 passed; `scripts/ue run` RUN PASS. New: `Command.PromptBesideNotice` and `Command.CrouchLetGoWithTheKeys`, seen to fail first, and `Hud.BodyguardTarget`, not seen to fail. `Hud.StateFollowsTheSquad` asserted the old Defend highlight and was changed.

In a launched game, mouse and key events (NSEvent) posted to the application's own macOS queue, which Unreal's conversion reads: with the conversion on, Ctrl + click arrived as the right button and fired nothing; with the fix each click fired, holding repeated, and a selected group kept its order. With Ctrl held, 0-3, a double 1, E, C, V, X, F, H, Q, Tab, Esc and right click did what they do without it, also with Ctrl pressed or let go in the middle of E, C or a held click. No enabled macOS shortcut on this Mac uses Ctrl with those keys. Screenshots at 1280 x 720 were looked at for each HUD change. The probe was not committed.

Not observed: a physical Ctrl + click, or events sent through the window server (macOS did not allow it); the fix in the editor's Play. The bars over a group can cover the prompt at the crosshair.

## Match menu and tactical tap (2026-12-26)

On branch `command-controls`: Esc with nothing to cancel opens a menu over the running match (Resume, Controls, Back to team builder, Exit), and Q taps or peeks. B no longer leaves a match; the controller's Menu button opens the menu instead. See [game design](game-design.md#match-menu). `WBP_MatchMenu` is new, made by `SandboxUIGenLibrary`.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 184 passed; `scripts/ue run` RUN PASS. New: `Tactical.TapOrHold`, `Menu.MatchMenu`, `Menu.MatchMenuAssets`, `Menu.HeldKeyDoesNotReopenMatchMenu`, each seen to fail first; `Tactical.ToggleOption` is gone with its setting.

In a launched game on seed 1 with stopped enemies, key, mouse and controller events sent through Slate by a temporary probe that was not committed:

- Esc dropped a held E order, then the selection, then opened the menu with W and the left button still down: walking and firing stopped, and game time ran on. Q, 1, X, B, mouse movement and a click beside the panel did nothing to the match.
- Focus started on Resume; arrows and Enter, the mouse, and controller D-pad, A, B and Menu worked, and popups and the controls returned focus to their opener.
- After Resume by key and by click, mouse look and walking worked, and one click made one attack. Leave match went to the builder, Enter started a match from there, and Quit game ended the program.
- Q for 0.1 s kept the tactical view and the next tap left it; held 0.6 s it ended on release. The menu over a tapped view gave it back, with WASD and E working.

The probe found two faults, both fixed and run again: after closing the menu over the tactical view nothing had keyboard focus, and Esc held down to close the menu opened it again.

Screenshots looked at: menu at 1280 x 720 and 2560 x 1080, controls at 1280 x 720 (keyboard and controller) and 1920 x 1080, the Leave match question at 1280 x 720.

Known limit: in the editor's Play, Esc ends Play before the game sees it (tried), so the menu cannot be opened with it there. See [development workflow](development-workflow.md#build-on-macos).

Not observed: a person's hands, a physical controller, the menu during a fight or while the group you control dies in a launched game (tests cover the loss).

## Seeing your groups (2026-12-26)

On branch `command-controls`: cards with order, distance and "Under fire" / "Hold fire" plates (also over each group), a plate and route for each destination, arrows to groups off the screen, scout sightings in the world and on the minimap, and an order bar with a button for each order. See [game design](game-design.md#controls-implemented). Hold fire therefore shows on the card, over the group and on the H button. A scout hit by something it did not see now says so (`Group 3: hit, enemy not seen`) and is marked `? Hit here`, not as an enemy.

`WBP_Hud`, `WBP_UnitCard`, `WBP_OrderButton` and `WBP_Overhead` were regenerated from `SandboxUIGenLibrary`; `WBP_Marker` and four icons are new. `scripts/ue shot` now lets its arguments override the team, delay and window size.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 181 passed; `scripts/ue run` RUN PASS. New: `Hud.GroupState`, `Hud.Sightings`, `Hud.EdgeArrow`, `Hud.MarksKeepApart`, seen to fail first with the new behaviour stubbed out. The new assertions in `Hud.WidgetAssetsFill` were not seen to fail. Screenshots looked at: 1280 x 720 with five and eight groups on different orders, some holding fire, hit or off the screen, after 8 to 24 s of a match, and on the flat arena with a sighting; 1920 x 1080 and 2560 x 1080. The orders and hits came from the new `-SandboxOrders=` flag.

Known limits: an attack-move that has stopped to fight shows a straight line to its destination, not the way round walls. A group on the screen but behind the cards or minimap gets no arrow. Marks that would overlap jump apart, so with several groups in one direction a tag may stand well off its group. On a gamepad, Defend, Scout and Hold fire show a dash: they have no button.

Not observed: a person playing it, the marks in motion, the tactical view with them, the marks' cost in frame time, the gamepad prompts on the new order bar.

## Left click attacks (2026-12-26)

On branch `command-controls`: in the action view the left button makes the controlled unit attack toward the crosshair, repeating while held. Before this it did nothing there, which is what the owner reported. Groups following the Commander join its attack, and a group left in the middle of a fight goes on with it. See [controls](game-design.md#controls-implemented). The key hints name it.

- A shot aimed at a walking enemy leads it, like the units' own shots. A shot by hand ends at the unit's range (10 m by default), so it does not reach enemies across the map.
- A bodyguard that finds no way to an enemy leaves it alone for 10 s.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 177 passed; `scripts/ue run` RUN PASS. New: `Command.ManualAttack`, `Command.Bodyguard`, `Command.LeaveWhileFighting`, all seen to fail first. `Team.PlayerControlsWholeGroups` changed: the controlled unit now has no fire rule.

Fixed after review: a held button no longer goes on firing when a death passes control to another group, and shots the units fired on their own no longer count as your attack when you leave a group. Both were seen to fail in tests first; neither was tried again with mouse events.

In a launched game on seed 1, mouse events sent through Slate (`FSlateApplication::OnMouseDown`, `OnMouseUp`, `OnMouseDoubleClick`), from the menu buttons on: a click, a double-click event, a press and release in one frame, and a click while walking each fired one shot that hit; 3.2 s held fired four. In the tactical view clicking a group selected it and nothing was fired, held or not; the first click after it fired again. Also seen there: a controlled Medium Group and Large Unit attacking, Tab leaving a fighting group on its target, the Large Unit running to the Commander's target and back, and hits on a patrolling enemy. The probe was not committed.

Not observed: a person clicking, a physical mouse, a match on hills or behind cover, how the aiming and the 10 m range feel. The gamepad has no attack button.

## Enemy picker in the team builder (2026-12-26)

On branch `command-controls`: the builder has a picker next to Start match for the test enemies' state (Stopped; Stopped, fighting; Moving; Moving, fighting; Mixed). It starts on what `-SandboxEnemies=` or the project setting gives and lasts until the game closes. `WBP_Builder` was regenerated from `SandboxUIGenLibrary` to add it.

Second matches: on a generated map the enemies and shots of the last match were already replaced. On the flat arena they were not: a destroyed enemy stayed gone, a damaged one stayed damaged, an old shot stayed, and the enemies kept their states (seen in `Menu.RematchResetsEnemies` before the fix). The builder's Start now replaces them there too.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 174 passed; `scripts/ue run` RUN PASS; a `scripts/ue shot -SandboxMenu=Builder` screenshot at 1280 x 720 showed the picker reading Mixed. New: `Menu.EnemyPickIsKept`, `Menu.RematchResetsEnemies`, `Menu.EnemyPicker`; all were seen to fail first (the screen test by crashing on the missing widgets). One assertion in `Menu.BuilderAssets` changed: Right from Back now reaches the picker, not Start match.

Not observed: a person using the picker, real mouse, key or pad input on it (the tests call the button events and the navigation function), a match started from the picker in a launched game, other resolutions.

## Fixes after the owner's first play test (2026-12-26)

On branch `command-controls`:

- **Hold fire:** an attack-move or attack order now switches it off for the groups that receive it, with the notice `1: attacking, hold fire off`. Before, the order was accepted and the group walked on or stood without attacking. Other orders leave the switch alone.
- **Tab did not reproduce as broken.** Key events sent to a running game from the menus on, through Slate and through the macOS event queue, took control on a double tap (150 and 250 ms apart) and returned to the Commander on Tab, in action view and with Q held in tactical view. The owner's two game logs from 00:02 and 00:17 never show control of any group but the Commander's, and there Tab did nothing and said nothing. It now says `You already control the Commander`. Why control was never taken is not known; two taps 400 ms apart only select, because the limit is 0.3 s.
- **"Only 2 enemies walking":** all four walk. In launched games on three map seeds the two hunting enemies crossed the 170 m at 3 m/s, came into range after 50 to 60 s, and were gone by 75 s. The two patrols stay at the far end. Nothing was changed.

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 171 passed; `scripts/ue run` RUN PASS. `Command.AttackEndsHoldFire` (new) and the new Tab assertions in `Command.NumberKeys` were seen to fail first. In a launched game, 1 H then 1 E sent as key events ended hold fire and showed the notice. The probe that sent the events was not committed. An earlier full run failed `MoveOrder.GeneratedMapArrivalAndCost` once (6 of 7 groups placed): it plays on a random map seed and is known to fail now and then; not looked into here.

Not observed: the owner playing this version, or a physical key press.

## Command controls, first version (2026-12-25)

The owner first played this on 2026-12-26 (see above). On branch `command-controls`, the first six tasks of the [plan](superpowers/plans/2026-12-25-command-controls.md):

- Defend fights back from its post.
- Test enemies have four states, so some move and fire, and units can die.
- Each group has one order (Defend, Move, AttackMove, AttackTarget, Scout, Follow), held by `UGroupCommandComponent`.
- Groups start following the Commander. Scout turns back on contact.
- You start as the Commander: 1-7 selects, twice takes control, Tab returns.
- Right click, E, C and V place an order with press, drag and release. X stops, F follows the Commander (it no longer toggles), H holds fire. The selection clears after every order. Z, G and R do nothing. See [controls](game-design.md#controls-implemented).

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 166 passed (new `Command.Gesture`, `Command.FollowSparesCommander`, `Command.OrderKeys`; `Command.Gesture` and `Command.OrderKeys` were seen to fail first; in `Command.FollowSparesCommander` only the notice assertion was); `scripts/ue run` RUN PASS; a `scripts/ue shot` screenshot showed the new key hints and order buttons. The key tests call the input bindings directly.

Not observed: a person pressing any key or button, a drag with a real mouse, a physical controller, the pad hints on screen.

The Esc menu, group cards, markers and left click attacks came later (see above).

## Fixes after the review of the whole branch (2026-12-25)

On branch `command-controls`:

- Shots lead a walking enemy, and wait if something stands on the way to where it is going. A melee unit walks beside a moving target while it swings; a defender still stays within 3 m of its spot.
- Groups following a leader keep a fixed side each and have room behind those before them, whatever the sizes.
- A unit on a move order held up by a friend steps round it. It used to drop the order after 3 s, up to 8 m short in the test, and the group then defended there. It gives up after four tries without getting 2 m nearer, or when the friend has settled on the goal itself.
- Short notices: H names the groups and whether they hold fire, `Group N: enemy sighted` when a scout reports, `The Commander is lost`.

Known limits: a group's other members do not step round friends. On map seed 13 of the 30 tried, with the groups defending first, two members of one group ended wedged about 2.5 m from their spots. A melee defender drawn out again and again settles up to 20 cm off its spot each time.

Checked after the code was committed: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 170 passed, twice; `scripts/ue run` RUN PASS. New tests: `Command.FollowSlots`, `Command.HitsMovingEnemies`, `MoveOrder.GeneratedMapArrivalFromFollow`, `MoveOrder.PastStandingFriend`; these and the new notice assertions were seen to fail first (the melee and firing-past-a-wall parts by taking the fix out again). In a launched game with `-SandboxTeam=C1,S1,M2,L1 -SandboxAttack -SandboxSeed=1 -SandboxEnemies=Moving`, the state dump at 100 s showed all ten patrolling enemies destroyed and all four groups on Defend at the far end. Known limit: groups following another follower are not counted when spots are laid out behind the Commander, so they can overlap.

Not observed: a person playing it.

## Commander first (2026-12-25)

On branch `command-controls`: a match starts as the Commander, and the builder needs one. Keys 1-7 select the other groups (Shift adds or removes, 0 selects all), the same number twice within 0.3 s takes control, and Tab returns to the Commander. The Commander is never selected. Keys 8 and 9, R and Shift + Tab no longer do anything; the pad bumpers and wheel work as before.

`scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 163 passed. A screenshot of a launched game showed the new key hints.

Not observed: a person pressing the keys. The order buttons at the bottom of the HUD are unchanged.

## Follow and Scout (2026-12-25)

On branch `command-controls`: a match starts with every group but the Commander's following the Commander, and F always means the Commander. Followers shoot from their formation spot. Scout works as an order (`EGroupOrder::Scout`, sight 25 m) and records sightings in `UGroupCommandComponent::GetSightings`; no key issues it and nothing shows the sightings yet. Followers do not yet attack what the Commander attacks.

`scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 160 passed.

Not observed: a person playing it.

## One order per group (2026-12-25)

On branch `command-controls`, the stances are gone: each group has one order in `UGroupCommandComponent` (Defend, Move, AttackMove, AttackTarget, Follow; Scout is refused for now). An order that ends becomes Defend on the spot, and an order outlives the member that carried it. X is Defend, C an attack-move to the crosshair, Z does nothing. Orders need selected groups; the controlled group takes none.

`scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 158 passed. In a launched game with `-SandboxAttack -SandboxSeed=1`, the state dump at 75 s showed both groups at the enemy line, half of the enemies destroyed and one group back on Defend.

Not observed: a person playing it, or the HUD on screen. The Idle button is still drawn, always dim.

## Defend fights back (2026-12-25)

First step of replacing the stances with per-group orders, on branch `command-controls`. A unit now has a fire rule (`ASandboxDummy::SetFireRule`: None, FromSpot, Seek) that the stance sets: Defend is FromSpot, Attack is Seek, Idle and Follow are None. See [game design](game-design.md) for what Defend does. `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 148 passed.

Not observed: a person playing it.

## Stick figure movement, stage 2 (2026-12-25)

The figures now play through `ABP_Stickman` (parent `USandboxAnimInstance`): a 0.15 s blend between idle, walk, jog and guard, with shoot and melee layered from `Spine_01` up so the legs keep moving. A melee hit lands at the strike frame of the swing (`UAnimNotify_SandboxStrike`, 0.33 s in) and is lost if the attacker or target is dead or the target is out of reach by then; the attack interval starts with the swing.

The blueprint is built by script: `scripts/ue py scripts/create_stickman_animbp.py -EnablePlugins=AnimBlueprintToolset` (engine 5.9 AnimBlueprint DSL; no editor steps, and the project does not enable the plugin). `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 145 passed (after review, a swing speeds up when the attack interval is shorter than the clip); `scripts/ue run` RUN PASS. A game launched with `-SandboxAttack -SandboxFlatArena` reported figures in `Melee` and `Shoot` with a damaged block, and a screenshot showed a figure shooting.

Not observed: the blends and swings in motion, or a person playing.

Left open from the review (minor): the walk/jog drops to rate 1 during the 0.15 s blend out; a Small in catch-up (780 cm/s) hits the rate clamp of 4 and slides about 15%; nothing checks `WalkClipSpeed`/`JogClipSpeed` against the measured clips; a missing `ABP_Stickman` would stop melee damage without a log message; the blueprint script does not check the compile result.

Skill pack verdict: `ue-ai-toolsets` named the AnimBlueprint DSL toolset, which made the blueprint scriptable (most useful of the pack here). `ue-animation-system` supplied the slot, layered blend and notify design. `ue-pie-python` and `ue-automation-and-testing` were not needed; neither warned that ticking a skeletal mesh component asserts in a bare test world.

## Stick figure movement, stage 1 (2026-12-25)

Small and Medium now jog (`A_Stickman_Jog`), Large walks; play rate comes from the stride each clip really covers (`ASandboxDummy::GaitPlayRate`). Walk, idle and melee were rebuilt and the legs are solved from a planned foot path. Two faults in the old generator are fixed: elbows never bent (the rotation only twisted the forearm) and the guard and recoil leaned the wrong way, so shoot and defend look different too. Details: [design](superpowers/specs/2026-12-25-stickman-movement-design.md), [plan](superpowers/plans/2026-12-25-stickman-movement.md).

Measured by `scripts/ue py scripts/measure_stickman_anims.py` (PY PASS, all checks): a planted foot slid 46% of the ground speed at every size before; now Small 0%, Medium 0%, Large 1% at their normal speeds. The Foot bones sit at the knee and skin no vertices, so feet are measured at the bottom of the shin. `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 137 passed; `scripts/ue run` RUN PASS. Side views drawn from the bone positions were checked by eye.

Not observed: the clips moving on screen (`scripts/ue shot -SandboxAutoWalk` catches the figures after they reach the map edge), or a person playing. Melee damage still applies before the swing; animations still switch without blending (stage 2, waiting on the user's comparison). Local copies of the old clips for comparison are in `Content/Characters/Stickman/Before/` (not committed).

Skill pack (`unreal-engine-skills`, not committed): `ue-animation-authoring` helped with the numeric pose check (`AnimPose`) and the quaternion sign rule. It does not cover how to make motion look right, and did not reveal the skeleton faults; measuring did.

## Team builder screen (2026-12-23)

The builder is now a screen in the menu style ([game design](game-design.md#flow-in-the-sandbox-temporary)). `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 135 passed. In a real 1280 x 720 window with injected keyboard, gamepad and mouse events: keys 1, 3, Shift+3 and Backspace edited the team, D-pad and A added and removed units, a full team passed focus to the row's - button, Esc and B went back, controller Menu and Enter started matches. That run found the controller unable to leave the Commander's - button; fixed and re-run. With `WBP_Builder` or `WBP_BuilderRow` moved away the game logged the missing screen without crashing.

Not observed: a person playing it, a physical controller, other resolutions for this screen.

## Main menu (2026-12-22)

The game opens on a Fantasy Battles main menu, then army and map selection, then the team builder. See [game design](game-design.md#flow-in-the-sandbox-temporary).

Checked: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 134 passed (new: `Menu.*`, each seen to fail first). `scripts/tests/selftest.sh` has one failure that predates this work (the `shot` case expects 8 dummies, its fixture has 4). Screenshots at 1280 x 720 (all four `-SandboxMenu=` screens) and at 1920 x 1080 and 2560 x 1080 (main menu and new game). In a real 1280 x 720 window, with keyboard, gamepad and mouse events injected by a temporary probe that was not committed: focus moved between the menu controls, popups returned it to their opener, B did nothing on the main menu, the builder keys worked after the menus, and matches started for Orcs and Elves with their emblem, portraits and the previewed seed. With `WBP_MainMenu`, `WBP_MenuButton`, `WBP_MenuPopup` or `WBP_Minimap` moved away the game logged the missing screen and did not show it. A review found that the last three gave a screen with no buttons or a crash; fixed, and each was re-run.

Known and not fixed: `-SandboxSeed=0` makes New game read the map as missing; holding Esc or B can go back two screens (since 2026-12-26 screens ignore repeats of those keys; not tried again between these screens); no test presses the New game button (the window walk-through did).

Seen and left as is: at 2560 x 1080 the 3D view has black side bars behind the menu.

Not observed: a person playing it; a physical controller; a Dwarf match in a window (covered by tests); Exit actually closing the game; full screen; a packaged build.

## Default commander (2026-12-22)

The team builder now opens an empty team with the Commander already selected. `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 121 passed (`Team.BuilderFlowAndBudget` updated, and seen to fail before the change). Not observed: the builder screen in a game window.

## Menu reference (2026-12-22)

The [UI guide](menu-style.md) and [browser preview](menu.html) cover the main menu, settings, team name entry and quit confirmation. Chrome rendered the menu at 1280 × 720 and the validation popup at 1920 × 1080. A temporary browser check verified both font loads, Cancel focus, reduced motion toggle, empty and valid submission and horizontal fit at 1080p. No runtime changes, editor build, HUD tests or play check. The new body font remains source-only.

## Controls and camera planning

The [design](controls-and-camera.md) and [five-phase implementation plan](controls-and-camera-plan.md) are ready for handoff. Start with action camera framing and switching. This documentation change leaves the [existing controls](game-design.md#controls-implemented) and verification results unchanged. No new gameplay or playtest results are claimed.

## Gamepad, phase 5 (2026-12-22)

LT tactical view, RT contextual order, L3 selection wheel, D-pad Right select all, R3 recentre, a tactical aim reticle and hints for the device in use. See [game rules](game-design.md#controls-implemented).

Checked: `scripts/ue build` and `scripts/ue test` pass (121). In a real 1280x720 window with injected gamepad events on seed 1: the wheel chose groups 2 and 3, a trigger order moved them and they arrived facing the dragged way (97 degrees), B cancelled an order without moving anyone, the reticle moved both ways, RB switched, D-pad Right selected all, and the action view took an order with its facing turned, X sent the groups to the reticle, moving the mouse took control back in the tactical view, and the builder showed its cursor after controller use.

A review found, and these were reproduced before fixing: an invisible cursor in the builder after controller use; the mouse not taking over in the tactical view; X ordering to the screen centre, on top of your own group; the wheel not closing with everyone dead; and a held order's facing jumping if the other device was touched.

Not observed: any physical controller, so dead zones, stick feel and button labels are untested; a person playing it; the toggle option; the plan's Heavy and Mixed teams (the Swarm team is covered only by the automated placement timing).

From the code, not observed, and older than this work: in the action view the right stick's up may look down.

## Placement and facing, phase 4 (2026-12-22)

Line-abreast placement with a live preview, right drag to set facing, and arrival that turns the formation.

Checked: `scripts/ue build` and `scripts/ue test` pass. Seven groups plan in under 1 ms on a generated map. In a real window with injected input: the hover preview marked a group moved off the arch, a right drag previewed facing 90° and both groups arrived facing it within 50 cm of their spots, Esc dropped a drag without touching orders, and in action view turning the view during a hold set the facing.

A later review found, and tests reproduced before the fixes: the arrival facing fought attack aiming and snapped back whenever a follower stopped; travel direction was measured from the formation's corner (14 degrees off straight ahead, 135 when ordered to its own spot); room was reserved for another facing than the one placed; the preview stayed stale after an enemy died; a small mouse movement over a far spot forced a facing; the prompt did not stay on what the button went down on.

Not observed: a person playing it; the red rejected state on screen; water on screen; a casualty during a drag in a real window.

## Recipients and contextual orders, phase 3 (2026-12-22)

Selecting with Shift+1-8, R, tactical click and box; Esc; right click to move, attack or follow a named group; G unchanged. Rings, tags, follow lines and a prompt beside the crosshair or cursor.

Checked: `scripts/ue build` and `scripts/ue test` pass. In a real 1280x720 window with injected input on seed 1: tactical click and box selected the groups under them, right click moved and set a follow leader in both views, Esc, R and the middle-drag orbit behaved. Screenshots showed the marks, prompt and box. Priority attack, leader loss and hidden targets are covered by automation only.

Not observed: a person playing it; Shift with click or box; Q released or focus lost in the middle of a drag; an attack order given in a real window.

## Tactical view, phase 2 (2026-12-22)

Phase 2 of the [controls and camera plan](controls-and-camera-plan.md). Not yet played by a person.

Hold Q for a higher camera over the controlled group: 15 m (wheel 12-18) at 52 degrees down, centred, reached in 0.3 s. A cursor appears; WASD, switching and the order keys keep working and time runs as before. Middle click recentres; a middle drag orbits, pitch held to 45-60 degrees. Releasing Q restores the action pitch and zoom and keeps any turn made. Each view remembers its own zoom until the next match. A toggle replaces hold with `bTacticalViewToggle` under Project Settings > Game > Skirmish Camera. B, a new match and losing every group return to the action view. The cursor has no click action yet (phase 3), and G still aims at the screen centre.

Checks: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 101 passed (new: `Tactical.*`). Real window (M1,L1, seed 1), with key and mouse events injected into the game's own input by a temporary probe that was not committed: Q showed the cursor and released capture with Q still held; W walked the group; a drag turned the view and its release did not recentre; a click recentred; releasing Q returned to exactly -24 degrees and 798 cm with capture back; losing viewport focus released Q and W and left the view.

A review of the branch found, and each was reproduced before fixing: a second middle press within the double-click time gave no mouse capture, so it did not orbit and its release recentred (fixed, and re-run in the real window); recentring while the view was rising could leave the tactical pitch outside 45-60 degrees; recentring just after releasing Q snapped the pitch; the hint said Hold Q with the toggle on.

Not observed: a person's hand on any of it, the toggle option, the wheel, switching or B while in tactical view in a real window, full screen, the cursor leaving the window.

## Action camera and switching, phase 1 (2026-12-22)

Phase 1 of the [controls and camera plan](controls-and-camera-plan.md). Not yet played by a person.

**Straight-down camera, fixed.** On the first frame the window captures the mouse, it reports the cursor being moved as a look delta. Logged on every launch: about (75, -60) on frame 1; in the first measured launch (54, -13) turned pitch -10 into -43 and it stayed there. Mouse look is now ignored for 0.2 s (and at least two frames) after capture and at match start. With the fix, launches with no mouse movement end at exactly the default pitch.

**Framing.** Before: -10 degrees always; lone Commander 300 cm, Medium triangle about 705 cm, Small square about 355 cm. Now (`SandboxCamera.h`, Project Settings > Game > Skirmish Camera): lone 420 cm (Large 483) at 15 degrees over the shoulder; formations 650 cm plus 0.9 x the formation radius (triangle 798, square 726) at 24 degrees, centred. Wheel limits 350-500 lone, 600-900 formation. Field of view 90.

**Also new:** wheel zoom, middle-click recentre, Shift + Tab; cycling skips wiped-out groups; a switch within 15 m with nothing in between travels for 0.3 s, otherwise it cuts with a short fade; a fallen anchor passes to the next member, a fallen group to the next living slot, and with nobody left the view holds. Stragglers count no farther than their formation spot plus 150 cm. Walls pull the camera in at once and it eases back out. Character capsules no longer block the camera (before, a follower behind the player could push it in).

Checks: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 94 passed (new: `Camera.*`, `Switch.NearBlendsFarCuts`, `Switch.CycleSkipsEmptySlots`, `Switch.LossesHandControlOn`). 1280x720 screenshots of C1, M1, S1, L1 and C1,S7 launches, and of the builder on a plain launch. Real mouse movement reached several capture windows and tilted those shots; they were retaken.

Not observed: any key or wheel input in a real window, the switch travel and cut fade on screen, walking past walls, trees or through a narrow gap, losses in play (nothing can hurt a unit yet), a match started through the builder's Start button.

Fixed after a review of the branch, each with a test that failed first: shots no longer block the camera; a focus stopped by a wall no longer collapses the camera distance to zero; recentre uses the facing at the click instead of chasing the turning body.

Left as is: a near switch made while walking starts with a small jump (about 60 cm by estimate, not observed), because the travel starts from the camera's unlagged position.

Also left: when an AI group's anchor dies, its pending move order is lost with it (older behaviour; phase 4 covers casualties).

## UMG match HUD (2026-12-22, implemented)

Roster, active group, order buttons, minimap and overhead health and defense bars are UMG widgets in Content/UI (see architecture.md). Verified 2026-12-22: `scripts/ue build` BUILD PASS; `scripts/ue test` TESTS PASS, 81 passed; 1280x720 screenshots showed the three-group and eight-group rosters, portraits, order buttons, minimap dots at both ends and a bar over the controlled group. Not seen: enemy bars at close range, the order highlight changing on a key press, or anything in the widget editor. No person has judged the look. Portraits are white-background crops of the concept art.

[HUD art](hud-assets.md) imported and wired in 2026-12-22: icons above their key letters, panel and minimap frames, Alegreya SC Bold and the team emblems. The six `WBP_*` assets were regenerated (none had hand edits). `scripts/ue build` BUILD PASS, `scripts/ue test` 81 passed, and a 1280x720 screenshot showed the frames, font, icons and the dwarf emblem. The orc emblem is covered by a test but has not been seen in play. No manual play check.

## Map generator (2026-12-22, implemented)

Every Start builds a new 200 x 200 m map (hills, water, road, boulders, pines, ruins, fences, brush, rubble) and places the team at the -X end and the enemy blocks at the +X end. Units path round obstacles and living enemy blocks, water and slow patches halve speed, and Attack units need line of sight. The seed is shown top right; `-SandboxSeed=N` fixes it; `-SandboxFlatArena` gives the old arena. See [architecture](architecture.md) and [decisions](decisions.md#random-map-generator-2026-12-22).

### Checks on 2026-12-22 (MacBook Pro M4 Pro, UE 5.9, Development editor build run with `-game`)

| Check | Result |
| --- | --- |
| `scripts/ue build` | BUILD PASS, 0 errors, 0 warnings (target was already up to date) |
| `scripts/ue test` | TESTS PASS: 71 passed |
| `scripts/ue run` | RUN PASS: 8 dummies, random seed 1725360925, planMs 1.7, buildMs 42.0, 1647 objects |
| `bash scripts/tests/selftest.sh` | 1 FAILED: `shot: ready log + valid png passes`. check_shot.py asks check_run.py for 8 dummies and the fixture run_ok.log has 4. All other checks ok. Not fixed. |

**No match was started by hand.** Pressing Start needs a person, so every measured match started itself through `-SandboxTeam=`. The normal flow with no flags (team builder, then Start) has not been played or timed.

After the final review the same day, enemy blocks became obstacles to paths, the first team builder screen got a map behind it, and `MaxSlopeDegrees` was capped at 44:

| Check | Result |
| --- | --- |
| `scripts/ue build` | BUILD PASS, 0 errors, 0 warnings |
| `scripts/ue test` | TESTS PASS: 78 passed. New: `Map.OrderPastEnemyBlock`, `OrdersBehindEnemyLine` (seeds 1, 4, 5, 9, 12, there and back), `FollowersRoundEnemyBlock`, `DeadBlockIsNoObstacle`, `LargeGoesRoundNarrowLine`, `MeleeDestroysBlocks`, `BuilderHasBackdrop` |
| `scripts/ue run` | RUN PASS: 8 dummies |
| One-off sweep, headless | 180 of 180 orders arrived: one group of each size, seeds 1-10, with 10, 14 and 20 blocks in the line, to (9400, 200) behind the line and back to the start zone |
| Screenshot of the first builder screen (launch without `-SandboxTeam=`) | Hills, a river, trees and boulders behind the panel, sky above, and the black void past the far map edge |
| Path timing, headless | Path across the map: 1.4 ms with grids to build, 0.14 ms after, both as before. The first path of a size after a block appears or dies: about 1.0 ms. `SteerPoint`: about 2.9 microseconds, as before |

The frame rates below were measured before this change and not again.

Default team attacking (S1,M1,L1, every group but the first in Attack): 3-4 blocks left at 80 s, all destroyed at about 87-90 s, in the reviewer's headless runs over 12 seeds before the change. After it, a headless test world over seeds 1-12 gave 2-4 left at about 80 s and none after 87-91 s. Group 1 never attacks, because the player controls it.

Map ready, target 5 s: met.

- Planning 1.6-1.7 ms, building 11.6-12.6 ms in the measuring runs (seeds 1 and 2).
- From the start of map generation to the end of the first engine frame: 0.57-0.66 s. This was a match started during engine start-up, taken from log timestamps and the CSV profiler. When the frame reached the screen was not observed.
- Engine start-up before that took 9-11 s in this editor build.

Frame rate, target 60 fps: met on average, and at the 99th percentile in the runs of the table; single frames were slower, and the reviewer's full-screen fight had a 99th percentile just over 16.7 ms (below). Measured with the CSV profiler, leaving out the first 3 s. `r.VSync=0` and `t.MaxFPS=0`, but frame times sit at 8.33 ms, so the display's 120 Hz appears to limit the figure. Scalability Epic (3), screen percentage 100, TSR.

"Standing" is about 30 s with nobody moving. "Attacking" is about 92 s with every group but the controlled one on `-SandboxAttack`. C1,S7 is the largest team (29 characters); C1,L7 has the most large units (8 characters); the default is S1,M1,L1 (8).

| Case | Window | Seed | Average ms | Worst ms |
| --- | --- | ---: | ---: | ---: |
| Default, standing | 1280x720 | 1 / 2 | 8.34 / 8.33 | 28.6 / 11.7 |
| C1,S7, standing | 1280x720 | 1 / 2 | 8.33 / 8.33 | 11.4 / 10.4 |
| C1,L7, standing | 1280x720 | 1 / 2 | 8.33 / 8.33 | 10.4 / 9.7 |
| Default, attacking | 1280x720 | 1 / 2 | 8.33 / 8.34 | 21.3 / 28.0 |
| C1,S7, attacking | 1280x720 | 1 / 2 | 8.33 / 8.33 | 20.1 / 23.8 |
| C1,L7, attacking | 1280x720 | 1 / 2 | 8.34 / 8.33 | 27.0 / 18.9 |
| C1,S7, standing, whole map from above | 1280x720 | 1 | 8.33 | 10.2 |
| C1,S7, attacking, whole map from above | 1280x720 | 1 | 8.33 | 20.1 |
| C1,S7, standing | full screen, 1352x849 | 1 | 8.55 | 17.1 |
| C1,S7, attacking | full screen, 1352x849 | 1 | 8.46 | 19.9 |
| Default, standing | full screen, 1352x849 | 2 | 8.55 | 17.7 |

- Average thread times: game 1.1-1.9 ms, GPU 5.8-6.9 ms, RHI 1.2-1.7 ms. The render thread tracks the frame time.
- Frames over 16.7 ms: at most 4 per run at 1280x720; 18-60 per run full screen (99th percentile 16.5-16.6 ms).
- All rows were measured with `-SandboxTeam=` while the follow camera still looked almost straight down (fixed since), so those with the follow camera probably showed mostly bare ground.
- The reviewer measured the normal view, C1,S7 attacking on seed 1: at 1280x720 average 8.33 ms, 99th percentile 9.4 ms; full screen 1352x849 average 8.62 ms, 99th percentile 17.3 ms.
- In the attack runs the follow camera stayed at the start end, so most of the fighting was off screen. The view from above covers that case only at a distance. The state dump at 80 s showed the C1,S7 and C1,L7 teams had destroyed all 10 blocks.
- Not measured: a packaged build, a larger window than 1352x849 (Retina pixels or 4K), another computer, a player moving the camera through the fight, the largest allowed map rules.

### What no person has judged

- The look of the maps, units and objects.
- The feel: moving, hills, slow ground, group behaviour, how a fight reads.
- Fairness: maps are not mirrored or balance-scored.
- Playing a match by hand, including the builder's Start button.
- A packaged (cooked) build. It has not been made or tried.

The agent saw screenshots during development. That is not a judgement of look or feel.

### Known limits

Seen or found in review, and left as they are.

- A ranged group's leader stops at the edge of its own range, so members behind it often cannot fire. This rule is older than the map work and was left alone.
- Units do not path round each other. When six groups were sent to one point in the start zone, some jammed: a group stopped up to about 10 m short, or a member kept pushing. It happens without enemy blocks too.
- There is nothing beyond the map edge, only a black void.
- Enemy HP labels overlap.
- Shots and sight pass through a ruin arch's lintel.
- Units do not path over fences, but a jumping Medium or Large unit can probably clear a fence or a low boulder (from the jump settings; not tried).
- A group member whose formation spot is under another group's unit may push against that unit.
- A unit ordered onto a blocked spot may end up on the far side of a wall.
- On slow ground a unit may briefly step back when its path is renewed.
- A large melee leader that is jammed may stand for up to 10 s although a way exists. It does not try a farther hidden enemy that it could reach.
- Switching control during an attack approach may leave stale approach state.
- Teams from edited rules that are very large can spill out of the start zone or the map edge, without a warning.
- Some edited map rules are accepted although they make planning slow (a very wide route on a fine grid). Planning time with the largest allowed rules is not measured.
- A blocking model override without collision is not warned about.
- In editor builds each new map adds to the derived-data cache.
- One early headless test run hung for 600 s at frame 0. It did not recur and the cause is unknown.

## Implemented in source

- A native Unreal Engine 5.9 C++ project named SkirmishSandbox.
- The runtime game mode's flat arena (`-SandboxFlatArena`) is a 40 × 40 meter enclosed arena (enlarged from 20 × 20 for longer walks; the placed SandboxArena actor in the map picks the size up from the class) and spawns four dummies.
- On the generated map the placed arena and dummies are removed when play starts.
- The controls are commander-first: 1-7 select groups, a double tap takes control, Tab returns to the Commander, and each group holds one order. See [current controls](game-design.md#controls-implemented).
- Each dummy is the Fab "Free Pack - Stickman (Rigged)" skeletal mesh (Content/Fab), tinted per slot through its `BaseColorFactor` material parameter. The pack has no animations, so `scripts/create_stickman_anims.py` generates Content/Characters/Stickman/A_Stickman_Walk and A_Stickman_Idle from the skeleton. The dummy plays them in single-node mode: idle when still, walk above 10 cm/s, play rate scaled by speed. The same script generates A_Stickman_Melee (right arm winds up overhead and chops, 0.6 s), A_Stickman_Shoot (both arms point forward with a recoil kick, 0.5 s) and A_Stickman_Defend (forearms folded up in a guard, looping). The dummy picks the sequence in `UpdateAnimation`: an attack in progress (played once when the hit lands or the shot leaves), then walk, then the guard for an AI dummy on Defend, then idle. The state dump reports each dummy's `anim`; `-SandboxDefend` puts the AI groups on Defend, and `-SandboxAttack` sends them attack-moving.
- Space jumps and hold Left Ctrl crouches (capsule shrinks, mesh squashes).
- The HUD shows group cards, order buttons, a minimap, enemy target plates, numbered flags and fading command lines, off-screen arrows, scout sightings, a crosshair and key hints.
- The default and editor startup map is Content/Maps/SandboxArena.umap. It holds a placed SandboxArena actor (floor, walls, sun, sky light) and four SandboxDummy actors with Slot 0–3, all visible in the editor viewport. With `-SandboxFlatArena` play uses the placed arena; a match replaces the placed dummies with the team.
- An older editor preview level exists at Content/Maps/SandboxPreview.umap.
- scripts/create_sandbox_preview.py can create the preview through Unreal's Python plugin when the level does not already exist. It does not overwrite an existing level.

- Team creation rules (C++), revised 2026-12-15: 1,200 points, 8 command slots, exactly one Commander plus Small Groups (4 characters), Medium Groups (3) and Large Units (1), 150 points each. `FSkirmishTeam` adds, removes, counts (points, characters, slots), validates for editing and checks competitive readiness; `BuildRoster` expands selections into characters. Presets, costs, slots and character counts are editable in Project Settings > Game > Skirmish Team Rules (Config/DefaultGame.ini); invalid values are reported. See game-design.md and architecture.md.
- Group control: the player controls a whole group. The group's anchor is possessed and the other members hold a square (Small Group) or triangle (Medium Group) around it; orders go to other groups as a whole; formation re-forms to the surviving member count. See decisions.md.
- Not implemented: units avoiding each other, Commander customization, a computer opponent with tactics, abilities, a full team UI, a second team and victory conditions.

- Team builder and sized spawning: play opens on a team builder screen (points bar, command slots, one row per selection type with stats, +/- buttons, Start). Start expands the selections into characters and spawns them; Small is half height, Large 50% taller, walk speed and HP come from the stats. The match menu returns to the builder. Up to 29 characters. Launch flags: `-SandboxTeam=C1,S3,M2,L2` (S/M/L groups and units, C Commander) skips the builder, `-SandboxOverview` views the squad from a fixed camera.

- Combat: ranged units fire projectiles and melee units strike; 10 red enemy blocks stand in the far start zone (or along the +X wall of the flat arena) in one of four [states](game-design.md#test-enemies), so units on both sides can take damage and die. Numbers are in Project Settings > Skirmish Team Rules and are guesses.

## Verification

Added 2026-12-17 (combat): `scripts/ue build` BUILD PASS (0 errors, 0 warnings), `scripts/ue test` TESTS PASS: 28 passed (new: Combat.AttackStanceHitsClosestEnemy: default attack types and 10 m range, ten 100 HP blocks at the edge, closest target, out-of-range walking, projectile fired and damaging, attack timer, melee only when adjacent, dead block removed). `scripts/ue run` RUN PASS. Not observed: a person playing it, a screenshot of the blocks or projectiles, group members shooting during play (the test world does not tick components, so projectile flight was stepped by hand).

Added 2026-12-15 in worktree camera-group-third-person: the camera is third person on the controlled group. `ASandboxController::UpdateGroupCamera` (every tick) orbits the centre of the active group and sets the arm length: a Commander or single unit gets 300 cm x body scale (close), a group gets 440 cm x scale + 1.6 x the formation radius (further back), eased with `FInterpTo`; the arm has camera lag (7) and collision. `scripts/ue build` BUILD PASS and `scripts/ue test` TESTS PASS: 27 passed (Team.PlayerControlsWholeGroups now checks a group camera is at least 1.3x a Commander's arm). Not observed: the look of the camera (`scripts/ue shot` failed in the worktree because LFS assets were not pulled: StickMan_M.uasset has an invalid package tag), or a person playing it. Distances and lag are first guesses to tune by feel.

Added 2026-12-15 in worktree group-control: `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 27 passed (new: Team.PlayerControlsWholeGroups, which spawns a Commander, a Small Group and a Medium Group, checks the anchor is the possessed pawn, that selecting a member selects its group, that the group keeps within 400 cm of the anchor while it walks 5+ m, that Tab cycles groups, that stance and move orders reach whole other groups, and that a destroyed member leaves three survivors; Team.FormationShapes). Two older tests were adjusted: the four-dummy fixture is now four independent Medium dummies again, and follow spots grew for bigger groups. Not observed: the game window, the look of groups in formation, the camera behind a group, or a person playing it.

Added 2026-12-15 in worktree team-selections (selection-based team rules): `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 25 passed. The 15 `Team.*` pure-rules tests cover the ten requested cases (Commander + seven Small / Medium / Large groups, mixed teams, second Commander, ninth selection, over budget, removal recalculation, incomplete team, team without a Commander) plus default values, invalid selection types, configuration validation, readiness following the configured rules, and the roster. The existing sandbox team tests (spawn with real speed, builder flow, 29-character team) were updated to selections and pass. `scripts/ue run` was run in this worktree and returned RUN FAIL because the Git LFS assets (Stickman, SandboxArena map) are unfetched pointers here; this is the known worktree limitation and not caused by this change, so the in-game run and screenshot of the new four-row builder were NOT observed. Not observed: the Project Settings page in the editor UI and a save to DefaultGame.ini. Stat values are untested design guesses. The earlier verification entries below describe the previous per-character rules.

Added 2026-12-15 in worktree team-spawn: `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 17 passed (new: Team.ParsesAndPrintsTeamText, Team.SpawnsSizedDummiesWithRealStats, Team.BuilderFlowAndBudget, Team.BiggestTeamsFitTheArena). The sized-spawn test measures real speed (walks each size for 1.5 s: within 5% of 600, 450, 300 cm/s). `scripts/ue run` (now with `-SandboxTeam=S2,M1,L1`) RUN PASS: scale 0.5/0.5/1/1.5, HP 12/12/27/54, resting heights 50/50/98/146. Screenshots observed by the agent: the builder screen (empty team, Start greyed) and a six-character overview showing S, M and L heights side by side with HUD cards. Not observed: a person clicking the + / - / Start buttons or pressing the keys in the builder (the click hit-test and cursor mode are untested; the controller calls behind them are tested), the B key, the look of 24 characters on screen, and walking or jumping feel at each size. A later run on merged dev found Team.BuilderFlowAndBudget failing (the test assumed an empty starting team; the builder reopens with the current team). The test was fixed and the full suite re-run: 17 passed. The overview shot was taken with a debug camera; the default follow camera then looked almost straight down in launches with `-SandboxTeam=` (fixed 2026-12-22, see the phase 1 section).

Added 2026-12-15 in worktree team-creation: `scripts/ue build` BUILD PASS (0 errors, 0 warnings) and `scripts/ue test` TESTS PASS: 13 passed (6 new `SkirmishSandbox.Team.*`: costs and derived maximums, single-size teams filling the budget, mixed teams including 4S+4M+3L and 12S+4M+1L, rejection over budget, removal, validation). A headless `scripts/ue py` read the settings default object and printed budget 1200 and HP/cost/speed for the three sizes (12/50/600, 27/100/450, 54/200/300); that script's exit still reported PY FAIL because the Stickman mesh is an unfetched Git LFS pointer in the worktree (SandboxDummy CDO load errors), unrelated to this change. Not observed: the Project Settings page in the editor UI, and a save of edited values to DefaultGame.ini. The stat values are untested design guesses.

Added 2026-12-15 in worktree jump-crouch-orders: `scripts/ue build` BUILD PASS and `scripts/ue test` TESTS PASS: 7 passed (new: Move.JumpAndCrouch, Stance.GroupOrdersAndPosture, Orders.MoveToPoint). A `scripts/ue shot` shows the new squad strip and hint lines. Not observed: a person pressing Space, Ctrl, Z/X/C, Shift+number or G; the camera-aim trace in `OrderMoveToAim` and the move-order flags in the HUD (tests call `OrderMoveTo` with a fixed point); the look of the squashed crouch.

Earlier checks, from 2026-12-15, before the generated map:

| Check | Status |
| --- | --- |
| Editor target build | `scripts/ue build` returned `BUILD PASS` (0 errors, 0 warnings), Xcode 27.3, UE 5.9. |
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

- Early screenshots showed the camera looking almost straight down. Cause found and fixed 2026-12-22 (phase 1 section).
- An early state dump showed unpossessed dummies staying at their spawn height. The 2026-12-22 `run` shows each size resting at one height on the map's flat start zone.

## Important distinctions

- Verified 2026-12-15 in a separate worktree: `scripts/ue build` PASS, `scripts/ue py scripts/create_sandbox_map.py` PASS, `scripts/ue test` 3 passed, and `scripts/ue run` loaded /Game/Maps/SandboxArena with the four placed dummies at z=98 (its only errors were port 8000 held by an open editor). The editor viewport itself was not screenshotted.
- The Entry map is still empty by design. Use SandboxArena.
- SandboxPreview is a separate editable inspection map. Use SandboxArena for gameplay tests.
- Preview dummies have default materials. Runtime colors are assigned by SetSlot.
- Dummies path around obstacles on the generated map only.

## Next work

1. The owner plays the commander-first controls in the game window: defend one group, scout with another, attack-move a third while advancing.
2. Fix what that finds and record the results here.
3. Adapt the gamepad to the new orders, after trying a physical controller.
4. Try a packaged build and measure it.
5. Decide match rules and a second team (see roadmap.md).

## Workspace notes

- The project is a Git repository. Git attributes for Unreal asset LFS are present. Config/DefaultEngine.ini carries an uncommitted local Android File Server section with a security token; keep it out of commits.
- Binaries, Intermediate, Saved and DerivedDataCache are generated locally and ignored.

- Sky: `ASandboxArena` now has a SkyAtmosphere component and flags its Sun as the atmosphere sun light, so the real-time-captured SkyLight has a sky source (fixes the "skylight requires a skyatmosphere, volumetric cloud or isSky mesh" editor warning). Build passes; the warning was not observed in the editor.

Added 2026-12-15 in worktree group-cohesion-commands: group speed cap and velocity feed-forward following (cohesive movement), and a command selection that starts empty with Shift + number adding groups. `scripts/ue build` BUILD PASS; `scripts/ue test`: TESTS PASS, 27 passed. The camera-arm assertion in Team.PlayerControlsWholeGroups had been failing before these changes because the bare test world never runs `PlayerTick`; the test harness now calls `UpdateGroupCamera` (made public) each frame. New or changed assertions that pass: orders reach nobody with an empty selection, a plain group switch clears the selection, only the selected group obeys, members' speed stays at or below the group's slowest, worst spread while walking under 320 cm. Not observed: a person playing it, so the feel of the group moving together is untested.

Added 2026-12-15 in worktree group-cohesion-commands: stances persist when control changes, and Z/X/C with no selection set the controlled group's stance. `scripts/ue build` BUILD PASS, `scripts/ue test` TESTS PASS: 27 passed (Stance.GroupOrdersAndPosture now checks: Attack set on the controlled unit survives switching away and back, a released defender crouches, selected-only orders). Not observed: a person playing it.
