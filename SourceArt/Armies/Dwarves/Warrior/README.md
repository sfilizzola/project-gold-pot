# Dwarven Warrior

[Blender master](Warrior.blend) · [Chop](Previews/Warrior_Chop.mp4) · [Measurements](Warrior.checks.json)

Open Warrior.blend and press Space to loop Chop. Use the same file for edits. Choose Armature and open the Action Editor to switch moves. Set the start to 1 and the end to the value below. Use Rest Position in Armature Data Properties for the neutral pose.

| Action | End |
|---|---:|
| Chop | 43 |
| Guard | 61 |
| Hit | 19 |
| Death | 37 |
| Idle | 61 |
| Walk | 31 |
| Run | 17 |

Chop shifts the grip down the shaft for reach, raises the head above the helmet by frame 22 and drives the blade forward and down through frames 24–32. Both hands lock during frames 11–36. The left marker sits 52 cm below the axe pivot during the chop and 30 cm below it in Guard. Fixed fingers. The axe bone has translation keys, so preserve those channels on export.

At 30 fps the in-place walk targets 48 cm/s and run targets 150 cm/s. Test foot sliding and impact timing in engine later. No gameplay events or Unreal imports yet.

Dwarf A01 bind pose, 149 cm, facing −Y. Four alternate level collections contain 2,134, 1,068, 552 and 296 triangles including equipment. Use one at a time.

Run the checks from this folder. They sample whole frames and exclude gripping hands from the weapon collision test. They do not test every armor intersection or between-frame contact.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b Warrior.blend --python-exit-code 1 -P verify_unit.py -- Warrior
```
