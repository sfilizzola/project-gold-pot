"""Stage 4 key poses: read them from a file, pose the model, measure floor and weapon contact, draw them. Never saves the master.

Blender -b <unit>.blend --python-exit-code 1 -P SourceArt/Armies/motion.py -- <keys.json> <review.json> <output folder> [action ...]

Every triple is (toward the left hand, forward, up) in cm, or (lean forward, tilt left, turn left) in degrees from standing straight.
  hips   move from rest, then angles        chest, head   angles
  feet   ankle move from rest (up is clearance under the sole), heel raise, toes out; 'free' measures the ankle from the hip instead
  axe    grip from the shoulder, shaft, elbow hint (the edge leads along the forearm)        left   wrist from the shoulder, elbow hint
  raise  collarbone lift right, left        ground   set the lowest point of the body, cloth aside, on the floor
"""
import json
import sys
from math import degrees, pi, radians
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from bend import pieces, swing
from review import frame, pixels, reach, save, turn
from shapes import piece_id

VIEWS = {'reference': Vector((560, -700, 300)), 'side': Vector((1000, 0, 120)), 'game': Vector((-170, 900, 420))}

WRIST = 76  # least degrees between the forearm and either end of the weapon; closer, the handle cuts into the bracer
SUNK = -1.5  # cm below the floor that cloth or a knee may reach


def scene(v):
    return Vector((v[0], -v[1], v[2]))


def angles(lean, tilt, turned):
    return Matrix.Rotation(radians(turned), 3, 'Z') @ Matrix.Rotation(radians(tilt), 3, 'Y') @ Matrix.Rotation(radians(lean), 3, 'X')


class Body:
    def __init__(self, config):
        self.rig = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
        self.rig.data.pose_position = 'POSE'
        self.rig.animation_data_clear()
        self.objects = [o for o in bpy.data.objects if o.type == 'MESH' and o.name.endswith('_LOD0')]
        self.names = {piece_id(n): n for g in ('parts', 'points', 'slices') for r in config[g].values() for n in r.get('pieces', [])}
        self.names |= {piece_id(n): n for n in config.get('other_pieces', [])}
        weapon = next(o for o in self.objects if o.name.startswith(config['weapon']))
        self.weapon = config['pose']['weapon_bone']
        grip = self.rig.data.bones[self.weapon]
        shaft = grip.matrix_local.to_3x3().col[1].copy()
        points = [weapon.matrix_world @ v.co - grip.head_local for v in weapon.data.vertices]
        self.held = frame(shaft, max((p - shaft * p.dot(shaft) for p in points), key=lambda p: p.length))
        self.palm = grip.head_local - self.rig.data.bones['hand_r'].head_local
        self.soles = {s: self.sole(f'foot_{s}') for s in 'rl'}

    def sole(self, bone):
        head = self.rig.data.bones[bone].head_local
        return [o.matrix_world @ v.co - head for o in self.objects if bone in o.vertex_groups for v in o.data.vertices
                if any(g.group == o.vertex_groups[bone].index and g.weight > .5 for g in v.groups)]

    def pose(self, key):
        """Pose the whole body from the hips out. Returns how far each target stayed out of reach."""
        bones, misses = self.rig.pose.bones, {}
        for bone in bones:
            bone.matrix_basis = Matrix()
        bpy.context.view_layer.update()
        hips, chest, head = angles(*key['hips'][3:]), angles(*key['chest']), angles(*key['head'])
        half = lambda a, b: a.to_quaternion().slerp(b.to_quaternion(), .5).to_matrix()
        turn(bones['pelvis'], hips, bones['pelvis'].head + scene(key['hips'][:3]))
        for bone, rotation in (('spine_01', half(hips, chest)), ('spine_02', chest), ('neck_01', half(chest, head)), ('head', head)):
            turn(bones[bone], rotation, bones[bone].head.copy())
        for side, out, lift in zip('rl', (-1, 1), key.get('raise', (0, 0))):
            swing(bones[f'clavicle_{side}'], 'Y', -out * lift)
            foot = bones[f'foot_{side}']
            x, forward, up, heel, toes = key['feet'][side]
            rotation = angles(heel, 0, out * toes)
            if key.get('free'):
                ankle = bones[f'thigh_{side}'].head + scene((x, forward, up))
                rotation = hips @ rotation
            else:
                ankle = foot.bone.head_local + scene((x, forward, 0))
                ankle.z = up - min((rotation @ p).z for p in self.soles[side])
            knee = scene(key.get('knees', {}).get(side, (out * .45, 1, 0)))
            misses[f'foot {side}'] = reach(self.rig, side, ankle, knee, ('thigh', 'calf', 'foot'))
            turn(foot, rotation, foot.head.copy())
        grip, shaft, elbow = map(scene, key['axe'])
        shaft, forearm = shaft.normalized(), grip
        for _ in range(12):  # the hand moves the elbow, so settle the wrist in a few rounds
            now = forearm.angle(shaft)
            want = min(max(now, radians(WRIST)), pi - radians(WRIST))
            if want != now:
                shaft = Matrix.Rotation(want - now, 3, forearm.cross(shaft)) @ shaft
            rotation = frame(shaft, forearm) @ self.held.transposed()
            misses['axe hand'] = reach(self.rig, 'r', bones['upperarm_r'].head + grip - rotation @ self.palm, elbow)
            forearm = bones['hand_r'].head - bones['lowerarm_r'].head
        turn(bones['hand_r'], rotation, bones['hand_r'].head.copy())
        wrist, elbow = map(scene, key['left'])
        misses['left hand'] = reach(self.rig, 'l', bones['upperarm_l'].head + wrist, elbow)
        if key.get('ground'):
            self.ground()
        return {k: round(v, 1) for k, v in misses.items() if v > .5}

    def ground(self, share=1):
        root = self.rig.pose.bones['root']
        turn(root, Matrix.Identity(3), root.head - Vector((0, 0, self.measure()['lowest_cm'] * share)))

    def measure(self):
        found = pieces(self.objects, self.names)
        weapon = [n for n in found if found[n][0] == self.weapon]
        assert weapon, f'no piece follows {self.weapon}, so the weapon cannot be checked'
        low = {n: min(p.z for p in found[n][1]) for n in found if 'cloth' not in n}  # cloth folds on the floor, it cannot carry the body
        hits = sorted({m for n in weapon for m in found if m not in weapon and found[m][0] != 'hand_r' and found[n][2].overlap(found[m][2])})
        soles = {s: round(min(low[n] for n in low if found[n][0] == f'foot_{s}'), 1) for s in 'rl'}
        arm, hand, grip = (self.rig.pose.bones[n] for n in ('lowerarm_r', 'hand_r', self.weapon))
        wrist = (hand.head - arm.head).angle(grip.matrix.to_3x3().col[1])
        return {'shaft_to_forearm_degrees': round(degrees(wrist)), 'lowest_cm': round(min(low.values()), 1), 'lowest': min(low, key=low.get), 'soles_cm': soles, 'axe_meets': hits}


def camera(size):
    s = bpy.context.scene
    view = bpy.data.objects.new('Keys', bpy.data.cameras.new('Keys'))
    s.collection.objects.link(view)
    s.camera, view.data.type, view.data.ortho_scale, view.data.clip_end = view, 'ORTHO', 330, 5000
    s.render.engine, s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = 'BLENDER_WORKBENCH', size, size, 100
    shading = s.display.shading
    shading.light, shading.color_type, shading.show_shadows, shading.background_type = 'STUDIO', 'VERTEX', True, 'WORLD'
    s.world = s.world or bpy.data.worlds.new('Keys')
    s.world.color, s.view_settings.view_transform, s.view_settings.exposure, shading.show_specular_highlight = (.8, .8, .8), 'Standard', .9, False
    mesh = bpy.data.meshes.new('Floor')
    mesh.from_pydata([(-400, -400, 0), (400, -400, 0), (400, 400, 0), (-400, 400, 0)], [], [(0, 1, 2, 3)])
    mesh.color_attributes.new('Color', 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', [.45, .45, .45, 1] * 4)
    s.collection.objects.link(bpy.data.objects.new('Floor', mesh))
    return view


def shoot(view, spot, path, target=(0, -12, 105)):
    view.location = spot
    view.rotation_euler = (Vector(target) - spot).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    return pixels(str(path))[..., :3]


def main(keys_path, config_path, out, *only):
    keys, config, out = json.loads(Path(keys_path).read_text()), json.loads(Path(config_path).read_text()), Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    body, view, report = Body(config), camera(480), {}
    for action, poses in keys.items():
        if only and action not in only:
            continue
        rows = {v: [] for v in VIEWS}
        for name, key in poses.items():
            if not {'hips', 'chest', 'head', 'feet', 'axe', 'left'} <= key.keys():
                continue  # the clip's timing, or a key between the approved poses
            missed = body.pose(key)
            report[f'{action}: {name}'] = found = {'frame': key['frame'], 'out_of_reach_cm': missed, **body.measure()}
            print('KEY', action, '|', name, json.dumps(found))
            for v, spot in VIEWS.items():
                rows[v].append(shoot(view, spot, out / '_.png'))
        save(out / f'{action}.png', np.vstack([np.hstack(r) for r in rows.values()]))
    (out / '_.png').unlink()
    (out / 'keys.json').write_text(json.dumps(report, indent=2) + '\n')
    faults = [n for n, r in report.items() if r['out_of_reach_cm'] or r['axe_meets'] or r['lowest_cm'] < SUNK]
    assert not faults, ('out of reach, through the floor or axe in the body', faults)
    print('KEYS OK', len(report), out)


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
