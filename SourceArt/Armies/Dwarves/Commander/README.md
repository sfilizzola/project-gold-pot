# Dwarven Commander

[Blender source](Commander.blend) · [Motion reel](Previews/Commander.mp4) · [Front](Previews/Commander_Front.png) · [Three-quarter](Previews/Commander.png) · [Back](Previews/Commander_Back.png)

## Review in Blender

1. Open Commander.blend and place the pointer over the character. Space plays or pauses the [two-handed side swing](Previews/Commander_Swing.mp4). The action retains its original name A_Commander_Chop. The left hand holds the greataxe. It appears on the viewer's right from the front.
2. Select Armature in the Outliner. Drag the top edge of the bottom Timeline upward. Click the editor icon on its left and choose Dope Sheet. In the mode menu choose Action Editor.
3. Pick an A_Commander action. Start at 1 and set the playback end from the table. Use Shift + Left Arrow to rewind. Return to Timeline if you need to expose the frame range.
4. To inspect the neutral pose, choose Rest Position in Armature Data Properties. Return to Pose Position to play.
5. The LOD collections are alternatives. Keep one enabled at a time in the viewport and for rendering. Use the same Blender file for future adjustments.

| Action | End | Review focus |
|---|---:|---|
| Idle | 61 | Left hand, upright double blade and breathing |
| Walk | 31 | Opposite arm swing and heel contact, nominal 48 cm/s |
| Run | 17 | Short flight, forward lean and cape lift, nominal 150 cm/s |
| Guard | 61 | Braced stance with both hands on the shaft |
| Chop | 43 | Two-handed side swing from the Commander’s left to right. Wind-up by frame 18, center crossing at 23–24, follow-through by 28, then recover to Idle |
| Hit | 19 | Damage recoil with the weapon held clear |
| Death | 37 | Backward fall with the cape settling beneath the body |

The MP4 uses excerpts and hard cuts. It shows the actions in table order. No animation transitions or gameplay events are authored.

## Design and rig

The approved Warrior supplied the proportions, materials, bind pose and motion source. The commander reference adds the winged helmet, blue stone, paired copper braids, gold borders, two belt axes and a long cape. The double blade follows the forward cutting plane, so the frontal view shows its thin edge. The belt axes are fixed to the pelvis. The face and fingers are fixed.

The Blender scene uses centimeters and faces −Y. Height in the neutral pose is 151 cm at the wing tips. All 21 Warrior bones retain the same parents and bind matrices. Two additional bones bring the count to 23. The left-hand axe uses axe_l under hand_l. The cape uses cape under pelvis and blends toward spine_02. The original axe_r remains for hierarchy compatibility. Motions were mirrored and adjusted for rear blade clearance, grip, head movement, cape and ground contact. Preserve weapon translation when exporting.

The cape is keyframed. It has no cloth simulation. The greataxe is a separate skinned object. Body and weapon share one color material with RGB pigment and alpha metallic. Body vertices have at most two influences. Weapon vertices have one.

| Level | Body with worn gear | Greataxe | Total triangles |
|---|---:|---:|---:|
| 0 | 2,792 | 532 | 3,324 |
| 1 | 1,198 | 116 | 1,314 |
| 2 | 582 | 60 | 642 |
| 3 | 260 | 36 | 296 |

The extra close-up budget goes to the double blade, belt weapons, cape, helmet, braids and gold ornament. The two farthest levels omit the belt axes. The larger silhouette features remain. Measure actual switching distances and cost in Unreal before setting production thresholds.

## Verification

Run this from this unit folder. The script reopens the model in a background process and writes [the report](Commander.checks.json).

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Commander.blend --python-exit-code 1 -P verify_commander.py -- Commander
```

All seven actions passed at all four detail levels across 1,076 sampled frames including endpoints. Checks include topology, triangle area, weights, weapon clearance outside the gripping hands, cape versus leg geometry, below-floor vertices, loop closure and foot travel. The right-hand grip marker stayed within 0.11 cm of its target on the shaft in Guard and the locked portion of Chop, frames 11–36. Targets lie 30 cm and 52 cm below the weapon pivot respectively.

These checks sample integer frames. They do not cover every armor overlap, finger contact, between-frame motion or transitions. Unreal import, skeleton assignment, performance, locomotion speed and collision timing remain untested.
