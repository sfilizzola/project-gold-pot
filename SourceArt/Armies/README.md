# Army models

**Only the rebuilt [Battle Orc](Orcs_and_Goblins/Battle_Orc/README.md) is approved under the current [art standard](Army_Art_Standard.md).** The owner withdrew all earlier approvals on 2027-01-01. Each other model is rechecked against its new turnaround images, in the [proposed order](Toolkit.md#rollout). Until then it stays in the game as it is.

Open the master in `SourceArt/Armies/<Army>/<Unit>/<Unit>.blend`. Each folder contains review notes and measurements. The four additions share [one verifier](verify_additions.py). Renders and clips live in `Previews/`. The army's `FBX/<Unit>/` folder contains Unreal exports.

For new models and rebuilds, start with the [individual references](../../docs/images/units) and the [stage guide](Army_Art_Standard.md). The [toolkit](Toolkit.md) lists every command. Only the units below have current masters. The [earlier Berserker studies](../Archive/Berserker) use a different workflow.

| Army | Blender file | Review notes | Concept |
|---|---|---|---|
| Dwarves | [Warrior](Dwarves/Warrior/Warrior.blend) | [Warrior](Dwarves/Warrior/README.md) | [PNG](../../docs/images/units/dwarves/warrior.png) |
| Dwarves | [Commander](Dwarves/Commander/Commander.blend) | [Commander](Dwarves/Commander/README.md) | [PNG](../../docs/images/units/dwarves/commander.png) |
| Dwarves | [Berserker](Dwarves/Berserker/Berserker.blend) | [Berserker](Dwarves/Berserker/README.md) | [PNG](../../docs/images/units/dwarves/berserker.png) |
| Dwarves | [Boar Rider](Dwarves/Boar_Rider/Boar_Rider.blend) | [Boar Rider](Dwarves/Boar_Rider/README.md) | [PNG](../../docs/images/units/dwarves/boar-rider.png) |
| Orcs and Goblins | [Battle Orc](Orcs_and_Goblins/Battle_Orc/Battle_Orc.blend) | [Battle Orc](Orcs_and_Goblins/Battle_Orc/README.md) | [PNG](../../docs/images/units/orcs-goblins/battle-orc.png) |
| Orcs and Goblins | [Goblin Spearman](Orcs_and_Goblins/Goblin_Spearman/Goblin_Spearman.blend) | [Goblin Spearman](Orcs_and_Goblins/Goblin_Spearman/README.md) | [PNG](../../docs/images/units/orcs-goblins/goblin-spearman.png) |
| Orcs and Goblins | [Troll](Orcs_and_Goblins/Troll/Troll.blend) | [Troll](Orcs_and_Goblins/Troll/README.md) | [PNG](../../docs/images/units/orcs-goblins/troll.png) |
| Orcs and Goblins | [Worg Commander](Orcs_and_Goblins/Worg_Commander/Worg_Commander.blend) | [Worg Commander](Orcs_and_Goblins/Worg_Commander/README.md) | [PNG](../../docs/images/units/orcs-goblins/worg-commander.png) |

## Elven units

All three Elven masters below are exported, imported into Unreal with four distance levels (`LOD0`–`LOD3`), wired into `SkirmishArmyBodies`, and placed in the startup lineup (`Content/Maps/SkirmishArena.umap`). Owner play approval in Unreal is pending.

| Army | Blender file | Review notes | Concept |
|---|---|---|---|
| Elves | [High Archer](Elves/High_Archer/High_Archer.blend) | [High Archer](Elves/High_Archer/README.md) | [PNG](../../docs/images/units/elves/high-archer.png) |
| Elves | [Woodland Swordsman 01](Elves/Woodland_Swordsman_01/Woodland_Swordsman_01.blend) | [Woodland Swordsman 01](Elves/Woodland_Swordsman_01/README.md) | [PNG](../../docs/images/units/elves/woodland-swordsman.png) |
| Elves | [Ent](Elves/Ent/Ent.blend) | [Ent](Elves/Ent/README.md) (awaiting play approval) | [PNG](../../docs/images/units/elves/ent.png) |
| Elves | [Ranger 02](Elves/Ranger_02/Ranger_02.blend) | [Ranger 02](Elves/Ranger_02/README.md) | [PNG](../../docs/images/units/elves/ranger.png) |

[Ranger 02](Elves/Ranger_02/README.md) and the [High Archer](Elves/High_Archer/README.md) share the [archery review](Elves/Archery.md) and [gait reel](Elves/Previews/Elves_Gait.mp4).

## Undead units

[Skeleton Archer 03](Undead/Skeleton_Archer_03/README.md) is in Unreal, not yet play-tested. The game has no Undead army yet, so it appears only in the editor lineup or by console `summon`.

## Blender review

All fifteen masters (six Dwarves, six Orcs & Goblins, three Elves) are in Unreal and in the editor lineup. The older comparison images cover the original roster. Dwarf Guards use Gate Wardens and their Brute uses the Forge Golem. Orcs & Goblins field Tuskwall Orcs as Guards and Goblin Wolf Riders as Riders. Elves field High Archer as Commander, Woodland Swordsman 01 as Warriors, and Ranger 02 as Archers, Marksmen and Pathfinders (awaiting owner approval in Unreal).

| Army | Blender file | Review notes | Concept |
|---|---|---|---|
| Dwarves | [Gate Warden](Dwarves/Gate_Warden/Gate_Warden.blend) | [Review](Dwarves/Gate_Warden/README.md) | [PNG](../../docs/images/units/dwarves/gate-warden.png) |
| Dwarves | [Forge Golem](Dwarves/Forge_Golem/Forge_Golem.blend) | [Review](Dwarves/Forge_Golem/README.md) | [PNG](../../docs/images/units/dwarves/forge-golem.png) |
| Orcs and Goblins | [Tuskwall Orc](Orcs_and_Goblins/Tuskwall_Orc/Tuskwall_Orc.blend) | [Review](Orcs_and_Goblins/Tuskwall_Orc/README.md) | [PNG](../../docs/images/units/orcs-goblins/tuskwall-orc.png) |
| Orcs and Goblins | [Goblin Wolf Rider](Orcs_and_Goblins/Goblin_Wolf_Rider/Goblin_Wolf_Rider.blend) | [Review](Orcs_and_Goblins/Goblin_Wolf_Rider/README.md) | [PNG](../../docs/images/units/orcs-goblins/goblin-wolf-rider.png) |

Run this from the checkout root with the desired master. The verifier checks closed edges, face area, bone weights and decreasing triangle counts at four detail levels. It checks floor clearance at every frame of the seven LOD0 actions and writes the measurements alongside the master.

    /Applications/Blender.app/Contents/MacOS/Blender -b SourceArt/Armies/Dwarves/Gate_Warden/Gate_Warden.blend --python-exit-code 1 -P SourceArt/Armies/verify_additions.py

[Original Orcs and Goblins lineup](Orcs_and_Goblins/Army_Scale.png)

[Compare Goblin, Battle Orc and Troll heights](Orcs_and_Goblins/Infantry_Scale.png)

## Unreal library

Open Content → Characters → Armies in the Content Browser. Pick the army and unit, then double-click an A_ sequence to preview it. If Unreal asks for a preview mesh, select the SK_ mesh from the same folder. Each unit includes its weapon, one skeleton, one material slot and four authored detail levels. All three mounted units include their mount and rider in the same asset. The shared M_ArmyVertex material reads linear vertex RGB and uses alpha for metallic. Unreal generates a default UV set because these assets use solid colors.

The unit reviews below the army folders describe Blender work at the time of approval. The masters here supersede their earlier staging locations. The older playable Berserker in Content/Characters/Dwarves remains on its original skeleton and animation blueprint. Use the Armies folders for new work.

## Rebuilding the library

Run from the checkout root with Blender 5.3 and Unreal Editor 5.9 installed. Close the Unreal project first. The import replaces generated assets in the Armies folder. Check for local edits there before running it.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P scripts/export_armies.py
scripts/ue py scripts/import_armies.py '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0'
scripts/ue py scripts/create_army_animbps.py -EnablePlugins=AnimBlueprintToolset
scripts/ue py scripts/create_skirmish_map.py
scripts/ue py scripts/verify_armies.py
```

The exporter works in memory and reads `SourceArt/Armies/units.json`, which `scripts/create_army_animbps.py` also uses; unlisted drafts are skipped. It combines the meshes for each detail level, parents rider bones under the seat with a rider_ prefix, and bakes the evaluated transforms at 30 fps. FBX files and manifests live under each army's FBX folder. The import uses Unreal's FBX factory for this command only. The next two commands rebuild the animation blueprints and replace the tagged startup lineup. The final command reloads the assets and checks skeletons, detail levels, vertex colors, material slots, clip lengths and pose changes.

The characters face +Y in Unreal. Start with −90 degrees of mesh yaw for a +X actor and check alignment in game. The spear flight is part of the Goblin preview. Before enabling combat, coordinate held-weapon visibility with projectile spawning so the spear appears only once. The gameplay classes in SkirmishArmyBodies select the model, capsule and clips. Check visual LOD transitions and formation performance in play.

## Thrown weapons

Content → Weapons → Projectiles contains three standalone static meshes. The 61 cm Berserker axe has its edge toward +X and handle down for rotation around Y. The 137 cm Goblin spear points along +X. The 71 cm Elven arrow (`SM_ElfArrow`, exported from `Ranger_02_Arrow_LOD0` at full draw on frame 301) points along +X toward the arrowhead. All three use a volume centroid as the pivot, M_ArmyVertex and no automatic collision generation.

To regenerate just these assets, close the project and run from the checkout root. The exporter reads the LOD0 geometry and writes SourceArt/Weapons/Projectiles without saving any master. Set `ARMY_PROJECTILES=<name>` (for example `ARMY_PROJECTILES=SM_ElfArrow`) to export or import only named meshes.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P scripts/export_projectiles.py
scripts/ue py scripts/import_projectiles.py '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0'
```
