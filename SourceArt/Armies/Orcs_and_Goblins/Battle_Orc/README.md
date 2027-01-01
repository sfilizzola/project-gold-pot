# Battle Orc · Orcs and Goblins

## Status
Stage: 7, in Unreal, awaiting approval on `art/army-v2`
Waiting on you: play with him and approve him in the game
Last approved: full motion, 2027-01-01
Skipped gates: none

The master here is now the [rebuild](Rebuild/README.md), which has its own measurements and films. Everything below, with `Previews/`, `Battle_Orc.checks.json` and `verify_orc.py`, describes the former Orc ([Rebuild/Original.blend](Rebuild/Original.blend)) and is replaced once the owner approves the new one.

[Blender master](Battle_Orc.blend) · [Animation reel](Previews/Battle_Orc.mp4) · [Portrait](Previews/Battle_Orc.png) · [Front](Previews/Battle_Orc_Front.png) · [Profile](Previews/Battle_Orc_Profile.png) · [Back](Previews/Battle_Orc_Back.png) · [Rest pose](Previews/Battle_Orc_Bind.png)

## Review in Blender

Open Battle_Orc.blend. Put the pointer over the character and press Space to play or pause. Drag the blue playhead along the bottom to inspect individual poses. Use Shift + Left Arrow to return to the start. The Chop marker at frame 245 leads into two overhead strikes.

The preview uses a single NLA track. Markers indicate the shared boundary between two actions. Blender shows the outgoing pose on that frame. Each action has the prefix A_Battle_Orc_ and runs at 30 fps.

| Move | Timeline marker | Local action frames | Review cue |
|---|---:|---:|---|
| Idle | 1 | 1–61 | Raised axe, breathing |
| Walk | 61 | 1–33 | Two cycles with continuous support |
| Run | 125 | 1–21 | Three cycles with a forward lean and flight |
| Guard | 185 | 1–61 | Low stance, fist and axe protecting the torso |
| Chop | 245 | 1–33 | Right hand winds up through 14, strikes through 22–24 and recovers |
| Hit | 309 | 1–19 | Recoil and reset |
| Death | 327 | 1–43 | Backward fall, then a short hold through preview frame 379 |

The planted foot moves toward +Y as the character faces −Y. Walk contacts span local frames 1–17 and 17–33. Each moves 36 cm over 16 intervals, equivalent to 67.5 cm/s. Run contacts span 1–8 and 11–18, each moving 44 cm over seven intervals, about 189 cm/s. Both clips run in place. Death rotates and lifts the root for floor contact.

## Model

The battle-orc reference sets the silhouette, bare chest, lower tusks, left spiked pauldron, red cloth and right-handed battleaxe. The left fist stays empty. The 202 cm rest height is an artistic choice pending scale review. The rig uses centimeters, Z up, a floor root and a separate 21-bone Orc infantry A01 bind pose. The axe pivots at the right grip on axe_r. Body and weapon share one flat-shaded material with face-corner RGB pigment and metallic alpha.

| Detail | Body | Axe | Total triangles |
|---|---:|---:|---:|
| LOD0 | 2,684 | 300 | 2,984 |
| LOD1 | 1,266 | 56 | 1,322 |
| LOD2 | 626 | 48 | 674 |
| LOD3 | 276 | 24 | 300 |

## Fist and face review

The [empty left fist](Previews/Battle_Orc_Fist.png) has four curled fingers and a thumb folded across them. Walk and Run angle the left forearm outward to clear the leg and belt. A comparison of the 379 preview frames found pose changes only on lowerarm_l and hand_l during these two actions. The [face](Previews/Battle_Orc_Face.png) has a recessed mouth, a continuous lip contour, shorter tusks and separate upper incisors. The expression remains static.

## Verification

Run the following command from this folder to refresh the [measurements](Battle_Orc.checks.json).

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Battle_Orc.blend --python-exit-code 1 -P verify_orc.py
```

The [verifier](verify_orc.py) checked 1,084 whole-frame samples across four levels. The meshes passed manifold edge, winding, triangle area and normalized weight checks. No axe intersections outside the gripping hand or floor penetrations beyond tolerance were detected. The fist cleared the body outside its own forearm on every sampled frame. Loop endpoints matched. The run reached 4.66 cm of clearance. During the fall, simplified geometry can leave up to 0.52 cm of ground clearance at LOD1 and LOD2 and 2.74 cm at LOD3. LOD0 stays grounded.

Review is pending. The preview cuts directly between moves. Subframe intersections, armor against skin, retargeting, moving-actor foot locking, LOD switches and Unreal performance still need visual or engine testing.
