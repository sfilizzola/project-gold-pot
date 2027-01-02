"""Pose the rider and boar together, measure the result and draw it. Never saves the master.

Blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/pose.py -- <poses.json> <output folder> [action ...]

Every triple is (toward the left, forward, up) in cm, or (lean forward, tilt left, turn left) in degrees. Missing entries stay at rest.
  barrel   move, then angles                head, tail, rider_head   angles
  hooves   per leg: move of the sole from rest, then toe-down angle
  boots    per side: how far the boot has slipped from its place on the boar, in the boar's own directions
  hips     rider's move on the seat, then angles           chest   angles, split over both spine bones
  hammer   grip from the rider's right shoulder, shaft direction, elbow hint, strike direction
  left     'strap' (rest the fist on the neck strap) or fist center from the left shoulder, then elbow hint
  raise    collarbone lift right, left
  lying    the legs go with the body instead of standing, and the lowest point of the pair is set on the floor
"""
import json
import sys
from math import radians
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

LEGS = ('fore_r', 'fore_l', 'hind_r', 'hind_l')
STRAP = Vector((15, -12, 122))  # where the left fist rests, carried by the boar's barrel
VIEWS = {'threequarter': Vector((-620, -760, 330)), 'side': Vector((-1000, 10, 120)), 'left': Vector((1000, 10, 120)), 'game': Vector((-170, 900, 420))}


def scene(v):
    return Vector((v[0], -v[1], v[2]))


def angles(lean=0, tilt=0, turned=0):
    return Matrix.Rotation(radians(turned), 3, 'Z') @ Matrix.Rotation(radians(tilt), 3, 'Y') @ Matrix.Rotation(radians(lean), 3, 'X')


class Pair:
    def __init__(self):
        self.boar, self.man = bpy.data.objects['Boar'], bpy.data.objects['Rider']
        for rig in (self.boar, self.man):
            rig.data.pose_position = 'POSE'
            rig.animation_data_clear()
            for b in rig.pose.bones:
                b.rotation_mode = 'QUATERNION'
        self.objects = [bpy.data.objects[n + '_LOD0'] for n in ('SK_Boar', 'SK_Rider', 'Hammer')]
        boar, self.soles = self.objects[0], {}
        for leg in LEGS:
            group = boar.vertex_groups[f'hoof_{leg}'].index
            self.soles[leg] = [v.co.copy() for v in boar.data.vertices if v.co.z < .5 and any(g.group == group and g.weight > .9 for g in v.groups)]

    def rest(self, rig, bone):
        return rig.data.bones[bone].matrix_local.copy()

    def world(self, rig, bone):
        return rig.matrix_world @ rig.pose.bones[bone].matrix

    def put(self, rig, bone, matrix):
        rig.pose.bones[bone].matrix = rig.matrix_world.inverted() @ matrix
        bpy.context.view_layer.update()

    def turn(self, rig, bone, rotation, move=Vector()):
        """Turn a bone in scene axes about its joint, on top of what its parent does."""
        now = self.world(rig, bone)
        spot = now.to_translation()
        self.put(rig, bone, Matrix.Translation(spot + move) @ rotation.to_4x4() @ Matrix.Translation(-spot) @ now)

    def limb(self, rig, upper, lower, target, hint):
        """Two bones to a point, bending toward hint. Returns how far out of reach it was."""
        a, b = rig.data.bones[upper], rig.data.bones[lower]
        start = self.world(rig, upper).to_translation()
        long_a, long_b = (b.head_local - a.head_local).length, (b.tail_local - b.head_local).length
        line = target - start
        far = min(max(line.length, abs(long_a - long_b) + .01), long_a + long_b - .01)
        missed = abs(line.length - far)
        ahead = line.normalized()
        side = (hint - ahead * hint.dot(ahead)).normalized()
        share = (long_a ** 2 - long_b ** 2 + far ** 2) / (2 * far)
        elbow = start + ahead * share + side * max(0, long_a ** 2 - share ** 2) ** .5
        for bone, end in ((upper, elbow), (lower, start + ahead * far)):
            now = self.world(rig, bone)
            spot = now.to_translation()
            swing = (now.to_3x3() @ Vector((0, 1, 0))).rotation_difference(end - spot).to_matrix().to_4x4()
            self.put(rig, bone, Matrix.Translation(spot) @ swing @ Matrix.Translation(-spot) @ now)
        return missed

    def pose(self, key):
        missed = self.place(key)
        if key.get('lying'):
            move, turned = key['barrel']
            low = min(p.z for points, _ in self.surfaces()[:2] for p in points)
            missed = self.place({**key, 'barrel': [(move[0], move[1], move[2] - low), turned]})
        return missed

    def place(self, key):
        for rig in (self.boar, self.man):
            for b in rig.pose.bones:
                b.matrix_basis = Matrix()
        bpy.context.view_layer.update()
        missed, boar, man = {}, self.boar, self.man
        move, turned = key.get('barrel', [(0, 0, 0), (0, 0, 0)])
        self.turn(boar, 'barrel', angles(*turned), scene(move))
        self.turn(boar, 'head', angles(*key.get('head', (0, 0, 0))))
        self.turn(boar, 'tail', angles(*key.get('tail', (0, 0, 0))))
        for leg in LEGS:
            step, toe = key.get('hooves', {}).get(leg, [(0, 0, 0), 0])
            rest = self.rest(boar, f'hoof_{leg}')
            tip = Vector(boar.data.bones[f'hoof_{leg}'].tail_local)
            tip.z = 0
            placed = Matrix.Translation(tip + scene(step)) @ angles(toe).to_4x4() @ Matrix.Translation(-tip) @ rest
            # The hoof rolls on whichever edge is lowest.
            placed.translation.z += step[2] - min((placed @ rest.inverted() @ v).z for v in self.soles[leg])
            if key.get('lying'):
                placed = self.world(boar, 'barrel') @ self.rest(boar, 'barrel').inverted() @ placed
            bend = Vector((0, -1, .0)) if leg.startswith('fore') else Vector((0, 1, 0))
            missed[leg] = self.limb(boar, f'thigh_{leg}', f'shin_{leg}', placed.to_translation(), bend)
            placed.translation = self.world(boar, f'shin_{leg}') @ Vector((0, boar.data.bones[f'shin_{leg}'].length, 0))
            self.put(boar, f'hoof_{leg}', placed)
        # The boots hold on to the boar while the hips move.
        carried = self.world(boar, 'barrel') @ self.rest(boar, 'barrel').inverted()
        move, turned = key.get('hips', [(0, 0, 0), (0, 0, 0)])
        self.turn(man, 'pelvis', angles(*turned), scene(move))
        for s in 'rl':
            boot = carried @ Matrix.Translation(scene(key.get('boots', {}).get(s, (0, 0, 0)))) @ self.rest(man, f'foot_{s}')
            missed[f'boot_{s}'] = self.limb(man, f'thigh_{s}', f'calf_{s}', boot.to_translation(), carried.to_3x3() @ Vector((-.5 if s == 'r' else .5, -1, .5)))
            self.put(man, f'foot_{s}', boot)
        lean = [a / 2 for a in key.get('chest', (0, 0, 0))]
        for bone in ('spine_01', 'spine_02'):
            self.turn(man, bone, angles(*lean))
        self.turn(man, 'head', angles(*key.get('rider_head', (0, 0, 0))))
        up = key.get('raise', (0, 0))
        self.turn(man, 'clavicle_r', angles(0, up[0], 0))
        self.turn(man, 'clavicle_l', angles(0, -up[1], 0))
        if 'hammer' in key:
            grip, shaft, hint, strike = (scene(v) for v in key['hammer'])
            missed['right'] = self.fist('r', self.world(man, 'upperarm_r').to_translation() + grip, hint, shaft, strike)
        if 'left' in key:
            at, hint = key['left']
            share = key.get('strap', int(at == 'strap'))  # 1 on the neck strap, 0 free, between while it lets go or takes hold
            free = self.world(man, 'upperarm_l').to_translation() + scene((0, 0, 0) if at == 'strap' else at), Vector((-.5, -.2, .8)), Vector((0, -1, -.2))
            # Handle lies along the strap, across the neck; the knuckles face forward and down.
            held = carried @ STRAP, carried.to_3x3() @ Vector((-.93, 0, .36)), carried.to_3x3() @ Vector((0, -1, -.35))
            spot, shaft, strike = (a.lerp(b, share) for a, b in zip(free, held))
            missed['left'] = self.fist('l', spot, scene(hint), shaft, strike)
            self.put(boar, 'grip', Matrix.Translation(spot))
        return {k: round(v, 1) for k, v in missed.items() if v > .3}

    def fist(self, side, spot, hint, shaft, strike):
        """Place the fist center, thumb end of the grip along shaft and knuckles along strike, then bring the arm to it."""
        man = self.man
        hand = self.rest(man, f'hand_{side}')
        out = Vector((-1, 0, 0)) if side == 'r' else Vector((1, 0, 0))
        center = Vector((-70.5, 14, 143)) if side == 'r' else Vector((70.5, -12.7, 143))

        def frame(x, z):
            z = z.normalized()
            x = (x - z * x.dot(z)).normalized()
            return Matrix((x, z.cross(x), z)).transposed()

        rotation = frame(strike, shaft) @ frame(out, Vector((0, 0, 1))).transposed()
        placed = Matrix.Translation(spot) @ rotation.to_4x4() @ Matrix.Translation(-center) @ hand
        missed = self.limb(man, f'upperarm_{side}', f'lowerarm_{side}', placed.to_translation(), hint)
        arm = self.world(man, f'lowerarm_{side}')
        wrist = arm @ Vector((0, man.data.bones[f'lowerarm_{side}'].length, 0))
        # Half of the wrist's roll goes to the forearm, so the cuff does not wring.
        roll = (rotation @ (hand.to_3x3() @ Vector((0, 0, 1))))
        axis = (arm.to_3x3() @ Vector((0, 1, 0))).normalized()
        now = arm.to_3x3() @ (self.rest(man, f'lowerarm_{side}').to_3x3().transposed() @ hand.to_3x3() @ Vector((0, 0, 1)))
        a, b = (v - axis * v.dot(axis) for v in (now, roll))
        if a.length > .1 and b.length > .1:
            angle = a.angle(b) * (1 if axis.dot(a.cross(b)) > 0 else -1)
            self.put(man, f'lowerarm_{side}', Matrix.Translation(arm.to_translation()) @ Matrix.Rotation(angle * .5, 4, axis) @ Matrix.Translation(-arm.to_translation()) @ arm)
        placed.translation = wrist
        self.put(man, f'hand_{side}', placed)
        return missed

    def surfaces(self):
        graph, found = bpy.context.evaluated_depsgraph_get(), []
        for obj in self.objects:
            mesh = obj.evaluated_get(graph).data
            found.append(([obj.matrix_world @ v.co for v in mesh.vertices], [tuple(p.vertices) for p in mesh.polygons]))
        return found

    def measure(self):
        """Floor under each hoof, and what the hammer passes through other than the hand that holds it."""
        found, result = self.surfaces(), {}
        result['lowest_cm'] = round(min(p.z for points, _ in found for p in points), 1)
        groups = [g.name for g in self.objects[0].vertex_groups]
        owner = [groups[max(v.groups, key=lambda g: g.weight).group] for v in self.objects[0].data.vertices]
        result['hooves_cm'] = {leg: round(min(p.z for p, o in zip(found[0][0], owner) if o == f'hoof_{leg}'), 1) for leg in LEGS}
        names = [g.name for g in self.objects[1].vertex_groups]
        holds = {v.index for v in self.objects[1].data.vertices if any(names[g.group] == 'hand_r' and g.weight > .3 for g in v.groups)}
        weapon = BVHTree.FromPolygons(*found[2])
        meets, self.touching = {}, 0
        for who, (points, faces) in zip(('boar', 'rider'), found[:2]):
            kept = [f for f in faces if who == 'boar' or not holds & set(f)]
            body, label = self.objects[who == 'rider'], [g.name for g in self.objects[who == 'rider'].vertex_groups]
            self.touching += len(weapon.overlap(BVHTree.FromPolygons(points, kept)))
            for bone in sorted({label[max(body.data.vertices[kept[f][0]].groups, key=lambda g: g.weight).group] for _, f in weapon.overlap(BVHTree.FromPolygons(points, kept))}):
                meets.setdefault(who, []).append(bone)
        result['hammer_meets'] = meets
        return result


def studio(size=520):
    s = bpy.context.scene
    camera = bpy.data.objects.new('View', bpy.data.cameras.new('View'))
    s.collection.objects.link(camera)
    s.camera, camera.data.clip_end, camera.data.type, camera.data.ortho_scale = camera, 5000, 'ORTHO', 330
    s.render.engine, s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = 'BLENDER_WORKBENCH', size, size, 100
    shade = s.display.shading
    shade.light, shade.color_type, shade.show_shadows, shade.show_cavity, shade.background_type = 'STUDIO', 'TEXTURE', True, True, 'WORLD'
    shade.show_specular_highlight = False
    s.world = s.world or bpy.data.worlds.new('Studio')
    s.world.color, s.view_settings.view_transform, s.view_settings.exposure = (.75, .75, .75), 'Standard', 1.3
    mesh = bpy.data.meshes.new('Floor')
    mesh.from_pydata([(-500, -500, 0), (500, -500, 0), (500, 500, 0), (-500, 500, 0)], [], [(0, 1, 2, 3)])
    s.collection.objects.link(bpy.data.objects.new('Floor', mesh))
    return camera


def shoot(camera, spot, path, target=(0, 0, 115), scale=330):
    camera.location, camera.data.ortho_scale = spot, scale
    camera.rotation_euler = (Vector(target) - spot).to_track_quat('-Z', 'Y').to_euler()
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
    wide = max(sum(p.shape[1] for p in r) for r in rows)
    rows = [np.pad(np.hstack(r), ((0, 0), (0, wide - sum(p.shape[1] for p in r)), (0, 0)), constant_values=1) for r in rows]
    grid = np.vstack(rows[::-1])
    image = bpy.data.images.new('sheet', grid.shape[1], grid.shape[0])
    image.pixels.foreach_set(grid.ravel())
    image.filepath_raw, image.file_format = str(path), 'PNG'
    image.save()
    bpy.data.images.remove(image)


def main(keys_path, out, *only):
    out = Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    pair, camera, report = Pair(), studio(), {}
    for action, poses in json.loads(Path(keys_path).read_text()).items():
        if only and action not in only:
            continue
        rows = {v: [] for v in VIEWS}
        for name, key in poses.items():
            missed = pair.pose(key)
            report[f'{action}: {name}'] = found = {'out_of_reach_cm': missed, **pair.measure()}
            print('POSE', action, '|', name, json.dumps(found))
            for v, spot in VIEWS.items():
                rows[v].append(shoot(camera, spot, out / f'{action}_{name.replace(" ", "_")}_{v}.png'))
        save(out / f'{action}.png', list(rows.values()))
    (out / 'poses.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
