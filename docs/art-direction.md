# Art direction

The target is a sunlit, low-poly fantasy skirmish seen over the controlled character’s shoulder. The player should be able to pick out a friendly formation, the opposing line and the route between them at a glance.

![An axe-bearing commander looks past blue-marked squads toward red banners at a ruined gate. A portrait roster runs down the left edge.](images/skirmish-concept.png)

[Open the original concept at full size](images/skirmish-concept.png)

[Ruined gate map handoff](maps/gate/README.md) translates this view into a proposed environment for the sandbox.

Use the [UI style guide](menu-style.md) for menus, forms and popups.

## Army character library

[Army masters, previews and Unreal workflow](../SourceArt/Armies/README.md) covers the Blender masters of each army. All fifteen are available in Unreal. Open Content → Characters → Armies to review their meshes and animation clips. The Berserker examples below describe the earlier gameplay prototype.

## What to carry into the game

- **Camera** — Frame the controlled character low on the left. Keep the center clear for aiming and issuing orders, with enough ground visible to judge spacing between groups.
- **Units** — Use chunky proportions, broad planes and oversized equipment. A shield, axe or bow should identify a role even when the figure is too small to see facial details.
- **Battlefield** — A warm dirt path leads the eye toward the gate. Cluster rocks and evergreens along the edges, and fade distant mountains into cool blue tones to separate them from the fighting.
- **Team markers** — Pair blue and red banners with distinct emblems so color alone never carries team identity. Use ground rings to show which figures belong together.
- **HUD** — Use dark panels, narrow bronze borders and light lettering. Keep numbered portraits on the left and match information at the top. Check that the roster still fits with all eight command slots filled.

The image guides presentation. The factions, shrine objective, abilities, minimap and example values are illustrative. [Game design](game-design.md) defines the rules and controls.

## Archived Berserker studies

The [Dwarven Berserker](../SourceArt/Archive/Berserker/Berserker.blend) follows the [original pose](images/units/dwarves/berserker.png). Open the file in Blender and press F12 for the [studio view](../SourceArt/Archive/Berserker/Berserker.png). The throwing axe has its own collection. The body uses overlapping pieces and the tattoos sit on the shoulders as separate mesh strips. This is a static study for reviewing proportions and silhouette.

### Rigged Berserker

Open [Berserker_Rig.blend](../SourceArt/Archive/Berserker/Berserker_Rig.blend) and press Space to preview melee. Select Armature and switch the Dope Sheet to Action Editor to pick another action. Set the playback end to 25 for Move or Axe, 33 for Throw and 61 for Guard.

In Unreal, open `Content/Characters/Dwarves/Berserker` and double-click a sequence below. Choose `SK_Berserker` as preview mesh if prompted. The character is 149 cm tall and faces +Y. Use a yaw of −90° for an actor facing +X. It has its own custom skeleton.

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

The original formation studies use earlier counts. The [first four additions](images/archive/roster-additions.png) are now part of the Dwarf and Orcs & Goblins concepts. The additions for the other three armies are proposals.

Open [units](images/units) for six full-body Blender references per faction, [rosters](images/rosters) for squad variations and [archive](images/archive) for earlier studies. The images are framed individually and do not establish relative scale. Edit the [local Blender masters](../SourceArt/Armies/README.md) and follow the [army art standard](../SourceArt/Armies/Army_Art_Standard.md) for new units and rebuilds. See [current state](current-state.md) for playable units and imported meshes.

Within a Group, keep the same weapon type, shield outline and faction colors. Vary faces, hair, headgear, posture and mount markings so each member is recognizable. These differences are cosmetic. The panels show the full complement for comparison. In play, pairs, triangles and squares follow the [formation rules](game-design.md). Keep mount and rider together in mounted references.

Use the [combined lineup](images/scale/all-armies.png) to compare all units from shortest to tallest or open the [individual army sheets](images/scale/README.md). Follow the [update procedure](../SourceArt/Armies/Army_Art_Standard.md#army-height-sheets) whenever a squad joins an army.

### Dwarves

The [approved turnaround gallery](images/units/dwarves/turnarounds/README.md) covers all 14 roster members in front, profile and rear views.

Blue enamel links the Warrior’s shoulder plates to the Berserker’s tattoos. Dwarves never carry spears. The [Gate Warden](../SourceArt/Armies/Dwarves/Gate_Warden/README.md) carries a double-headed axe and a tall gold-edged shield. The spear in the earlier drawings is obsolete. Use the individual Forge Golem PNG and roster for its iron fists, molten seams and furnace face. The single-figure sheet shows the earlier stone design.

![Dwarves — Commander, Warrior, Berserker, Gate Warden, Boar Rider, Forge Golem](images/rosters/dwarves-roster.png)

[Archived single-figure sheet](images/archive/dwarves-individuals.png) · [Original formation study](images/archive/dwarves-formation.png)

| Role | Unit | Reference |
| --- | --- | --- |
| Commander | Commander | [PNG](images/units/dwarves/commander.png) |
| Warriors | Warrior | [PNG](images/units/dwarves/warrior.png) |
| Archers | Berserker | [PNG](images/units/dwarves/berserker.png) |
| Guards | Gate Warden | [PNG](images/units/dwarves/gate-warden.png) |
| Riders | Boar Rider | [PNG](images/units/dwarves/boar-rider.png) |
| Brute | Forge Golem | [PNG](images/units/dwarves/forge-golem.png) |

### Orcs & Goblins

The [approved turnaround gallery](images/units/orcs-goblins/turnarounds/README.md) covers all 14 roster members in front, profile and rear views.

The Goblin Spearman fills the Archer role with thrown spears. A red chevron between ivory tusks repeats across the Guards’ shields. Red headgear and tawny wolves leave the high plume and dark worg distinctive at a distance.

![Orcs & Goblins — Worg Commander, Battle Orc, Goblin Spearman, Tuskwall Orc, Goblin Wolf Rider, Troll](images/rosters/orcs-goblins-roster.png)

[Archived single-figure sheet](images/archive/orcs-goblins-individuals.png) · [Original formation study](images/archive/orcs-goblins-formation.png)

| Role | Unit | Reference |
| --- | --- | --- |
| Commander | Worg Commander | [PNG](images/units/orcs-goblins/worg-commander.png) |
| Warriors | Battle Orc | [PNG](images/units/orcs-goblins/battle-orc.png) |
| Archers | Goblin Spearman | [PNG](images/units/orcs-goblins/goblin-spearman.png) |
| Guards | Tuskwall Orc | [PNG](images/units/orcs-goblins/tuskwall-orc.png) |
| Riders | Goblin Wolf Rider | [PNG](images/units/orcs-goblins/goblin-wolf-rider.png) |
| Brute | Troll | [PNG](images/units/orcs-goblins/troll.png) |

### Elves

The [approved Elven turnaround gallery](images/units/elves/turnarounds/README.md) shows all 14 characters from the front, side and back. Use each sheet for proportions within that character. The sheets do not establish relative heights across units.

The Oak Sentinel carries the leaf shape from the Swordsman’s shoulder plates down to the ground. A branching rack of antlers echoes the Ent’s canopy above the Riders. Reserve ivory armor and the gilded bow for the High Archer. Vary hair and hood placement as in the original formation study. Check the Commander’s bowstring and arrow for unwanted connections to the cape in Blender.

![Elves — High Archer, Woodland Swordsman, Ranger, Oak Sentinel, Stag Rider, Ent](images/rosters/elves-roster.png)

[Archived single-figure sheet](images/archive/elves-individuals.png) · [Original formation study](images/archive/elves-formation.png)

| Role | Unit | Reference |
| --- | --- | --- |
| Commander | High Archer | [PNG](images/units/elves/high-archer.png) · [Approved turnaround](images/units/elves/turnarounds/high-archer.md) |
| Warriors | Woodland Swordsman | [PNG](images/units/elves/woodland-swordsman.png) · [Three approved turnarounds](images/units/elves/turnarounds/woodland-swordsmen.md) |
| Archers | Ranger | [PNG](images/units/elves/ranger.png) · [Three approved turnarounds](images/units/elves/turnarounds/rangers.md) |
| Guards | Oak Sentinel | [PNG](images/units/elves/oak-sentinel.png) · [Four approved turnarounds](images/units/elves/turnarounds/oak-sentinels.md) |
| Riders | Stag Rider | [PNG](images/units/elves/stag-rider.png) · [Two approved turnarounds](images/units/elves/turnarounds/stag-riders.md) |
| Brute | Ent | [PNG](images/units/elves/ent.png) · [Approved turnaround](images/units/elves/turnarounds/ent.md) |

### Humans

The Sun Guard’s tall rectangular shield and pike distinguish it from the Swordsman’s tapered shield and blade. The riderless Siege Bear carries the same gold sun as the Knight on a much lower, wider frame.

![Humans — Paladin, Swordsman, Crossbowman, Sun Guard, Mounted Knight, Siege Bear](images/rosters/humans-roster.png)

[Archived single-figure sheet](images/archive/humans-individuals.png) · [Original formation study](images/archive/humans-formation.png)

| Role | Unit | Reference |
| --- | --- | --- |
| Commander | Paladin | [PNG](images/units/humans/paladin.png) |
| Warriors | Swordsman | [PNG](images/units/humans/swordsman.png) |
| Archers | Crossbowman | [PNG](images/units/humans/crossbowman.png) |
| Guards | Sun Guard | [PNG](images/units/humans/sun-guard.png) |
| Riders | Mounted Knight | [PNG](images/units/humans/mounted-knight.png) |
| Brute | Siege Bear | [PNG](images/units/humans/siege-bear.png) |

### Undead

The [approved Undead turnaround gallery](images/units/undead/turnarounds/README.md) contains 14 sheets. Each shows the front, right profile and back. The sheets establish proportions within each character. Use the [Undead lineup](images/scale/undead.png) for relative heights.

Mint eyes and dark teal cloth connect the ranks. The Crypt Guards stand upright behind coffin-shaped shields beside the crouching Ghouls. The Dread Rider’s exposed horse ribs carry the bone motif through the cavalry. In Blender, check the arrow against the Archer’s thigh and the staff against the robe hem for fused geometry.

![Undead — Necromancer, Ghoul, Skeleton Archer, Crypt Guard, Dread Rider, Flesh Golem](images/rosters/undead-roster.png)

[Archived single-figure sheet](images/archive/undead-individuals.png) · [Original formation study](images/archive/undead-formation.png)

| Role | Unit | Reference |
| --- | --- | --- |
| Commander | Necromancer | [PNG](images/units/undead/necromancer.png) · [Turnaround](images/units/undead/turnarounds/necromancer.md) |
| Warriors | Ghoul | [PNG](images/units/undead/ghoul.png) · [Three turnarounds](images/units/undead/turnarounds/ghouls.md) |
| Archers | Skeleton Archer | [PNG](images/units/undead/skeleton-archer.png) · [Three turnarounds](images/units/undead/turnarounds/skeleton-archers.md) |
| Guards | Crypt Guard | [PNG](images/units/undead/crypt-guard.png) · [Four turnarounds](images/units/undead/turnarounds/crypt-guards.md) |
| Riders | Dread Rider | [PNG](images/units/undead/dread-rider.png) · [Two turnarounds](images/units/undead/turnarounds/dread-riders.md) |
| Brute | Flesh Golem | [PNG](images/units/undead/flesh-golem.png) · [Turnaround](images/units/undead/turnarounds/flesh-golem.md) |
