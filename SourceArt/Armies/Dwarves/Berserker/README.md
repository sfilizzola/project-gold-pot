# Dwarven Berserker

## Status
Stage: 2b, finished model for the full rebuild\
Waiting on you: review the hatchet and right-hand grip in revision 03\
Last approved: Berserker 01 Stage 2a rough shape, revision 02, 2026-12-29\
Skipped gates: none

The owner requested a full rebuild for the closest possible likeness to [Berserker 01](../../../../docs/images/units/dwarves/turnarounds/berserker-01.png). [Stage 2b review and measurements](Rebuild/README.md) · [Draft](Rebuild/Berserker.blend). The owner accepted the face, beard and markings from revision 02. The full Stage 2b review is still open. All checks and action timings below describe the current unit.

## Current master

[Blender master](Berserker.blend) · [Motion reel](Previews/Berserker.mp4) · [Portrait](Previews/Berserker.png) · [Front](Previews/Berserker_Front.png) · [Profile](Previews/Berserker_Profile.png) · [Back](Previews/Berserker_Back.png) · [A-pose](Previews/Berserker_Bind.png)

## Review

Open Berserker.blend. Put the pointer over the dwarf and press Space to play Idle. Press Space again to pause. To switch moves, select Armature in the Outliner and change the bottom Timeline to Dope Sheet. In its mode menu choose Action Editor. Choose an A_Berserker action, set the playback end from the table and rewind with Shift + Left Arrow. Each action begins at 1. Use Armature Data Properties to switch between Rest Position and Pose Position.

The MP4 uses excerpts with hard cuts in table order. Keep editing this single file. Each LOD collection includes a body and hatchet. Enable one level at a time for viewport and render.

| Action | Last frame at 30 fps | What to review |
|---|---:|---|
| Idle | 61 | High one-handed carry, forward edge, open left hand |
| Walk | 31 | Planted travel of 24 cm over 15 frames, nominal 48 cm/s |
| Run | 17 | Short flight and 30 cm over six stance frames, nominal 150 cm/s |
| Guard | 61 | Crouch with left arm braced, short axe ready |
| Chop | 25 | One-handed overhead cut and recovery, check impact around frames 12–14 |
| Throw | 33 | Overarm release at frame 16, held axe scaled away on 17–30, restored on 31 |
| Hit | 19 | Recoil from a received blow |
| Death | 37 | Backward fall with root rotation and floor contact |

## Source review and asset changes

The existing rigged project mesh contained 8,004 triangles and four actions. The original teeth and stud shells accounted for 1,680 triangles. The model was already manifold, with one or two influences per vertex. Its original bind pose differed from the Warrior's neutral A-pose.

The new version reuses reduced source geometry for the chest, face, beard, mohawk, belt details and open hand. New shoulder surfaces carry the blue markings directly in their face colors. The boots and right grip follow the infantry template. The studs use small faceted points. The hatchet is a separate skinned object with its origin at the right grip. The fingers and shouting expression are fixed.

At rest the character measures 149 cm and faces −Y in Blender. All 21 Warrior bind matrices and parents match. The two objects share one material using Color RGB for pigment and alpha for metal. The body uses at most two influences per vertex. The hatchet uses axe_r alone.

| Detail level | Body | Hatchet | Total triangles |
|---|---:|---:|---:|
| 0 | 2,674 | 128 | 2,802 |
| 1 | 1,134 | 92 | 1,226 |
| 2 | 432 | 24 | 456 |
| 3 | 240 | 24 | 264 |

The lowest levels simplify fingers, beard, tattoos and belt. Compare switching at game distance before choosing thresholds.

## Checks and future integration

[Verification script](verify_berserker.py) · [Saved measurements](Berserker.checks.json)

Run in this unit folder. This opens a background process and writes a report.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Berserker.blend --python-exit-code 1 -P verify_berserker.py -- Berserker
```

Checked 1,136 integer-frame samples across four levels, including loop endpoints. The tests cover topology, weights, weapon clearance outside the gripping hand, floor depth, death ground contact, gait direction, looping poses and axe scale during Throw. They do not measure every body overlap, subframe contact, blend transition or Unreal performance.

The existing project files are unchanged. Before any future import, account for the new bind pose and action mapping. Move becomes Walk and Run. Axe becomes Chop. Recheck the existing strike notify against the new impact and tune movement speed. Throw retains the source timing with zero-based Unreal frame 15 corresponding to Blender frame 16. The skinned hatchet disappears at release to allow a separate projectile. The review does not spawn a projectile. Verify skeleton assignment, normals, vertex alpha, axis conversion, events and projectile behavior in Unreal before replacing any live asset.
