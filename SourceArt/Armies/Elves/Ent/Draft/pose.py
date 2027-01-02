"""Pose the Ent from a file, measure the floor and the hands against the body, and draw it. Never saves the master.

Blender -b Draft/Ent.blend --python-exit-code 1 -P Draft/pose.py -- <poses.json> <output folder> [action ...]

Every triple is (toward the left hand, forward, up) in cm, or (lean forward, tilt left, turn left) in degrees from standing straight.
  hips    move from rest, then angles         chest, head   angles
  feet    per side: move of the sole from rest (up is clearance), toe-down angle, toes out
  hands   per side: wrist from the shoulder, elbow hint, fingers' direction, palm's direction
  curl    per side: degrees at each finger joint
  raise   collarbone lift right, left         boughs, crown   angles on top of what carries them
  root    move and angles of the whole figure, for a fall; the lowest point is then set on the floor
"""
import json
import sys
from math import radians
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

VIEWS = {'threequarter': Vector((900, -1200, 420)), 'side': Vector((1600, 0, 190)), 'game': Vector((-270, 1400, 680))}
DIGITS = ('thumb', 'index', 'middle', 'ring', 'pinky')
ARM = ('upperarm', 'lowerarm', 'hand', *(f'{d}_0{n}' for d in DIGITS for n in (1, 2)))
REST_HANDS = {'r': [(-34, 14, -112), (-.5, -1, 0), (-.1, .15, -1), (1, 0, 0)], 'l': [(34, 14, -112), (.5, -1, 0), (.1, .15, -1), (-1, 0, 0)]}


def scene(v):
    return Vector((v[0], -v[1], v[2]))


def angles(lean=0, tilt=0, turned=0):
    return Matrix.Rotation(radians(turned), 3, 'Z') @ Matrix.Rotation(radians(tilt), 3, 'Y') @ Matrix.Rotation(radians(lean), 3, 'X')


def line(bone):
    return bone.tail_local - bone.head_local  # Bone.vector would be in the parent's space


def frame(y, x):
    y = y.normalized()
    x = (x - y * x.dot(y)).normalized()
    return Matrix((x, y, x.cross(y))).transposed()


class Ent:
    def __init__(self):
        self.rig, self.body = bpy.data.objects['Ent'], bpy.data.objects['Ent_Body_LOD0']
        self.rig.data.pose_position = 'POSE'
        self.rig.animation_data_clear()
        self.bones = self.rig.pose.bones
        for b in self.bones:
            b.rotation_mode = 'QUATERNION'
        names = [g.name for g in self.body.vertex_groups]
        self.owner = [names[max(v.groups, key=lambda g: g.weight).group] for v in self.body.data.vertices]
        self.soles = {s: [v.co - self.rig.data.bones[f'foot_{s}'].head_local for v, o in zip(self.body.data.vertices, self.owner) if o == f'foot_{s}' and v.co.z < 6] for s in 'rl'}

    def turn(self, bone, rotation, spot=None):
        """Turn a bone to a rotation counted from its rest pose, in scene axes, with its joint at spot."""
        b = self.bones[bone]
        b.matrix = Matrix.Translation(b.head if spot is None else spot) @ (rotation @ b.bone.matrix_local.to_3x3()).to_4x4()
        bpy.context.view_layer.update()

    def carried(self, bone):
        """How far a bone is turned from its rest pose."""
        b = self.bones[bone]
        return b.matrix.to_3x3() @ b.bone.matrix_local.to_3x3().transposed()

    def limb(self, upper, lower, target, hint):
        """Two bones to a point, bending toward hint. Returns how far out of reach it was."""
        a, b = self.bones[upper], self.bones[lower]
        start, long_a, long_b = a.head.copy(), a.length, b.length
        line = target - start
        far = min(max(line.length, abs(long_a - long_b) + 1), long_a + long_b - .1)
        ahead = line.normalized()
        side = (hint - ahead * hint.dot(ahead)).normalized()
        share = (long_a ** 2 - long_b ** 2 + far ** 2) / (2 * far)
        joint = start + ahead * share + side * max(0, long_a ** 2 - share ** 2) ** .5
        for bone, end in ((a, joint), (b, start + ahead * far)):
            swing = bone.matrix.to_3x3().col[1].rotation_difference(end - bone.head).to_matrix()
            bone.matrix = Matrix.Translation(bone.head) @ (swing @ bone.matrix.to_3x3()).to_4x4()
            bpy.context.view_layer.update()
        return abs(line.length - far)

    def pose(self, key):
        for b in self.bones:
            b.matrix_basis = Matrix()
        bpy.context.view_layer.update()
        missed = {}
        hips, chest, head = angles(*key['hips'][3:]), angles(*key['chest']), angles(*key['head'])
        half = lambda a, b: a.to_quaternion().slerp(b.to_quaternion(), .5).to_matrix()
        self.turn('pelvis', hips, self.bones['pelvis'].head + scene(key['hips'][:3]))
        for bone, rotation in (('spine_01', half(hips, chest)), ('spine_02', chest), ('neck_01', half(chest, head)), ('head', head)):
            self.turn(bone, rotation)
        self.turn('crown', self.carried('crown') @ angles(*key.get('crown', (0, 0, 0))))
        for s, out, lift, bough in zip('rl', (-1, 1), key.get('raise', (0, 0)), key.get('boughs', [(0, 0, 0)] * 2)):
            self.turn(f'bough_{s}', self.carried(f'bough_{s}') @ angles(*bough))
            self.turn(f'clavicle_{s}', self.carried(f'clavicle_{s}') @ angles(0, -out * lift, 0))
            (x, forward, up), toe, toes_out = key['feet'][s]
            rotation = angles(toe, 0, out * toes_out)
            foot = self.bones[f'foot_{s}']
            ankle = foot.bone.head_local + scene((x, forward, 0))
            ankle.z = up - min((rotation @ p).z for p in self.soles[s])
            missed[f'foot {s}'] = self.limb(f'thigh_{s}', f'calf_{s}', ankle, scene(key.get('knees', {}).get(s, (out * .3, 1, 0))))
            self.turn(f'foot_{s}', rotation)
            missed[f'hand {s}'] = self.arm(s, *key.get('hands', REST_HANDS)[s], key.get('curl', {}).get(s, 24))
        if 'root' in key:
            self.turn('root', angles(*key['root'][3:]), scene(key['root'][:3]))
            low = min(p.z for p in self.surface()[0])
            self.turn('root', angles(*key['root'][3:]), scene(key['root'][:3]) - Vector((0, 0, low)))
        return {k: round(v, 1) for k, v in missed.items() if v > .5}

    def arm(self, s, wrist, hint, fingers, palm, curl):
        hand, lower = self.bones[f'hand_{s}'], self.bones[f'lowerarm_{s}']
        missed = self.limb(f'upperarm_{s}', f'lowerarm_{s}', self.bones[f'upperarm_{s}'].head + scene(wrist), scene(hint))
        rest = frame(line(hand.bone), Vector((0, -1, 0)))  # the supplied palm faces forward
        rotation = frame(scene(fingers), scene(palm)) @ rest.transposed()
        # Half of the wrist's twist goes to the forearm, so the wood does not wring.
        twist = (rotation @ self.carried(f'lowerarm_{s}').transposed()).to_quaternion()
        axis = lower.matrix.to_3x3().col[1].normalized()
        about = Vector((twist.x, twist.y, twist.z)).dot(axis)
        angle = 2 * np.arctan2(about, twist.w)
        angle = (angle + np.pi) % (2 * np.pi) - np.pi
        self.turn(f'lowerarm_{s}', Matrix.Rotation(angle * .5, 3, axis) @ self.carried(f'lowerarm_{s}'))
        self.turn(f'hand_{s}', rotation)
        for d in DIGITS:
            for n in (1, 2):
                b = self.bones[f'{d}_0{n}_{s}']
                along = line(b.bone).normalized()
                face = Vector((0, -1, 0)) if d != 'thumb' else Vector((0, -.5, -.85))
                hinge = along.cross(face).normalized()
                # Spread fingers also close together as they curl.
                close = Matrix.Identity(3)
                if n == 1 and d != 'thumb':
                    swing = along.rotation_difference(line(hand.bone).normalized())
                    close = swing.slerp(swing.__class__(), 1 - min(.6, curl / 60)).to_matrix()
                b.matrix_basis = (b.bone.matrix_local.to_3x3().transposed() @ (Matrix.Rotation(radians(curl * (.6 if d == 'thumb' else 1)), 3, hinge) @ close) @ b.bone.matrix_local.to_3x3()).to_4x4()
        bpy.context.view_layer.update()
        return missed

    def surface(self):
        mesh = self.body.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        return [self.body.matrix_world @ v.co for v in mesh.vertices], [tuple(p.vertices) for p in mesh.polygons]

    def measure(self):
        """Clearance under each foot, and what the hands and forearms pass through."""
        points, faces = self.surface()
        result = {'lowest_cm': round(min(p.z for p in points), 1), 'soles_cm': {s: round(min(p.z for p, o in zip(points, self.owner) if o == f'foot_{s}'), 1) for s in 'rl'}}
        result['hands_cm'] = {s: round(min(p.z for p, o in zip(points, self.owner) if o.endswith(f'_{s}') and o.split('_')[0] in ('hand', *DIGITS)), 1) for s in 'rl'}
        meets = {}
        for s in 'rl':
            mine = {f'{b}_{s}' for b in ARM if b != 'upperarm'}
            arm = [f for f in faces if all(self.owner[v] in mine for v in f)]
            rest = [f for f in faces if not any(self.owner[v] in mine | {f'upperarm_{s}', f'clavicle_{s}'} for v in f)]
            hits = BVHTree.FromPolygons(points, arm).overlap(BVHTree.FromPolygons(points, rest))
            for bone in sorted({self.owner[rest[b][0]] for _, b in hits}):
                meets.setdefault(f'arm {s}', []).append(bone)
        result['arms_meet'] = meets
        return result


def studio(size=520):
    s = bpy.context.scene
    view = bpy.data.objects.new('View', bpy.data.cameras.new('View'))
    s.collection.objects.link(view)
    s.camera, view.data.clip_end, view.data.type = view, 6000, 'ORTHO'
    s.render.engine, s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = 'BLENDER_WORKBENCH', size, size, 100
    shade = s.display.shading
    shade.light, shade.color_type, shade.show_shadows, shade.show_cavity, shade.background_type = 'STUDIO', 'TEXTURE', True, True, 'WORLD'
    shade.show_specular_highlight = False
    s.world = s.world or bpy.data.worlds.new('Studio')
    s.world.color, s.view_settings.view_transform, s.view_settings.exposure = (.75, .75, .75), 'Standard', 1.3
    mesh = bpy.data.meshes.new('Floor')
    mesh.from_pydata([(-900, -900, 0), (900, -900, 0), (900, 900, 0), (-900, 900, 0)], [], [(0, 1, 2, 3)])
    s.collection.objects.link(bpy.data.objects.new('Floor', mesh))
    return view


def shoot(view, spot, path, target=(0, 0, 190), scale=560):
    view.location, view.data.ortho_scale = spot, scale
    view.rotation_euler = (Vector(target) - spot).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(str(path), check_existing=False)
    grid = np.empty(image.size[0] * image.size[1] * 4, np.float32)
    image.pixels.foreach_get(grid)
    grid = grid.reshape(image.size[1], image.size[0], 4)
    bpy.data.images.remove(image)
    return grid


def save(path, rows):
    """Rows of pictures, first row on top."""
    grid = np.vstack([np.hstack(r) for r in rows[::-1]])
    image = bpy.data.images.new('sheet', grid.shape[1], grid.shape[0])
    image.pixels.foreach_set(grid.ravel())
    image.filepath_raw, image.file_format = str(path), 'PNG'
    image.save()
    bpy.data.images.remove(image)


def main(keys_path, out, *only):
    out = Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    ent, view, report = Ent(), studio(), {}
    for action, poses in json.loads(Path(keys_path).read_text()).items():
        if only and action not in only:
            continue
        rows = {v: [] for v in VIEWS}
        for name, key in poses.items():
            missed = ent.pose(key)
            report[f'{action}: {name}'] = found = {'out_of_reach_cm': missed, **ent.measure()}
            print('POSE', action, '|', name, json.dumps(found))
            middle = sum(p.y for p in ent.surface()[0]) / len(ent.owner) if 'root' in key else 0  # follow a fall
            for v, spot in VIEWS.items():
                rows[v].append(shoot(view, spot + Vector((0, middle, 0)), out / f'{action}_{name.replace(" ", "_")}_{v}.png', (0, middle, 190)))
        save(out / f'{action}.png', list(rows.values()))
    (out / 'poses.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
