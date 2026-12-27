# Art direction

The target is a sunlit, low-poly fantasy skirmish seen over the controlled character’s shoulder. The player should be able to pick out a friendly formation, the opposing line and the route between them at a glance.

![An axe-bearing commander looks past blue-marked squads toward red banners at a ruined gate. A portrait roster runs down the left edge.](images/skirmish-concept.png)

[Open the original concept at full size](images/skirmish-concept.png)

[Ruined gate map handoff](maps/gate/README.md) translates this view into a proposed environment for the sandbox.

Use the [UI style guide](menu-style.md) for menus, forms and popups.

## Army character library

[Army masters, previews and Unreal workflow](../SourceArt/Armies/README.md) covers the four Dwarves and four Orcs and Goblins units. Open Content → Characters → Armies to review their meshes and animation clips. The Berserker examples below describe the earlier gameplay prototype.

## What to carry into the game

- **Camera** — Frame the controlled character low on the left. Keep the center clear for aiming and issuing orders, with enough ground visible to judge spacing between groups.
- **Units** — Use chunky proportions, broad planes and oversized equipment. A shield, axe or bow should identify a role even when the figure is too small to see facial details.
- **Battlefield** — A warm dirt path leads the eye toward the gate. Cluster rocks and evergreens along the edges, and fade distant mountains into cool blue tones to separate them from the fighting.
- **Team markers** — Pair blue and red banners with distinct emblems so color alone never carries team identity. Use ground rings to show which figures belong together.
- **HUD** — Use dark panels, narrow bronze borders and light lettering. Keep numbered portraits on the left and match information at the top. Check that the roster still fits with all eight command slots filled.

The image guides presentation. The factions, shrine objective, abilities, minimap and example values are illustrative. [Game design](game-design.md) defines the rules and controls.

## Blender studies

The [Dwarven Berserker](../SourceArt/Dwarves/Berserker.blend) follows the [original pose](tripo/dwarves/berserker.png). Open the file in Blender and press F12 for the [studio view](../SourceArt/Dwarves/Berserker.png). The throwing axe has its own collection. The body uses overlapping pieces and the tattoos sit on the shoulders as separate mesh strips. This is a static study for reviewing proportions and silhouette.

### Rigged Berserker

Open [Berserker_Rig.blend](../SourceArt/Dwarves/Berserker_Rig.blend) and press Space to preview melee. Select Armature and switch the Dope Sheet to Action Editor to pick another action. Set the playback end to 25 for Move or Axe, 33 for Throw and 61 for Guard.

In Unreal, open `Content/Characters/Dwarves/Berserker` and double-click a sequence below. Choose `SK_Berserker` as preview mesh if prompted. The character is 149 cm tall and faces +Y. Use a yaw of −90° for an actor facing +X. The custom skeleton is separate from Stickman.

| Sequence | Playback at 30 fps |
| --- | --- |
| A_Berserker_Move | In-place walk loop, 0.8 s per stride. Match to about 75 cm/s at normal speed. |
| A_Berserker_Axe | Overhead melee chop, 0.8 s. The edge leads toward the target around frame 10. |
| A_Berserker_Throw | Overarm throw, 32 frames. Use the grip at frame 15 for projectile release. The skinned axe shrinks out of sight on frames 16–29 and returns on frame 30. |
| A_Berserker_Guard | Two-second breathing loop with knees bent and axe held across the body. |

Frame numbers above start at zero in Unreal. Dwarf Small Groups use `ABP_Berserker` with the ready pose at the start of Axe, Move for locomotion, Guard for defense and upper-body attack montages. The Unreal Axe sequence has a Strike notify at frame 10. The default Small stats enable ranged attacks only. The face and fingers are fixed. The axe follows `hand_r` through `axe_r`. The game still fires the sandbox projectile when the attack begins. It does not simulate the hatchet in flight.

Export the [mesh FBX](../SourceArt/Dwarves/SK_Berserker.fbx) in the bind pose with the armature, centimetres, face smoothing and no leaf bones. Export each action separately with just the armature and its active action baked at 30 fps. Import normals and replace vertex colors on the mesh. The single material uses vertex RGB for base color and alpha for metallic. The UVs overlap and are unsuitable for unique texture baking.

## Faction concepts

These first sketches explore different group sizes for each faction. The prototype still uses four characters per Small Group and three per Medium Group. The battle orcs use that medium default provisionally.

### Dwarves

Use one infantry model per type and repeat it for the group. The mounted reference includes both rider and boar.

| Unit | Reference | Tripo prompt |
| --- | --- | --- |
| Small · Berserker | [PNG](tripo/dwarves/berserker.png) | [Text](tripo/dwarves/berserker.txt) |
| Medium · Warrior | [PNG](tripo/dwarves/warrior.png) | [Text](tripo/dwarves/warrior.txt) |
| Large · Boar rider | [PNG](tripo/dwarves/boar-rider.png) | [Text](tripo/dwarves/boar-rider.txt) |
| Commander | [PNG](images/dwarf-commander.png) | [Text](dwarf-commander-tripo.txt) |

Blue enamel, gold trim and angular axe blades tie the roster together. The berserkers carry the same blue on their bare shoulders as the warriors wear on their armor.

![Three shirtless berserkers with throwing axes, four armored warriors with waraxes, a hammer-wielding war boar rider and a commander with belt handaxes and a double-bladed greataxe.](images/dwarves.png)

### Orcs & Goblins

Red cloth and dark iron run through the ranks. The troll’s long arms and heavy club give it a hunched silhouette distinct from the commander’s low, charging worg.

![Six goblins with short spears, three battle orcs with axes, a troll with a wooden club and an orc commander riding a worg with a battlehammer raised.](images/orcs-goblins.png)

Reuse the hooded spearman for the six goblins and the axe fighter for the three battle orcs. The commander reference includes the worg.

| Unit | Reference | Tripo prompt |
| --- | --- | --- |
| Small · Goblin spearman | [PNG](tripo/orcs-goblins/goblin-spearman.png) | [Text](tripo/orcs-goblins/goblin-spearman.txt) |
| Medium · Battle orc | [PNG](tripo/orcs-goblins/battle-orc.png) | [Text](tripo/orcs-goblins/battle-orc.txt) |
| Large · Troll | [PNG](tripo/orcs-goblins/troll.png) | [Text](tripo/orcs-goblins/troll.txt) |
| Commander · Worg rider | [PNG](tripo/orcs-goblins/worg-commander.png) | [Text](tripo/orcs-goblins/worg-commander.txt) |

### Proposed additions for Dwarves and Orcs & Goblins

![Gate Warden, Tuskwall Orc, Forge Golem and Goblin Wolf Rider](images/roster-additions.png)

These are concept proposals only. Figure counts follow the [draft match rules](game-rules.md).

| Role | Unit | Visual cue in a Group |
| --- | --- | --- |
| Dwarf Guards | Gate Warden | Four flat blue shields form a continuous gold-edged line. Spear points show above the rim when braced against Riders. |
| Orc Guards | Tuskwall Orc | Four timber shields repeat a red chevron between ivory tusks. Hooked polearms give the line a jagged edge. |
| Dwarf Brute | Forge Golem | One carved granite ancestor breaks the line with two massive fists. A stepped beard and blue enamel shoulders identify it from either side. |
| Goblin Riders | Goblin Wolf Rider | Two red hoods crouch low over tawny wolves. Light tack and curved blades keep the Commander’s dark worg, high plume and hammer distinctive. |

### Elves

The rangers wear muted green cloaks and carry plain wooden bows. Overlapping leaf plates broaden the swordsmen’s shoulders and echo the Ent’s canopy. Ivory armor and a gilded bow distinguish the High Archer from the rangers.

![Five rangers, four woodland swordsmen, an oak Ent and the High Archer commander.](images/elves.png)

Use one model per infantry type for the concept formations. Vary hair and hood placement as shown on the sheet. Check the commander’s bowstring and arrow for unwanted connections to the cape after generation.

| Unit | Reference | Tripo prompt |
| --- | --- | --- |
| Small · Ranger | [PNG](tripo/elves/ranger.png) | [Text](tripo/elves/ranger.txt) |
| Medium · Woodland swordsman | [PNG](tripo/elves/woodland-swordsman.png) | [Text](tripo/elves/woodland-swordsman.txt) |
| Large · Ent | [PNG](tripo/elves/ent.png) | [Text](tripo/elves/ent.txt) |
| Commander · High Archer | [PNG](tripo/elves/commander.png) | [Text](tripo/elves/commander.txt) |

### Humans

A gold sun on violet cloth connects the crossbowman’s clasp, the swordsman’s shield and the warhorse’s caparison. The knight carries an upright lance. The bareheaded paladin grips a long warhammer with both hands.

![Four crossbowmen, three swordsmen with shields, a knight on a warhorse and a paladin commander.](images/humans.png)

Use one model per infantry type for the groups of four and three. The mounted reference includes both knight and horse.

| Unit | Reference | Tripo prompt |
| --- | --- | --- |
| Small · Crossbowman | [PNG](tripo/humans/crossbowman.png) | [Text](tripo/humans/crossbowman.txt) |
| Medium · Swordsman | [PNG](tripo/humans/swordsman.png) | [Text](tripo/humans/swordsman.txt) |
| Large · Mounted knight | [PNG](tripo/humans/knight.png) | [Text](tripo/humans/knight.txt) |
| Commander · Paladin | [PNG](tripo/humans/paladin.png) | [Text](tripo/humans/paladin.txt) |

### Undead

Dark teal cloth and mint-green eyes tie the army together. The ghouls’ curved claws and low stance contrast with the golem’s heavy fists and broad shoulders. The necromancer’s crown and crystal-tipped staff rise above the infantry.

![Four skeleton archers, three razor-clawed ghouls, a stitched flesh golem and a crowned necromancer.](images/undead.png)

Reuse one model per infantry type for the groups of four and three. After generation, check the arrow against the archer’s thigh and the staff against the robe hem for fused geometry.

| Unit | Reference | Tripo prompt |
| --- | --- | --- |
| Small · Skeleton archer | [PNG](tripo/undead/skeleton-archer.png) | [Text](tripo/undead/skeleton-archer.txt) |
| Medium · Ghoul | [PNG](tripo/undead/ghoul.png) | [Text](tripo/undead/ghoul.txt) |
| Large · Flesh golem | [PNG](tripo/undead/flesh-golem.png) | [Text](tripo/undead/flesh-golem.txt) |
| Commander · Necromancer | [PNG](tripo/undead/necromancer.png) | [Text](tripo/undead/necromancer.txt) |
