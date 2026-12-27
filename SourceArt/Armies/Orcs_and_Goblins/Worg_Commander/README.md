# Worg Commander · Orcs and Goblins

[Blender master](Worg_Commander.blend) · [Animation reel](Previews/Worg_Commander.mp4) · [Army lineup](../Army_Scale.png) · [Portrait](Previews/Worg_Commander.png) · [Front](Previews/Worg_Commander_Front.png) · [Hammer side](Previews/Worg_Commander_Hammer.png) · [Profile](Previews/Worg_Commander_Profile.png) · [Back](Previews/Worg_Commander_Back.png)

## Review

Open Worg_Commander.blend, move the pointer over the model and press Space. Press Space again to pause. Drag the timeline playhead to 245 to watch two mounted hammer strikes. Use the arrow keys to step through the swing. Shift + Left Arrow rewinds.

[Commander close-up](Previews/Worg_Commander_Commander.png) · [Worg close-up](Previews/Worg_Commander_Worg.png) · [Hammer strike](Previews/Worg_Commander_Strike.png)

| Move | Timeline | Local action frames | Review cue |
|---|---:|---:|---|
| Idle | 1–60 | 1–61 | Raised battlehammer, reins in left hand |
| Walk | 61–124 | 1–33 | Four staggered contacts, two cycles |
| Run | 125–184 | 1–21 | Diagonal pairs, brief flight, three cycles |
| Guard | 185–244 | 1–61 | Low mount and protective hammer |
| Strike | 245–308 | 1–33 | Right-side blows at 268 and 300 |
| Hit | 309–326 | 1–19 | Recoil together |
| Death | 327–379 | 1–43 | Mounted fall and hold |

Both NLA tracks run at 30 fps. Keep matching A_Worg and A_Commander strips aligned if editing. The Strike actions mark impact at local frame 24. Transitions are direct cuts. Walk and Run are in place. Their nominal speeds are about 69 and 266 cm/s respectively, using 44 cm of travel over 60% of a 32-frame cycle and 62 cm over 35% of a 20-frame cycle. Match actor speed and check foot locking in gameplay later.

## Rig and appearance

The reference defines the plumed iron helmet, fang necklace, heavy pauldrons, torn cape, studded hammer, charcoal coat, mane, amber eyes, fangs and red tack. The approved scale puts the saddle anchor at 164 cm and the plume at about 332 cm in the ready pose. The mounted pair faces −Y, Z up, with centimeter units.

The revised worg has a broader chest, heavier paws, a more pronounced muzzle and layered cheek fur. The captain has arched pauldrons, a fuller plume, a torn cape with wider folds, a gold helmet crest and longer necklace fangs. In the ready pose the mount spans 172 cm across its widest details, up from 162.6 cm. Its length and height remain 486.72 and 201 cm. The plume reaches 331.75 cm.

The 23-bone rider extends the Battle Orc hierarchy with cape and plume bones. The separate hammer uses axe_r as the shared equipment bone. The 19-bone worg has four leg chains, a moving head, jaw and tail, a seat and a baked grip target. The rider follows the seat bone with the pelvis at its tip. The reins follow grip, keyed 55% along hand_l. Recompute the grip keys if the hand changes. Keep the rider attached through the fall. There is no separate dismount.

All meshes share one material with face-corner RGB pigment and metallic alpha. Enable one LOD collection at a time for both viewport and render. Leave both armatures enabled.

| Level | Worg and tack | Commander | Hammer | Total triangles |
|---|---:|---:|---:|---:|
| 0 | 2,566 | 3,170 | 188 | 5,924 |
| 1 | 1,420 | 1,554 | 96 | 3,070 |
| 2 | 802 | 770 | 40 | 1,612 |
| 3 | 490 | 378 | 40 | 908 |

The highest level exceeds the Boar Rider's 4,216 triangles. The additional geometry supports the commander’s face, fingers, armor, plume and cape, plus the mount’s mane, tail, open jaw and paws. Profile the two rigs and three meshes together before setting LOD thresholds.

## Verification

All 42 bones matched the previous world transforms to five decimal places on every frame of the 379-frame preview.

The [verifier](verify_worg_commander.py) checked 1,084 whole-frame samples across four levels and the seat and rein targets throughout the 379-frame preview. It checks mesh connectivity, triangle areas, color attributes, weights, shared material, hand contact, hammer clearance, ground height and loop endpoints. [Saved measurements](Worg_Commander.checks.json)

Run this command from the model folder to refresh the report.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Worg_Commander.blend --python-exit-code 1 -P verify_worg_commander.py
```

Pending visual approval. Subframes, overlaps between fabric and tack, gameplay transitions, Unreal import and formation performance remain unverified.
