# Playable Elves Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Elves can be chosen, bought and fielded by the computer, using the High Archer, Woodland Swordsman 01 and Ranger 02 models.

**Architecture:** The three Blender masters go through the existing export, import and blueprint scripts, which learn to process named units only. Each model gets a body class in `SkirmishArmyBodies`. The throw component learns to launch from the bow hand and to hide the arrow whenever the shot clip plays. Elves are offered last, by one line in the rules.

**Tech Stack:** Blender 5.3, Unreal Engine 5.9 C++ and Python, Unreal automation tests, `scripts/ue`.

**Spec:** [Playable Elves](../specs/2026-12-29-playable-elves-design.md)

## Global Constraints

- Offered Elf units: Warriors, Archers, Marksmen, Pathfinders, with the Elf Commander. Guards, Riders, Brute and Elites stay hidden. No stat, price or rule changes.
- The approved close meshes and all animation keys stay unchanged. Meshes may be renamed.
- Model names stay `High_Archer`, `Woodland_Swordsman_01` and `Ranger_02`.
- The 12 existing units' FBX and `.uasset` files must not change. Check with `git status` after every export and import.
- The shot plays in full from its first frame, hurried to the unit's time between blows. Release is zero-based frame 57, rearm 76.
- The arrow is for show. Damage never depends on it.
- Follow `/ponytail:ponytail`. Close Unreal before `scripts/ue` and imports. Work on `dev`: no worktrees, no push.
- Stage files by path, never `git add -A`: other work shares this checkout. Leave the Undead pictures alone. Commits are signed through 1Password: if one times out, stop and ask, never bypass signing.
- After each C++ task: `scripts/ue build && scripts/ue test --changed`. The full `scripts/ue test` runs once, in Task 8.
- **Waiting on the [balance rules](2026-12-29-balance-rules.md):** Tasks 1 and 3 can start now. Tasks 2, 4 and 5 need its Task 4 committed, because it is changing `MulticastStrikes`. Task 6 needs that whole plan committed.

## Review Focus

- An archer killed while drawing: no arrow appears (Task 4).
- A shot interrupted by another blow: at most one arrow, and the held arrow comes back afterwards (Task 4).
- An archer who shoots while guarding: the arrow stays in the fingers (Task 4).
- An archer in close combat: no arrow flies, neither a real one nor the baked preview (Task 4).
- A mistyped unit name given to the scripts: it fails with the name, instead of silently processing nothing or everything (Task 1).

## File Structure

| File | Job |
| --- | --- |
| `scripts/export_armies.py`, `import_armies.py`, `create_army_animbps.py` (modify) | Named units; `arrow` under the chest; several gear meshes |
| `scripts/export_projectiles.py`, `import_projectiles.py` (modify) | The arrow; named projectiles |
| `scripts/create_skirmish_map.py` (modify) | Third lineup group |
| `SourceArt/Armies/Elves/*` (modify) | Mesh names, distance versions, verifiers, records |
| `Characters/SkirmishArmyBodies` (modify) | Three bodies and their roles |
| `Characters/SkirmishThrowComponent` (modify) | Launch bone; hiding in close combat |
| `Army/ArmyRules.cpp`, `Sandbox/SandboxCombatLog.cpp`, `UI/SkirmishHudState.cpp` (modify) | Offered units; "Elf" in the log; red emblem |

C++ paths are under `Source/SkirmishSandbox/`. No source file is added, so the code map keeps its rows.

---

### Task 1: Records and scripts for named units

**Files:**
- Modify: `scripts/export_armies.py`, `scripts/import_armies.py`, `scripts/create_army_animbps.py`, the three Elf READMEs, `SourceArt/Armies/README.md`, `SourceArt/Armies/Elves/Archery.md`
- Test: `scripts/tests/test_export_armies.py`

**Interfaces:**
- Produces: environment variable `ARMY_UNITS`, a comma-separated list of unit names read by all three scripts. Empty or unset means every unit.
- Produces, in `export_armies.py`:

```python
def listed_masters(root, only=()):  # raises ValueError naming any unit in `only` that units.json lacks
def exported_parent(bone, parent):  # 'spine_02' for 'arrow', else parent
```

- [ ] **Step 1: Record the approval** of 2026-12-29: all three models and all their animations. Add the art guide's status block to each unit README, at stage 6 "distance versions" for the archers and stage 7 "in Unreal" for the Swordsman. Correct the "pending" and "remaining actions" sentences in all five files.
- [ ] **Step 2: Write the failing tests**

```python
def test_only_named_units(self):    # units.json lists Warrior and Troll, both masters exist
    self.assertEqual(listed_masters(root, ["Troll"]), [troll])
def test_unknown_name_fails(self):
    with self.assertRaisesRegex(ValueError, "Trol1"):
        listed_masters(root, ["Trol1"])
def test_arrow_hangs_from_the_chest(self):
    self.assertEqual(exported_parent("arrow", "root"), "spine_02")
    self.assertEqual(exported_parent("point", "arrow"), "arrow")
    self.assertEqual(exported_parent("axe_r", "hand_r"), "hand_r")
```

- [ ] **Step 3:** `python3 -m unittest scripts/tests/test_export_armies.py`. Expected: FAIL, `exported_parent` cannot be imported.
- [ ] **Step 4: Implement.** Use `exported_parent` where `export()` sets `dst.parent`. Change the mesh check to `len(parts) >= len(rigs) + 1`: the parts are joined anyway, so bow, string and arrow can stay separate in the master. The two Unreal scripts skip units not named and raise if a name matches nothing.
- [ ] **Step 5:** Run the tests again. Expected: PASS.
- [ ] **Step 6:** Commit `feat(scripts): process named army units and hang the arrow from the chest`.

---

### Task 2: Woodland Swordsman in the game

**Files:**
- Modify: `Woodland_Swordsman_01.blend`, its `verify_motion.py`, `SourceArt/Armies/units.json`, `Characters/SkirmishArmyBodies.h/.cpp`
- Create: `SourceArt/Armies/Elves/FBX/Woodland_Swordsman_01/`, `Content/Characters/Armies/Elves/Woodland_Swordsman_01/`
- Test: `Characters/Tests/ArmyBodyTests.cpp`, `scripts/tests/test_export_armies.py`

**Interfaces:**
- Consumes: `ARMY_UNITS`.
- Produces: `ASkirmishWoodlandSwordsman`; `const TCHAR* const ElfFolder = TEXT("Elves")`; an Elf branch in `SkirmishBodyFor`.

- [ ] **Step 1: Rename the eight meshes** in scene 01 to `Woodland_Swordsman_01_Body_LOD0` to `_LOD3` and `Woodland_Swordsman_01_Sword_LOD0` to `_LOD3`. Keep the `LOD0` to `LOD3` collections, which the verifier uses. Run both verifiers from the README. Expected: exit 0, with triangle totals still 9,952, 2,954, 1,368 and 580.
- [ ] **Step 2: Write the failing test** `Characters.Field.ElvesUseTheirModels`, built like `ArmiesUseTheirModels` with the Team `Elves:Warriors`: Group 1's mesh is `SK_Woodland_Swordsman_01` and its animation class is `ABP_Woodland_Swordsman_01_C`. Raise the count in `test_repo_units_json_matches_masters_and_manifests` to 13.
- [ ] **Step 3:** `scripts/ue build && scripts/ue test SkirmishSandbox.Characters.Field.ElvesUseTheirModels`. Expected: FAIL, the mesh is `SK_Warrior`.
- [ ] **Step 4: Export and import.** Add `"Elves": {"Woodland_Swordsman_01": "spine_01"}` to `units.json`, then:

```sh
export ARMY_UNITS=Woodland_Swordsman_01
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P scripts/export_armies.py
scripts/ue py scripts/import_armies.py '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0'
scripts/ue py scripts/create_army_animbps.py -EnablePlugins=AnimBlueprintToolset
unset ARMY_UNITS
scripts/ue py scripts/verify_armies.py
```

Expected: `COMPLETE Woodland_Swordsman_01`, `BUILT`, then `VERIFIED 93 sequences` (86 before, plus 7). `git status` shows no change to another unit.
- [ ] **Step 5: Add the body:** `Dress(ElfFolder, TEXT("Woodland_Swordsman_01"), 90.f, Infantry, 309.f, TEXT("Attack"), TEXT("Attack"))`, returned for Elf Warriors.
- [ ] **Step 6:** Build and run the test from Step 3, then the script tests. Expected: PASS.
- [ ] **Step 7: Look at it.** `scripts/ue shot Saved/elf_swordsman.png -SandboxTeam=Elves:Warriors -SandboxEnemyTeam=Orcs:Warriors -SandboxSeed=1 -SandboxAttack`. Check that he is upright, faces forward, stands on the ground and is coloured. Correct the half height if his feet float or sink.
- [ ] **Step 8:** Run the task check and commit `feat(elves): Woodland Swordsman takes the field`.

---

### Task 3: Distance versions of the two archers

**Files:**
- Modify: `Ranger_02.blend`, `High_Archer.blend`, `SourceArt/Armies/Elves/verify_archers.py`, both `.motion.json` reports, both READMEs, `Archery.md`
- Create: `Previews/<Unit>_Distance.png` for each

**Interfaces:**
- Produces: in scene 01 of each master, collections `LOD0` to `LOD3`, each with `<Unit>_Body_LODn`, `<Unit>_Bow_LODn`, `<Unit>_String_LODn` and `<Unit>_Arrow_LODn`.

Triangles with gear:

| Unit | LOD0 | LOD1 | LOD2 | LOD3 |
| --- | ---: | ---: | ---: | ---: |
| Ranger 02 | 9,114 | 2,000-3,000 | 800-1,400 | 300-600 |
| High Archer | 13,454 | 6,000-7,400 | 2,400-3,000 | 1,200-1,500 |

- [ ] **Step 1: Extend the verifier first.** All present checks run on the LOD0 meshes. For every level also check: the triangle range above, binding, corner `Color`, at most four weights that sum to 1, manifold edges, triangle area, floor clearance on all 485 frames, and that the string still meets both bow limbs. Write the counts per level to the report.
- [ ] **Step 2:** Rename the close meshes to `_LOD0` and run the verifier on both. Expected: FAIL, naming the missing LOD1.
- [ ] **Step 3: Build the Ranger's three levels** from the close mesh, piece by piece, keeping bone weights and colours. Simplify small trim first, then fingers and face. Keep the outline of hood, cloak and bow at LOD3. Leave the arrow a visible shaft at every level. Save, and run the verifier. Expected: exit 0.
- [ ] **Step 4: Build the High Archer's three levels** the same way, keeping crown, cape and the longer bow. Expected: exit 0.
- [ ] **Step 5: Render** all four levels in the full-draw pose (frame 301), side by side and at game sizes. Look for holes, lost parts and colour changes, and fix what you find. Link the image and counts from each README and move the status block to stage 7.
- [ ] **Step 6:** Commit `feat(art): distance versions of the Ranger and High Archer`.

---

### Task 4: Ranger and the bow shot

**Files:**
- Modify: `scripts/export_projectiles.py`, `scripts/import_projectiles.py`, `units.json`, `Characters/SkirmishThrowComponent.h/.cpp`, `Characters/SkirmishCharacter.cpp` (`MulticastStrikes`), `Characters/SkirmishArmyBodies.h/.cpp`
- Create: `SM_ElfArrow.fbx` and `.uasset`, the Ranger's FBX and Content folders
- Test: `Combat/Tests/ThrowTests.cpp`, `Characters/Tests/ArmyBodyTests.cpp`, `scripts/tests/test_export_armies.py`

**Interfaces:**
- Consumes: Task 1 scripts, Task 3 meshes.
- Produces: `ASkirmishElfRanger`; environment variable `ARMY_PROJECTILES`, which works like `ARMY_UNITS`; and:

```cpp
void Equip(const TCHAR* MeshPath, FName Bone, int32 ReleaseFrame, int32 RearmFrame, bool bSpin, FName LaunchBone = TEXT("hand_r"));
// bShotClip: Montage plays the shooting clip, so the held weapon hides from release to rearm even when nothing is sent.
void Begin(const FVector& At, UAnimMontage* Montage, bool bShotClip, float ShotCmPerSecond, const FVector& Eye);
```

- [ ] **Step 1: Export the Ranger** as in Task 2 Step 4, with `ARMY_UNITS=Ranger_02`. Before importing, open the exported Shoot FBX in Blender and compare it with the master: `arrow` is under `spine_02`, and its head is within 0.1 cm of the master's on every frame. Expected after import: `VERIFIED 103 sequences`.
- [ ] **Step 2: Export the arrow.** Take `Ranger_02_Arrow_LOD0` as evaluated on frame 301, where it has its full length; in the rest pose its point is drawn into the quiver. Turn it so the end weighted to `point` faces +X. Origin, UVs and export options follow the other two weapons. Import it with `ARMY_PROJECTILES=SM_ElfArrow`. Expected: the printed bounds are longest along X, and the axe and spear files are unchanged.
- [ ] **Step 3: Write the failing tests** in `ThrowTests.cpp`, for `Elves:Archers` against `Orcs:Archers`, placed as in `EachFigureThrows`. Times are in ticks at 60 a second; Archers strike once a second, so release is near tick 43 and rearm near tick 58.
  - `Combat.Field.ElvesShootArrows`: after `Strikes(*Target, false, 2500.f)`, no projectile by tick 40. By tick 47 there is exactly one per figure, with mesh `SM_ElfArrow`, within 0.1 cm of `hand_l`, not ticking, and `IsBoneHiddenByName("arrow")` is true. By tick 65 the bone shows again.
  - `Combat.Field.ElvesUpClose`: after `Strikes(*Target, true, 0.f)`, there is no projectile in 65 ticks, `arrow` is hidden at tick 50 and shown at tick 65.
  - `Combat.Field.ShotCutShort`: killing the Group at tick 20 gives no projectile in 65 ticks. In a second Group, a close blow at tick 20 of a shot gives no projectile, and `arrow` shows again 65 ticks later.
  - `Combat.Field.ArrowStaysInHand`: at tick 40 the distance from `arrow` to `hand_r` differs by less than 1 cm between a figure in the Idle gait and one in the Guard gait.
  - In `EachFigureThrows`, add that a Berserker's close blow never hides `axe_r`.
  - In `ElvesUseTheirModels`, the Team becomes `Elves:Warriors,Archers,Marksmen,Pathfinders`, and Groups 2 to 4 use `SK_Ranger_02`. The script test's count becomes 14.
- [ ] **Step 4:** `scripts/ue build`. Expected: PASS. Run `scripts/ue test SkirmishSandbox.Combat.Field`. Expected: the new tests FAIL.
- [ ] **Step 5: Implement.** `MulticastStrikes` passes `Blow == ShootAnim` as `bShotClip`. Every `Begin` drops a shot still waiting. The body is `Dress(ElfFolder, TEXT("Ranger_02"), 87.f, Infantry, 300.f, TEXT("Shoot"), TEXT("Shoot"))` with `Equip(TEXT("/Game/Weapons/Projectiles/SM_ElfArrow.SM_ElfArrow"), TEXT("arrow"), 57, 76, false, TEXT("hand_l"))`, returned for Elf Archers.
- [ ] **Step 6:** Build and run `SkirmishSandbox.Combat.Field` and `SkirmishSandbox.Characters`. Expected: PASS.
- [ ] **Step 7: Look at it** with `-SandboxTeam=Elves:Archers -SandboxAttack`: one shot of the draw, one just after release. The string bends, the arrow is on it, and the flying arrow points at the enemy.
- [ ] **Step 8:** Run the task check and commit `feat(elves): Ranger takes the field and shoots from the bow`.

---

### Task 5: High Archer

**Files:**
- Modify: `units.json`, `Characters/SkirmishArmyBodies.h/.cpp`
- Create: his FBX and Content folders
- Test: `Characters/Tests/ArmyBodyTests.cpp`, `Combat/Tests/ThrowTests.cpp`, `scripts/tests/test_export_armies.py`

**Interfaces:**
- Consumes: `Equip` with `LaunchBone`, `SM_ElfArrow`.
- Produces: `ASkirmishHighArcher`.

- [ ] **Step 1: Write the failing tests.** In `ElvesUseTheirModels`, Group 0 uses `SK_High_Archer`. `ElvesShootArrows` also covers the Commander: he strikes every 0.85 s, so there is no projectile by tick 34, one by tick 40, and the bone shows again by tick 56. The script test's count becomes 15.
- [ ] **Step 2:** Build and run both. Expected: FAIL, the mesh is `SK_Warrior`.
- [ ] **Step 3:** Export and import with `ARMY_UNITS=High_Archer`. Expected: `VERIFIED 113 sequences`.
- [ ] **Step 4: Add the body:** `Dress(ElfFolder, TEXT("High_Archer"), 96.f, Infantry, 319.8f, TEXT("Shoot"), TEXT("Shoot"))` with the Ranger's `Equip` line, returned for the Elf Commander.
- [ ] **Step 5: Fix the tests that used Elves as the plain stand-in.** `SwitchPlayTests.cpp:71`, `MatchPlayTests.cpp:80` and `MapMovementTests.cpp:233` rely on its size. Where one fails, take the spacing from the figure's own capsule and keep what the test proves. Do not loosen a tolerance. Correct the comment in `SkirmishTestWorld.h:137`: only Elf Guards, Riders and Brute are stand-ins now.
- [ ] **Step 6:** Run the task check. Expected: PASS. Take a screenshot from behind him and check that the camera clears his crown.
- [ ] **Step 7:** Commit `feat(elves): High Archer leads the army`.

---

### Task 6: Offer Elves

**Files:**
- Modify: `Army/ArmyRules.cpp`, `Sandbox/SandboxCombatLog.cpp`
- Test: `Army/Tests/ArmyTeamTests.cpp`, `UI/Tests/MenuTests.cpp`, `Sandbox/Tests/UnitSandboxTests.cpp`, `Sandbox/Tests/UnitFightTests.cpp`

- [ ] **Step 1: Change the tests to the new behaviour**

```cpp
// OfferedUnits
TestEqual(TEXT("elves"), Offered(ESkirmishArmy::Elves), FString(TEXT("Warriors,Archers,Marksmen,Pathfinders")));
// RandomTeam
TestEqual(TEXT("every offered Army appears"), Seen.Num(), 3);
// NewGame screen
TestTrue(TEXT("Elves can be chosen"), Screen->ElfButton->GetVisibility() != ESlateVisibility::Collapsed);
```

  - Sandbox `Roll`: replace "never elves" with: all three armies are seen over the 200 seeds.
  - Sandbox `Cycle`: my army goes Dwarves, Orcs, Elves, Dwarves. The foe army goes random, Dwarves, Orcs, Elves, random.
  - `UnitFightTests`: a blow by an Elf Warriors foe is logged with the name `Elf Warriors`.
- [ ] **Step 2:** Build and run `SkirmishSandbox.Army`, `.UI` and `.Sandbox`. Expected: the changed tests FAIL.
- [ ] **Step 3: Implement.** For Elves, `bInGame` is true when the Role is Warriors or Archers and the id does not start with `Elite`. The log's prefix is chosen by army: `Dwarf `, `Orc `, `Elf `.
- [ ] **Step 4:** Run the task check. Expected: PASS.
- [ ] **Step 5: Look at** the new-game screen and the Elf team builder, using `-SandboxMenu=`. Three army buttons fit, and the builder has four rows.
- [ ] **Step 6:** Commit `feat(elves): Elves can be chosen, bought and met as an enemy`.

---

### Task 7: Pictures and the startup lineup

The owner added the red emblem and six Elf portraits to `SourceArt/UI/` on 2026-12-29, after the spec was approved: Archers, Brute, Commander, Guards, Pathfinders and Warriors. Marksmen and Riders had not arrived when this plan was written.

**Files:**
- Modify: `UI/SkirmishHudState.cpp`, `scripts/create_skirmish_map.py`, `Content/Maps/SkirmishArena.umap`
- Create: `.uasset` files for the Elf pictures
- Test: `UI/Tests/MenuTests.cpp`, `UI/Tests/BuilderTests.cpp`

- [ ] **Step 1: Look at each Elf picture** against [the HUD asset rules](../../hud-assets.md): size, background, no text, right unit. Report any problem to the owner and do not edit the picture.
- [ ] **Step 2: Change the tests.** Enemy Elves use `T_Emblem_Elves_Red`. In `BuilderTests`, the Elf Commander shows `T_Portrait_Unit_Elves_Commander`, and "emblem instead" moves to Elf Marksmen. If a Marksmen portrait has arrived, expect that portrait and say in the report that the fallback is no longer covered.
- [ ] **Step 3:** Build and run `SkirmishSandbox.UI`. Expected: the changed tests FAIL.
- [ ] **Step 4:** Run `scripts/ue py scripts/create_hud_assets.py`. It also imports the Undead pictures: delete those new `.uasset` files, which belong to other work. Set the emblem name in `EmblemTextureName` and remove its `shortcut:` comment.
- [ ] **Step 5:** Run the tests again. Expected: PASS.
- [ ] **Step 6: Add the Elves to the lineup:** folder `Elves`, title `ELVES`, models `High_Archer`, `Woodland_Swordsman_01`, `Ranger_02`, in a row centred on Y 0 at X -600, 360 cm apart. The two existing groups keep their places. Run `scripts/ue py scripts/create_skirmish_map.py`, reopen the level and check that 15 models and three labels carry the `EditorLineup` tag.
- [ ] **Step 7:** Run the task check. Commit the Elf pictures, their assets, the map and the code as `feat(elves): portraits, red emblem and startup lineup`.

---

### Task 8: Whole check and documents

- [ ] **Step 1:** Build as committed code is built: the `Build.sh` command in `docs/development-workflow.md` with `-DisableAdaptiveUnity`. Expected: success.
- [ ] **Step 2:** `scripts/ue test`, all of it. Expected: `TESTS PASS`. Then `python3 -m unittest discover scripts/tests`. Expected: OK.
- [ ] **Step 3:** `scripts/ue net 240 -SandboxTeam=Elves:Warriors,Archers`. Expected: it passes, so a guest sees Elves too.
- [ ] **Step 4: Update the documents:** those in the spec's section 8, plus `docs/game-design.md` and the "Elves have no entry in the game code" and lineup notes in `Army_Art_Technical.md`. Record in `decisions.md`: the full hurried shot, the shot used up close, and `arrow` under `spine_02` in the export. Mark every unit "awaiting approval" in Unreal.
- [ ] **Step 5:** Commit `docs: playable Elves`.
- [ ] **Step 6: Hand over to the owner.** Start the game with no flags and ask them to play an Elf match, and one against Elves. Point them at:
  - feet against the ground, especially Pathfinders and the Commander, whose legs run at more than 3 times normal speed;
  - the hurried quiver reach, and the arrow leaving the bow;
  - the archers up close;
  - size beside the other armies, and the switch between distance versions.

  The units are finished only when the owner approves them. If the shot looks frantic, starting the clip at the nock (zero-based frame 35) is the agreed fallback.
