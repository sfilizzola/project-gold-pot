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

Each roster shows six full Groups using the [draft match rules](game-rules.md). Count each Rider and mount as one figure.

| Commander | Warriors | Archers (including Berserkers) | Guards | Riders | Brute |
| --- | --- | --- | --- | --- | --- |
| 1 | 3 | 3 | 4 | 2 | 1 |

The original formation studies use earlier counts. The [first four additions](images/roster-additions.png) are now part of the Dwarf and Orcs & Goblins concepts. The additions for the other three armies are proposals.

The tables link to individual references where available. For a new design, use the named figure on the single-figure sheet with its Tripo prompt. These are art references only. See [current state](current-state.md) for playable units and imported meshes.

Within a Group, keep the same weapon type, shield outline and faction colors. Vary faces, hair, headgear, posture and mount markings so each member is recognizable. These differences are cosmetic. The panels show the full complement for comparison. In play, pairs, triangles and squares follow the [formation rules](game-design.md). Keep mount and rider together in mounted references.

### Dwarves

Blue enamel links the Warrior’s shoulder plates to the Berserker’s tattoos. The Gate Wardens form a straight gold-edged shield wall. The Forge Golem echoes the Commander’s beard in carved stone.

![Dwarves — Commander, Warrior, Berserker, Gate Warden, Boar Rider, Forge Golem](images/dwarves-roster.png)

[Single-figure sheet](images/dwarves-individuals.png) · [Original formation study](images/dwarves.png)

| Role | Unit | Reference | Tripo prompt |
| --- | --- | --- | --- |
| Commander | Commander | [PNG](images/dwarf-commander.png) | [Text](dwarf-commander-tripo.txt) |
| Warriors | Warrior | [PNG](tripo/dwarves/warrior.png) | [Text](tripo/dwarves/warrior.txt) |
| Archers | Berserker | [PNG](tripo/dwarves/berserker.png) | [Text](tripo/dwarves/berserker.txt) |
| Guards | Gate Warden | [Sheet](images/dwarves-individuals.png) | [Text](tripo/dwarves/gate-warden.txt) |
| Riders | Boar Rider | [PNG](tripo/dwarves/boar-rider.png) | [Text](tripo/dwarves/boar-rider.txt) |
| Brute | Forge Golem | [Sheet](images/dwarves-individuals.png) | [Text](tripo/dwarves/forge-golem.txt) |

### Orcs & Goblins

The Goblin Spearman fills the Archer role with thrown spears. A red chevron between ivory tusks repeats across the Guards’ shields. Red headgear and tawny wolves leave the high plume and dark worg distinctive at a distance.

![Orcs & Goblins — Worg Commander, Battle Orc, Goblin Spearman, Tuskwall Orc, Goblin Wolf Rider, Troll](images/orcs-goblins-roster.png)

[Single-figure sheet](images/orcs-goblins-individuals.png) · [Original formation study](images/orcs-goblins.png)

| Role | Unit | Reference | Tripo prompt |
| --- | --- | --- | --- |
| Commander | Worg Commander | [PNG](tripo/orcs-goblins/worg-commander.png) | [Text](tripo/orcs-goblins/worg-commander.txt) |
| Warriors | Battle Orc | [PNG](tripo/orcs-goblins/battle-orc.png) | [Text](tripo/orcs-goblins/battle-orc.txt) |
| Archers | Goblin Spearman | [PNG](tripo/orcs-goblins/goblin-spearman.png) | [Text](tripo/orcs-goblins/goblin-spearman.txt) |
| Guards | Tuskwall Orc | [Sheet](images/orcs-goblins-individuals.png) | [Text](tripo/orcs-goblins/tuskwall-orc.txt) |
| Riders | Goblin Wolf Rider | [Sheet](images/orcs-goblins-individuals.png) | [Text](tripo/orcs-goblins/goblin-wolf-rider.txt) |
| Brute | Troll | [PNG](tripo/orcs-goblins/troll.png) | [Text](tripo/orcs-goblins/troll.txt) |

### Elves

The Oak Sentinel carries the leaf shape from the Swordsman’s shoulder plates down to the ground. A branching rack of antlers echoes the Ent’s canopy above the Riders. Reserve ivory armor and the gilded bow for the High Archer. Vary hair and hood placement as in the original formation study. Check the Commander’s bowstring and arrow for unwanted connections to the cape after generation.

![Elves — High Archer, Woodland Swordsman, Ranger, Oak Sentinel, Stag Rider, Ent](images/elves-roster.png)

[Single-figure sheet](images/elves-individuals.png) · [Original formation study](images/elves.png)

| Role | Unit | Reference | Tripo prompt |
| --- | --- | --- | --- |
| Commander | High Archer | [PNG](tripo/elves/commander.png) | [Text](tripo/elves/commander.txt) |
| Warriors | Woodland Swordsman | [PNG](tripo/elves/woodland-swordsman.png) | [Text](tripo/elves/woodland-swordsman.txt) |
| Archers | Ranger | [PNG](tripo/elves/ranger.png) | [Text](tripo/elves/ranger.txt) |
| Guards | Oak Sentinel | [Sheet](images/elves-individuals.png) | [Text](tripo/elves/oak-sentinel.txt) |
| Riders | Stag Rider | [Sheet](images/elves-individuals.png) | [Text](tripo/elves/stag-rider.txt) |
| Brute | Ent | [PNG](tripo/elves/ent.png) | [Text](tripo/elves/ent.txt) |

### Humans

The Sun Guard’s tall rectangular shield and pike distinguish it from the Swordsman’s tapered shield and blade. The riderless Siege Bear carries the same gold sun as the Knight on a much lower, wider frame.

![Humans — Paladin, Swordsman, Crossbowman, Sun Guard, Mounted Knight, Siege Bear](images/humans-roster.png)

[Single-figure sheet](images/humans-individuals.png) · [Original formation study](images/humans.png)

| Role | Unit | Reference | Tripo prompt |
| --- | --- | --- | --- |
| Commander | Paladin | [PNG](tripo/humans/paladin.png) | [Text](tripo/humans/paladin.txt) |
| Warriors | Swordsman | [PNG](tripo/humans/swordsman.png) | [Text](tripo/humans/swordsman.txt) |
| Archers | Crossbowman | [PNG](tripo/humans/crossbowman.png) | [Text](tripo/humans/crossbowman.txt) |
| Guards | Sun Guard | [Sheet](images/humans-individuals.png) | [Text](tripo/humans/sun-guard.txt) |
| Riders | Mounted Knight | [PNG](tripo/humans/knight.png) | [Text](tripo/humans/knight.txt) |
| Brute | Siege Bear | [Sheet](images/humans-individuals.png) | [Text](tripo/humans/siege-bear.txt) |

### Undead

Mint eyes and dark teal cloth connect the ranks. The Crypt Guards stand upright behind coffin-shaped shields beside the crouching Ghouls. The Dread Rider’s exposed horse ribs carry the bone motif through the cavalry. After generation, check the arrow against the Archer’s thigh and the staff against the robe hem for fused geometry.

![Undead — Necromancer, Ghoul, Skeleton Archer, Crypt Guard, Dread Rider, Flesh Golem](images/undead-roster.png)

[Single-figure sheet](images/undead-individuals.png) · [Original formation study](images/undead.png)

| Role | Unit | Reference | Tripo prompt |
| --- | --- | --- | --- |
| Commander | Necromancer | [PNG](tripo/undead/necromancer.png) | [Text](tripo/undead/necromancer.txt) |
| Warriors | Ghoul | [PNG](tripo/undead/ghoul.png) | [Text](tripo/undead/ghoul.txt) |
| Archers | Skeleton Archer | [PNG](tripo/undead/skeleton-archer.png) | [Text](tripo/undead/skeleton-archer.txt) |
| Guards | Crypt Guard | [Sheet](images/undead-individuals.png) | [Text](tripo/undead/crypt-guard.txt) |
| Riders | Dread Rider | [Sheet](images/undead-individuals.png) | [Text](tripo/undead/dread-rider.txt) |
| Brute | Flesh Golem | [PNG](tripo/undead/flesh-golem.png) | [Text](tripo/undead/flesh-golem.txt) |
