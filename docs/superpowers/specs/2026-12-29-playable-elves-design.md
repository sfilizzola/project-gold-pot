# Playable Elves design

Status: approved by the owner on 2026-12-29. Nothing here is built. Plan: [playable Elves](../plans/2026-12-29-playable-elves.md).

## Goal

Elves can be chosen in the menu, bought in the team builder and fielded by the computer, using the three Elven models that are rigged and animated in Blender.

| Model | Role | Unit types that use it |
| --- | --- | --- |
| `High_Archer` | Commander | Elf Commander |
| `Woodland_Swordsman_01` | Warriors | Warriors |
| `Ranger_02` | Archers | Archers, Marksmen, Pathfinders |

Guards, Riders, Brute and every Elite type stay hidden for Elves. This follows the [first version roster](../../decisions.md#first-version-roster-2026-12-27): only units with a model are offered. Stats, prices and special rules do not change.

## Owner decisions, 2026-12-29

- All three models and all their animations are approved. The unit READMEs still record only part of this and are updated in step 1.
- The archers have no close attack. They reuse the bow shot in close combat, without launching an arrow. Real close attacks come later.
- The shot plays in full, including the reach to the quiver, hurried to fit the time between blows.
- Close attacks for the archers are left out.
- The red emblem and portraits were left out at first. The owner added the emblem and six portraits to `SourceArt/UI/` later that day, so the plan imports them.

## 1. Finish the art files

Findings from opening the masters in Blender 5.3 on 2026-12-29:

| Master | Meshes now | Needed by the exporter |
| --- | --- | --- |
| `Ranger_02`, `High_Archer` | Body, Bow, String and Arrow, close version only | Four levels, with mesh names ending `_LOD0` to `_LOD3` |
| `Woodland_Swordsman_01` | Body and Sword at four levels, named `LOD1_Body` and so on; the close level has no suffix | The same meshes, renamed so the level comes last |

- **Swordsman:** rename the eight meshes. The shapes do not change.
- **Archers:** at each level, separate body, bow, string and arrow meshes, as now. The exporter already joins a level's meshes into one, so it only needs to accept more than two. The approved close meshes are renamed, not rebuilt.
- **Ranger triangles:** 2,000-3,000, 800-1,400 and 300-600 for the three simpler levels.
- **High Archer triangles:** about 6,700, 2,700 and 1,350, which is 50%, 20% and 10% of his own 13,454. The Commander budget starts higher than his close model, so its simpler levels do not fit him.
- The bow outline, crown, hood and cloak must stay readable at the far level.
- Update the verifiers for the new names and run them at every level. Save the triangle counts and a same-pose comparison in each unit's README.
- The archers' extra Draw, Aim and Release actions stay in the masters and are exported. The game does not use them.

## 2. Export and import

- Add the three units to `SourceArt/Armies/units.json`, each with `spine_01`.
- Let the export, import and blueprint scripts take unit names, so only the new units are processed and the 12 existing ones are not rewritten. Without names they process everything, as now.
- **Arrow bone:** in the masters, `arrow` hangs from `root`. The game plays attacks only from `spine_01` upward, over the legs' own animation, so the arrow would stay in the quiver during a shot. The exporter places `arrow` under `spine_02` in the exported skeleton. It already copies each bone's position in space, so the approved motion does not change and the masters are not rebaked.
- Export one arrow, `SM_ElfArrow`, from the Ranger's full-length arrow. It points along +X like the spear and is shared by both archers.
- Run `scripts/verify_armies.py` on the full library afterwards.
- Add Elves to the startup lineup in `scripts/create_skirmish_map.py` as a third group, in a row of its own so the two existing groups do not move.

The Unreal project must be closed during the import.

## 3. Game code

| Change | Where |
| --- | --- |
| Three bodies and their roles | `Characters/SkirmishArmyBodies` |
| A shot can leave from a chosen bone; both archers use the bow hand, `hand_l`. The axe and spear keep `hand_r`. | `Characters/SkirmishThrowComponent` |
| The arrow is hidden from release to rearm whenever the shot clip plays, in close combat too. Otherwise the baked preview flight would show. | `Characters/SkirmishThrowComponent` |
| Offer Elf Warriors, Archers, Marksmen and Pathfinders | `Army/ArmyRules` |
| Name Elf enemies "Elf" in the combat log, which now calls every army but Dwarves "Orc" | `Sandbox/SandboxCombatLog` |

Values for the bodies. Half heights are starting values, checked in the game against the other armies:

| Body | Half height | Radius | Run clip speed | Close clip | Shot clip |
| --- | --- | --- | --- | --- | --- |
| Woodland Swordsman | 90 cm | 42 cm | 309 cm/s | Attack | Attack |
| Ranger | 87 cm | 42 cm | 300 cm/s | Shoot | Shoot |
| High Archer | 96 cm | 42 cm | 319.8 cm/s | Shoot | Shoot |

Shot timing, in the zero-based frames the code uses: release 57, rearm 76. These are Blender frames 58 and 77. The clip is 79 frames, or 2.63 s.

Nothing else needs new code. The menu button, team builder, random enemy and sandbox all read the list of offered units.

### What does not change

- Damage and the time between blows come from the rules, not from the animation.
- The arrow is only for show, like the axe and spear.
- Two-player matches already send the Army and Unit type, so a guest sees the same models.

## 4. Order of work

1. Record the approvals.
2. Swordsman through the whole path: rename, export, import, body, and a look in the sandbox through launch flags.
3. Ranger, with the arrow and the changes to the shot.
4. High Archer.
5. Offer Elves in the menu, update the tests, and add the lineup.
6. The owner plays with the units and approves them.

The [balance rules](../plans/2026-12-29-balance-rules.md) are being built now and also change `Army/ArmyRules` and the tests. Check the working tree before each step, and leave step 5 until that work is committed.

## 5. Testing

Automated:

- each Elf role with a model uses it, and the clips and mesh load;
- exactly Warriors, Archers, Marksmen and Pathfinders are offered;
- a shot launches one arrow, from the bow hand;
- a close blow launches none, and neither does a shot interrupted by death;
- the arrow is hidden between release and rearm in both cases;
- the axe and spear behave as before;
- the exporter handles named units and places `arrow` under `spine_02`.

Tests that now assume Elves are hidden or have no models are updated: the offered list, the menu button, the sandbox army choices, and any that rely on an Elf stand-in body.

By hand, by the owner:

- walk and run against the feet, at each unit's real speed;
- the quiver reach, the arrow leaving the bow, and the return to idle;
- close combat with the Ranger and the High Archer;
- size beside Dwarves and Orcs, and the switch between distance versions;
- a full match with Elves on either side.

## 6. Risks

- **Hurried shot.** At one blow a second the shot plays at about 2.6 times its natural speed. The Elf Commander is planned at 0.85 s, which makes it 3.1 times. If it looks frantic, starting the clip at the nock is a small change that brings it to about 1.5 times.
- **Fast legs.** The balance rules raise Speed 3 to 6 m/s and Speed 4 to 10 m/s. The clips run at about 3 m/s, so legs play at about 2 times for Warriors and Archers, and more than 3 times for Pathfinders and the Commander.
- **Arrow against the hand.** The upper body plays over another leg pose in the game, so check that the arrow stays in the fingers and on the string while guarding and moving.
- **No front line.** Elves have no Guards, Riders or Brute until those models exist.

## 7. Remaining art

What Elves still need, beyond the three models above. "Drawing" means an approved turnaround sheet exists.

### Needed for this work

| Art | For | Have now | Still to make |
| --- | --- | --- | --- |
| Ranger distance versions | Archers | Close version | Three simpler versions |
| High Archer distance versions | Commander | Close version | Three simpler versions |
| `SM_ElfArrow` | Both archers | Arrow in the Ranger master | Export as its own model |

### Needed to complete the army

| Art | Role | Have now | Still to make |
| --- | --- | --- | --- |
| Oak Sentinel | Guards | [4 drawings](../../images/units/elves/turnarounds/oak-sentinels.md) | Model, rig, animations, distance versions |
| Stag Rider | Riders | [2 drawings](../../images/units/elves/turnarounds/stag-riders.md) | Rider and stag models, two rigs, animations, distance versions |
| Ent | Brute | [1 drawing](../../images/units/elves/turnarounds/ent.md) | Model, rig, animations, distance versions |
| Close attack, High Archer | Commander | Reuses the shot | One animation |
| Close attack, Ranger | Archers | Reuses the shot | One animation |

One drawing per role is enough, because the game shows one model per role.

### Menu and HUD pictures

All optional: until a portrait exists, the HUD shows the Elf concept crops and the builder shows the Elf emblem. Portraits are 512x512 and follow the [portrait style](../../hud-assets.md#unit-portraits-optional-16). They are picked up by name.

| File | Shows | Reference |
| --- | --- | --- |
| `T_Portrait_Unit_Elves_Commander.png` | High Archer | [Drawing](../../images/units/elves/high-archer.png) |
| `T_Portrait_Unit_Elves_Warriors.png` | Woodland Swordsman | [Drawing](../../images/units/elves/woodland-swordsman.png) |
| `T_Portrait_Unit_Elves_Archers.png` | Ranger | [Drawing](../../images/units/elves/ranger.png) |
| `T_Portrait_Unit_Elves_Marksmen.png` | Not designed yet | None |
| `T_Portrait_Unit_Elves_Pathfinders.png` | Not designed yet | None |
| `T_Portrait_Unit_Elves_Guards.png` | Oak Sentinel, once playable | [Drawing](../../images/units/elves/oak-sentinel.png) |
| `T_Portrait_Unit_Elves_Riders.png` | Stag Rider, once playable | [Drawing](../../images/units/elves/stag-rider.png) |
| `T_Portrait_Unit_Elves_Brute.png` | Ent, once playable | [Drawing](../../images/units/elves/ent.png) |
| `T_Emblem_Elves_Red.png`, 128x128 | The Elf emblem on a red pennant, for enemy Elves. Needs a one-line code change. | `SourceArt/UI/Vector/T_Emblem_Elves.svg` |

### Optional variety

The game shows one model per role today, so these also need code before they can appear.

| Art | Have now |
| --- | --- |
| Woodland Swordsman 02 and 03 | Drawings |
| Ranger 01 and 03 | Drawings |
| Separate Marksmen and Pathfinder models | Nothing; the other armies share one model too |

## 8. Documents to update when built

The three unit READMEs, `SourceArt/Armies/README.md`, `SourceArt/Armies/Elves/Archery.md`, `Army_Art_Technical.md`, `docs/current-state.md`, `docs/decisions.md`, `docs/architecture.md`, `docs/roadmap.md` and `docs/hud-assets.md`.
