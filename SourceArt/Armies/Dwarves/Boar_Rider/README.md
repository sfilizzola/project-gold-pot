# Dwarven Boar Rider

A [rebuild from a Meshy model](Rebuild/README.md) is in progress. This page describes the unit in the game.

[Blender master](Boar_Rider.blend) · [Motion reel](Previews/Boar_Rider.mp4) · [Portrait](Previews/Boar_Rider.png) · [Hammer side](Previews/Boar_Rider_Hammer.png) · [Front](Previews/Boar_Rider_Front.png) · [Profile](Previews/Boar_Rider_Profile.png) · [Rear](Previews/Boar_Rider_Back.png)

## Review both rigs together

Open Boar_Rider.blend. Put the pointer over the dwarf and press Space. The whole sequence plays from the Timeline. Press Space again to pause, then drag the playhead or use Left Arrow and Right Arrow. Timeline markers identify the moves. Shift + Left Arrow rewinds.

| Move | Timeline frames | Individual action range |
|---|---:|---:|
| Idle | 1–60 | 1–61 |
| Walk | 61–124 | 1–33 |
| Run | 125–184 | 1–21 |
| Guard | 185–244 | 1–61 |
| Hammer attack (Chop) | 245–308 | 1–33 |
| Hit reaction | 309–326 | 1–19 |
| Mounted fall (Death) | 327–379 | 1–43 |

Walk and the attack play twice. Run plays three times. The final pose is held. There are direct cuts between moves. To loop just the first hammer strike, use Start 245 and End 276. Restore Start 1 and End 379 for the full sequence.

## Model and attachments

The rider uses the Warrior's 21-bone hierarchy and bind matrices. The helmet, shouting face, pauldrons and seated armor follow the mounted reference. The separate hammer uses the existing axe_r equipment bone. The boar has 19 bones for its body, seat, head, jaw, tail, reins and four legs. Both rigs face −Y in Blender with centimeter units. The meshes share the army vertex color material. The boot positions and seated thigh translations are part of the animation.

The Rider armature follows the Boar seat bone. Its pelvis is aligned to the seat tip. The grip bone on Boar follows the recorded left hand position. The reins are skinned strips with a baked endpoint. To edit, use the Nonlinear Animation editor. Select matching A_Rider and A_Boar strips on their respective tracks and use Tab to enter or exit tweak mode. Keep their lengths, offsets and repeats synchronized. If the hand path changes, rekey the grip bone at the point 60% along hand_l in world space. Check the straps from both sides.

Seven matching action pairs run at 30 fps. Walk uses four staggered contacts. Run uses faster diagonal pairs and a short flight phase. Both are in-place. Initial travel speeds from stance displacement are about 47 cm/s for Walk and 189 cm/s for Run. Tune against actor travel in engine. The fall keeps the rider attached. There is no separate dismount or ragdoll.

## Geometry

Enable one LOD collection at a time for both viewport and rendering. Leave the two armatures enabled.

| Level | Boar and tack | Rider | Hammer | Total triangles |
|---|---:|---:|---:|---:|
| 0 | 1,952 | 1,996 | 268 | 4,216 |
| 1 | 1,508 | 1,088 | 140 | 2,736 |
| 2 | 776 | 476 | 40 | 1,292 |
| 3 | 478 | 312 | 40 | 830 |

The mounted unit has a separate budget because it includes two animated bodies. The distant versions simplify the mane, harness, eyes, trim and weapon. Measure transition distances on a representative formation before choosing thresholds.

## Verification and handoff

The [checks](Boar_Rider.checks.json) cover 1,084 individual frame samples across all levels, including action endpoints. The verifier also checks the seat and rein markers through the 379-frame preview. It checks weights, triangle area, edge connectivity, ground clearance, loop closure and hammer intersections against the mount and rider outside the gripping hand. It does not certify every tack, cloth or armor overlap, subframe contact or gameplay transition.

Run from the Dwarves directory. The script opens the file in a background process and writes JSON beside the model.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Boar_Rider.blend --python-exit-code 1 -P verify_boar_rider.py
```

Unreal work is pending. Preserve the seat offset once when attaching the rider. Validate paired clips, bone translations, hammer hit timing and gameplay collision before use. No Unreal export or repository change was made.
