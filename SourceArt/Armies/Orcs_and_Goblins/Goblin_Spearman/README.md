# Goblin Spearman · Orcs and Goblins

[Blender master](Goblin_Spearman.blend) · [Full sequence](Previews/Goblin_Spearman.mp4) · [Slow-motion throw](Previews/Goblin_Spearman_Throw.mp4) · [Portrait](Previews/Goblin_Spearman.png) · [Front](Previews/Goblin_Spearman_Front.png) · [Profile](Previews/Goblin_Spearman_Profile.png) · [Back](Previews/Goblin_Spearman_Back.png) · [Rest pose](Previews/Goblin_Spearman_Bind.png)

## Face and right hand

The [revised face](Previews/Goblin_Spearman_Face.png) has angular cheekbones, a hooked ochre nose, swept brows, yellow eyes and a narrower mouth with small tusks. The [spear hand](Previews/Goblin_Spearman_Grip.png) uses three curled fingers and an opposing thumb, matching the empty hand. The fingers [open on release](Previews/Goblin_Spearman_Open.png). Both near-camera levels use the new grip and face. The two far levels retain simplified shapes.

The 479 preview frames matched the prior rig poses at five decimal places. At LOD0 and LOD1, the checker confirms the fingers stay connected to the palm, both touch the shaft while held, and neither touches the visible projectile after release. These checks use triangle intersections and allow the small overlaps that form a closed grip.

## Review the throw

Open Goblin_Spearman.blend. Put the pointer over the model and press Space to play or pause. Drag the blue timeline playhead to 309 to see two throws. Pause near frame 334 and use the left and right arrow keys to step through the first release. Shift + Left Arrow returns to the beginning.

| Move | Timeline marker | Action frames | What to watch |
|---|---:|---:|---|
| Idle | 1 | 1–61 | Upright spear, empty left hand |
| Walk | 61 | 1–33 | Two cycles with continuous support |
| Run | 125 | 1–21 | Three cycles with flight |
| Guard | 185 | 1–61 | Lowered stance and raised off hand |
| Thrust | 245 | 1–33 | Two close attacks, full extension at 19–22 |
| Throw | 309 | 1–51 | Releases at 334 and 384 |
| Hit | 409 | 1–19 | Recoil and recovery |
| Death | 427 | 1–43 | Backward fall, then hold through 479 |

The NLA track plays the eight A_Goblin_Spearman actions at 30 fps. A shared boundary displays the outgoing clip's last pose. The slow-motion video plays the same samples at 12 fps.

### Release and rearm

[Windup](Previews/Goblin_Spearman_Windup.png) · [Release](Previews/Goblin_Spearman_Release.png) · [Flight](Previews/Goblin_Spearman_Flight.png)

The right hand draws back while the left arm points toward the target. The grip opens and the spear leaves the right hand at local frame 26, 0.833 s into the action. The tip follows the velocity. For this Blender preview the forward speed is 13.2 m/s, upward speed 2.33 m/s and gravity 9.81 m/s². The spear travels beyond the camera, shrinks out of view on frames 38–41 and resets to the hand on 42. The next spear appears automatically during recovery. The reference shows only one spear and no ammunition carrier.

For future integration, use the Release marker for a gameplay projectile. Remove preview-only spear translation, rotation and scaling from the exported attack if the game controls flight. Confirm the equipped mesh hides at release and reappears when rearmed. Gameplay speed, damage, ammunition and range remain undecided.

## Model and technical checks

The reference defines the olive skin, large ears, small tusks, crimson hood, ragged cloth, bare claws and iron-tipped wooden spear. The proposed rest height is 125 cm to the hood peak. The spear is 137 cm long. The 22-bone Goblin infantry A01 rig uses the infantry naming convention with spear_r and grip_r under hand_r. Its proportions require a separate bind pose. The character faces −Y with Z up and centimeters as the working unit. A single shared material uses face-corner RGB pigment and metallic alpha.

| Detail | Body | Spear | Total triangles |
|---|---:|---:|---:|
| LOD0 | 2,684 | 144 | 2,828 |
| LOD1 | 1,424 | 44 | 1,468 |
| LOD2 | 568 | 44 | 612 |
| LOD3 | 268 | 20 | 288 |

Walk contacts span frames 1–17 and 17–33 with 24 cm planted travel, equivalent to 45 cm/s. Run contacts span 1–8 and 11–18 with 30 cm planted travel, about 129 cm/s. Both movements are in place. Death rotates the root and adjusts height to maintain contact.

The [verification script](verify_goblin.py) checked 1,288 whole-frame samples including endpoints. [Saved results](Goblin_Spearman.checks.json) cover closed edges, winding, triangle areas, normalized weights, loop closure, ground clearance, off-hand and weapon intersections, and release timing. The body uses up to two influences and the spear uses one. The closest level stays grounded during the fall. The largest clearance during the fall at lower levels is 1.48 cm. The body clearance test excludes the grip from weapon intersections and the adjoining forearm from empty-hand checks. Subframes, cloth overlaps, in-game transitions, formation spacing and Unreal performance still need review.

Run from this folder to refresh the checks.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Goblin_Spearman.blend --python-exit-code 1 -P verify_goblin.py
```
