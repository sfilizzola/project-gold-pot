# HUD assets

As of 2026-12-22 the order icons, both frames, both emblems and the Alegreya SC Bold font are imported and in use. Editable SVGs live in `SourceArt/UI/Vector/`; the font and its SIL Open Font License are in `SourceArt/UI/Fonts/`. **Still needed: the four portraits**, which are the original white-background crops.

For menus and popups see the [UI style guide](menu-style.md). Alegreya Regular is available as a variable source for the browser example. Both faces are imported into Unreal; the menus use Regular for messages.

## Style for every asset

Follow [art direction](art-direction.md) and match the [skirmish concept](images/skirmish-concept.png): sunlit low-poly fantasy with flat faceted planes, chunky shapes and no photographic texture. HUD chrome is near-black (about `#1D1A17`) with narrow bronze borders (about `#92733F`) and cream lettering (about `#F3E9CE`). Dwarves use blue enamel and gold trim, with orange beards. All art must be original or licensed for use in a game. PNG, sRGB, straight alpha, with no baked-in text or key letters.

## Where files go

| File name | Put the source in | Imported to | Picked up |
| --- | --- | --- | --- |
| `T_Order_*.png` | `SourceArt/UI/` | `Content/UI/Icons/` | By name, no code change |
| `T_Portrait_*.png` | `SourceArt/UI/` | `Content/UI/Portraits/` | By name, no code change |
| `T_Frame_*.png` | `SourceArt/UI/` | `Content/UI/Frames/` | By the generator for the two below; others in the widget editor |
| `T_Emblem_*.png` | `SourceArt/UI/` | `Content/UI/Emblems/` | By name for the two below |
| Font `.ttf` and its licence | `SourceArt/UI/Fonts/` | `Content/UI/Fonts/` | Imported by hand; the generator wraps the face in `F_AlegreyaSC` |

After adding PNGs, close Unreal Editor and run `scripts/ue py scripts/create_hud_assets.py`. It skips assets that already exist: to replace one, delete its `.uasset` first (the four portraits exist already). `.uasset` files are stored with Git LFS.

## Order icons (done)

Square icons, 256x256, transparent background. One bold symbol each, filling about 80% of the canvas, readable at 72 px. Cream and gold shapes with a dark outline; vary the silhouette, not only the colour.

| File | Order (key) | Description |
| --- | --- | --- |
| `T_Order_Idle.png` | none | Unused since Idle was removed. An axe resting head-down. |
| `T_Order_Defend.png` | Defend (cards only) | A round dwarven shield seen from the front, iron rim and central boss. |
| `T_Order_Attack.png` | Attack-move (E), attack | Two crossed battle axes with angular blades, edges outward. |
| `T_Order_Follow.png` | Follow (F) | A war banner on a pole with two boot prints or chevrons trailing it. |
| `T_Order_Move.png` | Move (T, or right click) | A planted flag with a downward arrow marking the destination. |
| `T_Order_Scout.png` | Scout (V) | An open eye. |
| `T_Order_Stop.png` | Stop (X) | An octagon with two bars. |
| `T_Order_HoldFire.png` | Hold fire (H) | An arrow struck through in red. |
| `T_Icon_EdgeArrow.png` | none | An arrow pointing right, turned by the code towards a group off the screen. |

The last four were rendered from their SVGs with headless Chrome (`--default-background-color=00000000 --window-size=256,256 --screenshot`).

## Unit portraits (needed)

Four square portraits, 512x512, head and shoulders, three-quarter view facing right, face filling most of the frame, on a transparent or dark background (the current crops are on white, which glares against the dark card). Same lighting and camera for all four. Shown at 84 to 120 px.

| File | Unit | Description | Reference |
| --- | --- | --- | --- |
| `T_Portrait_Small.png` | Small Group, berserker | Bare-shouldered dwarf with a tall orange crest, shouting, blue knotwork tattoos, a throwing axe by the shoulder. | [berserker](images/units/dwarves/berserker.png) |
| `T_Portrait_Medium.png` | Medium Group, warrior | Stern dwarf in a conical steel helm with nose guard, orange beard, blue pauldrons with gold trim. | [warrior](images/units/dwarves/warrior.png) |
| `T_Portrait_Large.png` | Large Unit, boar rider | Roaring helmeted rider with the war boar's head and tusks in front, hammer raised. Keep both faces readable. | [boar rider](images/units/dwarves/boar-rider.png) |
| `T_Portrait_Commander.png` | Commander | Winged gold helm with a blue gem, braided orange beard with gold rings, blue and gold pauldrons. | [commander](images/units/dwarves/commander.png) |

## Battle Captain and Army Builder art (requested 2026-12-28)

All 22 arrived and were imported on 2026-12-28; the icons stay distinct at 24 px on dark, blue and red. For [the merged plan](superpowers/plans/2026-12-28-hud-and-builder.md). The owner draws these; all go straight into `SourceArt/UI/` with exactly these names. PNG, sRGB, straight alpha, no text.

### Role icons (required, 6)

256x256, transparent background, one cream or gold symbol with a dark outline filling about 80% of the canvas. Readable at 24 px on a dark panel and on a blue or red plate, with clearly different silhouettes.

| File | Shows |
| --- | --- |
| `T_Role_Guards.png` | A heater shield seen from the front, one central boss. |
| `T_Role_Warriors.png` | A single upright sword, broad blade. |
| `T_Role_Archers.png` | A drawn bow with one arrow. Also used by the axe and spear throwers. |
| `T_Role_Riders.png` | A mount's head in profile, horse or wolf-like, facing right. |
| `T_Role_Brute.png` | A clenched fist, front view. |
| `T_Role_Commander.png` | A three-point crown. |

### Unit portraits (optional, 16)

512x512, head and shoulders, three-quarter view facing right, face filling most of the frame, transparent or dark background (not white), same lighting and camera for all. Any one can be missing: the HUD then shows today's size portrait and the builder the army emblem.

| File | Shows | Concept art |
| --- | --- | --- |
| `T_Portrait_Unit_Dwarves_Commander.png` | Winged gold helm with a blue gem, braided orange beard with gold rings, blue and gold pauldrons. | [commander](images/units/dwarves/commander.png) |
| `T_Portrait_Unit_Dwarves_Guards.png` | Gate Warden: conical steel helm with nose guard, orange beard, top of a tall blue and gold rune shield. | [gate-warden](images/units/dwarves/gate-warden.png) |
| `T_Portrait_Unit_Dwarves_Warriors.png` | Stern warrior: steel helm, orange beard, blue pauldrons with gold trim, no tall shield. | [warrior](images/units/dwarves/warrior.png) |
| `T_Portrait_Unit_Dwarves_Berserkers.png` | Bare shoulders, tall orange crest, shouting, blue knotwork tattoos, a throwing axe by the shoulder. | [berserker](images/units/dwarves/berserker.png) |
| `T_Portrait_Unit_Dwarves_Marksmen.png` | No concept art; a proposal: hooded dwarf, orange beard, one eye narrowed, a crossbow raised by the cheek. | none |
| `T_Portrait_Unit_Dwarves_Pathfinders.png` | No concept art; a proposal: blue hood and short cloak, no helm, hand shading the eyes while scouting. | none |
| `T_Portrait_Unit_Dwarves_Riders.png` | Roaring helmeted rider behind the war boar's head and tusks, both faces readable. | [boar-rider](images/units/dwarves/boar-rider.png) |
| `T_Portrait_Unit_Dwarves_Brute.png` | Forge Golem: blocky dark stone head, glowing orange eyes and grille mouth, blue and gold shoulder plates. | [forge-golem](images/units/dwarves/forge-golem.png) |
| `T_Portrait_Unit_Orcs_Commander.png` | Green orc in a horned iron helm with a red plume, fang necklace, red cape, the worg's head if it fits. | [worg-commander](images/units/orcs-goblins/worg-commander.png) |
| `T_Portrait_Unit_Orcs_Guards.png` | Tuskwall Orc: studded iron helm, red scarf, tusked shield edge in the lower corner. | [tuskwall-orc](images/units/orcs-goblins/tuskwall-orc.png) |
| `T_Portrait_Unit_Orcs_Warriors.png` | Bare-headed green orc, roaring, spiked iron pauldron, axe by the head. | [battle-orc](images/units/orcs-goblins/battle-orc.png) |
| `T_Portrait_Unit_Orcs_Archers.png` | Goblin Spearman: red pointed hood, big ears, yellow eyes, spear tip beside the face. | [goblin-spearman](images/units/orcs-goblins/goblin-spearman.png) |
| `T_Portrait_Unit_Orcs_Marksmen.png` | No concept art; a proposal: hooded goblin, one eye shut, aiming a javelin. | none |
| `T_Portrait_Unit_Orcs_Pathfinders.png` | No concept art; a proposal: lean goblin with a leather cap and red scarf, hand shading the eyes. | none |
| `T_Portrait_Unit_Orcs_Riders.png` | Goblin in a red hood with a curved blade, the tawny wolf's head in front. | [goblin-wolf-rider](images/units/orcs-goblins/goblin-wolf-rider.png) |
| `T_Portrait_Unit_Orcs_Brute.png` | Troll: blue-grey skin, heavy brow, two large tusks, dark beard, club end by the shoulder. | [troll](images/units/orcs-goblins/troll.png) |

All eight Elf unit portraits (`T_Portrait_Unit_Elves_{Commander,Guards,Warriors,Archers,Marksmen,Pathfinders,Riders,Brute}.png`) and `T_Emblem_Elves_Red.png` were added and imported on 2026-12-29.

## Frames (done)

The panel is drawn as a 9-slice box, so keep detail in its corners and leave edges and centre plain. The minimap frame is drawn whole, on top of the map.

| File | Size | Description | Used by |
| --- | --- | --- | --- |
| `T_Frame_Panel.png` | 256x256 | Dark panel inside a narrow bevelled bronze border with small corner studs. | `Edge` in `WBP_UnitCard` and `WBP_OrderButton` |
| `T_Frame_Minimap.png` | 512x512 | Bronze square frame with angular corner caps and a small diamond at the top centre holding an "N" (the one allowed letter). Transparent centre. | `FrameImage` in `WBP_Minimap` |

Panel art sits on `Edge`, not `Frame`: the code recolours `Frame` to show the active and commanded groups.

## Font and emblems (done)

| Asset | Description | Used by |
| --- | --- | --- |
| Alegreya SC Bold | Fantasy-book serif with clear digits. | All widget text, through `Content/UI/Fonts/F_AlegreyaSC`. |
| `T_Emblem_Dwarves.png`, 128x128 | Two crossed axes in cream on a blue pennant. | Over friendly groups (`Emblem` in `WBP_Overhead`). |
| `T_Emblem_Orcs.png`, 128x128 | A cream skull on a red pennant. | Over enemy blocks. |

## Menu art (done, placeholders where noted)

| File | Description |
| --- | --- |
| `T_Emblem_Dwarves_Red`, `T_Emblem_Orcs_Blue`, `T_Emblem_Elves`, `T_Emblem_Elves_Red` | Pennants so each army can stand on your side or the enemy's. |
| `T_Icon_Regenerate` | Two arrows in a circle, on the new-map button. |
| `T_Portrait_Orc_*`, `T_Portrait_Elf_*` | Small, Medium, Large and Commander crops from the concept art. Placeholders. |
| `Alegreya-Variable.ttf` | Imported as the menus' body face. |

## Rules for agents

- `WBP_*` assets are edited in the widget editor. The generator never overwrites them.
- Keep the widget names: the C++ binds to them.
- After adding art, run `scripts/ue test SkirmishSandbox.Hud` and `scripts/ue shot`, and update this page's status.
