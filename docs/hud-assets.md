# HUD assets

As of 2026-12-22, all five order icons, both frames and both emblems are imported. Editable SVGs live in `SourceArt/UI/Vector/`. The four portraits still use the original white-background crops. The descriptions below include the planned portrait replacements.

Alegreya SC Bold is imported as a Font Face. Its TTF and SIL Open Font License are in `SourceArt/UI/Fonts/`. Create a Font using that face before assigning it in UMG. Frame assignment, order button layout and overhead emblem integration remain pending.

## Style for every asset

Follow [art direction](art-direction.md) and match the [skirmish concept](images/skirmish-concept.png): sunlit low-poly fantasy with flat faceted planes, chunky shapes and no photographic texture. HUD chrome is near-black (about `#1D1A17`) with narrow bronze borders (about `#92733F`) and cream lettering (about `#F3E9CE`). Dwarves use blue enamel and gold trim, with orange beards. All art must be original or licensed for use in a game. PNG, sRGB, straight alpha, with no baked-in text or key letters.

## Where files go

| File name | Put the source in | Imported to | Picked up |
| --- | --- | --- | --- |
| `T_Order_*.png` | `SourceArt/UI/` | `Content/UI/Icons/` | By name, no code change |
| `T_Portrait_*.png` | `SourceArt/UI/` | `Content/UI/Portraits/` | By name, no code change |
| `T_Frame_*.png` | `SourceArt/UI/` | `Content/UI/Frames/` | Assigned in the widget editor |
| `T_Emblem_*.png` | `SourceArt/UI/` | `Content/UI/Emblems/` | Needs a code change (see below) |
| Font `.ttf` and its licence | `SourceArt/UI/Fonts/` | `Content/UI/Fonts/` | Imported and assigned in the editor |

After adding PNGs, close Unreal Editor and run `scripts/ue py scripts/create_hud_assets.py`. It skips assets that already exist: to replace one, delete its `.uasset` first (the four portraits exist already). `.uasset` files are stored with Git LFS.

## Priority 1: order icons

Five square icons, 256x256, transparent background. One bold symbol each, filling about 80% of the canvas, readable at 72 px. Cream and gold shapes with a dark outline; vary the silhouette, not only the colour.

| File | Order (key) | Description |
| --- | --- | --- |
| `T_Order_Idle.png` | Idle (Z) | An axe resting head-down with its haft upright: the group stands at ease. |
| `T_Order_Defend.png` | Defend (X) | A round dwarven shield seen from the front, iron rim and central boss. |
| `T_Order_Attack.png` | Attack (C) | Two crossed battle axes with angular blades, edges outward. |
| `T_Order_Follow.png` | Follow (F) | A war banner on a pole with two boot prints or chevrons trailing it. |
| `T_Order_Move.png` | Move (G) | A planted flag with a downward arrow marking the destination. |

Adjust `WBP_OrderButton` in the widget editor. The key letter is drawn over the middle of the icon: align `KeyText` to the bottom. The icon area is 84x72, which stretches square art: change `ArtSize` and `ButtonSize` so it is square.

## Priority 1: unit portraits

Four square portraits, 512x512, head and shoulders, three-quarter view facing right, face filling most of the frame, on a transparent or dark background (the current crops are on white, which glares against the dark card). Same lighting and camera for all four. Shown at 84 to 120 px.

| File | Unit | Description | Reference |
| --- | --- | --- | --- |
| `T_Portrait_Small.png` | Small Group, berserker | Bare-shouldered dwarf with a tall orange crest, shouting, blue knotwork tattoos, a throwing axe by the shoulder. | [berserker](tripo/dwarves/berserker.png) |
| `T_Portrait_Medium.png` | Medium Group, warrior | Stern dwarf in a conical steel helm with nose guard, orange beard, blue pauldrons with gold trim. | [warrior](tripo/dwarves/warrior.png) |
| `T_Portrait_Large.png` | Large Unit, boar rider | Roaring helmeted rider with the war boar's head and tusks in front, hammer raised. Keep both faces readable. | [boar rider](tripo/dwarves/boar-rider.png) |
| `T_Portrait_Commander.png` | Commander | Winged gold helm with a blue gem, braided orange beard with gold rings, blue and gold pauldrons. | [commander](images/dwarf-commander.png) |

## Priority 2: frames

Drawn as 9-slice boxes, so keep detail in the corners and leave edges and centre plain enough to stretch. In the widget editor set the Border's brush image, Draw As `Box` and a margin, and set its brush colour to white so the art is not tinted.

| File | Size | Description | Assign to |
| --- | --- | --- | --- |
| `T_Frame_Panel.png` | 256x256 | Dark panel inside a narrow bevelled bronze border with small corner studs. | `Edge` in `WBP_UnitCard` and `WBP_OrderButton` |
| `T_Frame_Minimap.png` | 512x512 | Bronze square frame with angular corner caps and a small diamond at the top centre holding an "N" (the one allowed letter). Transparent centre. | `Edge` in `WBP_Minimap` |

Assign panel art to `Edge`, not `Frame`: the code recolours `Frame` to show the active and commanded groups.

## Priority 3

| Asset | Description | Notes |
| --- | --- | --- |
| Serif font | A sturdy, slightly condensed fantasy-book serif with clear digits, like the concept's lettering. Licensed for games. | Set on the text blocks in each `WBP_*`. |
| `T_Emblem_Dwarves.png`, 128x128 | Two crossed axes in cream on a blue pennant shape. | For banners over friendly groups. |
| `T_Emblem_Orcs.png`, 128x128 | A cream skull on a red pennant shape. | For banners over enemies. |

Emblems are not shown yet: add an image to `WBP_Overhead` and set it from `USandboxHudWidget::RefreshOverheads`.

## Rules for agents

- `WBP_*` assets are edited in the widget editor. The generator never overwrites them.
- Keep the widget names: the C++ binds to them.
- After adding art, run `scripts/ue test SkirmishSandbox.Hud` and `scripts/ue shot`, and update this page's status.
