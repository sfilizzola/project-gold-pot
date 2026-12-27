# Troll · Orcs and Goblins

[Blender master](Troll.blend) · [Animation reel](Previews/Troll.mp4) · [Army scale comparison](../Infantry_Scale.png) · [Front](Previews/Troll_Front.png) · [Profile](Previews/Troll_Profile.png) · [Back](Previews/Troll_Back.png) · [Neutral pose](Previews/Troll_Bind.png)

## Review in Blender

Open Troll.blend. Put the pointer over the model and press Space to play or pause. Drag the timeline playhead to frame 321 to watch two overhead smashes. Pause near frame 351 and use the arrow keys to inspect the strike. Shift + Left Arrow returns to the beginning.

[Ready pose](Previews/Troll.png) · [Face](Previews/Troll_Face.png) · [Club grip](Previews/Troll_Grip.png) · [Windup](Previews/Troll_Windup.png) · [Impact](Previews/Troll_Impact.png)

| Move | Timeline marker | Local action frames | Review cue |
|---|---:|---:|---|
| Idle | 1 | 1–61 | Breathing, low empty hand |
| Walk | 61 | 1–53 | Two cycles with ground support |
| Run | 165 | 1–33 | Three cycles with flight |
| Guard | 261 | 1–61 | Crouch and raise both arms |
| Smash | 321 | 1–47 | Club overhead by frame 22, strike at 31, recover after 34 |
| Hit | 413 | 1–19 | Twist away and recover |
| Death | 431 | 1–43 | Backward fall, then hold through 483 |

The NLA track plays seven A_Troll actions at 30 fps. A shared boundary shows the outgoing action's last pose. Impact markers are at preview frames 351 and 397. Local frame 31 is one second into Smash. The timing is a proposed visual cue. Gameplay reach and collision timing remain undecided.

Walk plants the right foot over frames 1–27 and the left over 27–53. Each moves 58 cm toward +Y during stance, equivalent to 66.9 cm/s of forward travel. Run contacts span 1–12 and 17–28, with 74 cm per stance, about 202 cm/s. Both movements are in place. Death rotates and lifts the root to keep the falling body above the floor.

### Arm movement

[Watch Walk, Run and Smash from the empty-hand side](Previews/Troll_Arm_Motion.mp4). The full reel shows the club side during locomotion.

Walk takes 52 frame intervals per stride and Run takes 32. The torso turns into the step, then the forearms and the club follow the shoulders. The empty arm swings opposite the forward leg on the same side. During Smash, the left arm reaches low and forward while the club rises. The elbow draws back first and the hand follows as the weight comes forward. The striking arm retains its original path and timing.

## Model

The proposed 320 cm rest height puts the hunched back above the 202 cm Battle Orc and 125 cm Goblin Spearman. The scale comparison uses each saved unit's ready pose. The troll reference defines blue-gray skin, low amber eyes, an angular nose, ivory tusks, a dark beard, brown hide, bare feet and a broken tree trunk with red bindings.

The 21-bone Troll heavy A01 skeleton uses the infantry hierarchy and its own rest proportions. The separate TreeClub mesh pivots at club_r under hand_r. The character faces −Y with Z up and centimeters as working units. Both meshes share a single material with face-corner RGB pigment and metallic alpha. The body uses at most two influences per vertex and the club uses one.

| Detail | Body | Club | Total triangles |
|---|---:|---:|---:|
| LOD0 | 3,144 | 386 | 3,530 |
| LOD1 | 1,846 | 122 | 1,968 |
| LOD2 | 794 | 82 | 876 |
| LOD3 | 294 | 34 | 328 |

This large-unit study exceeds the regular infantry targets. The closest level retains articulated-looking finger shapes, nails, tusks, beard points, branch stubs, cut wood and separate cloth bindings. The fingers move as a single grip. Actual switching distances and formation costs need engine profiling.

## Checks

The [verifier](verify_troll.py) samples 1,268 whole frames across the four levels. The [measurements](Troll.checks.json) cover manifold edges, winding, triangle areas, normalized weights, weapon clearance, grip contact, left-hand clearance outside the adjacent forearm, loop closure and ground penetration. The run reaches 10.58 cm of flight. During the strike the closest level leaves about 3 cm between the club and the floor. All four versions stay within 4.51 cm of the floor on frames 31–34. The simplified meshes have up to 0.95 cm of clearance during the fall.

Walk and Run use quarter-frame keys for the pelvis and legs. A separate quarter-frame check of the closest mesh found no club contact outside the grip during Walk, Run or Smash. The club cleared the floor by at least 7.16 cm in Walk and 1.80 cm in Run. The smallest measured body height during Smash was 0.43 mm below the floor, within the 0.5 mm authoring tolerance.

Run from this folder to refresh the report.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Troll.blend --python-exit-code 1 -P verify_troll.py
```

Pending visual approval. No Unreal import, gameplay tests or profiling yet. The preview cuts directly between actions. Subframe intersections, overlaps within the hide, moving-actor foot locking and retargeting still need review.
