"""Stage 3: turn the fused Meshy figure into a rider, a boar and a hammer on two fitted skeletons. Writes Boar_Rider.blend beside this file.

Blender -b Rebuild/Meshy.blend --python-exit-code 1 -P Rebuild/build.py
"""
import sys
from math import cos, radians, sin
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
import split

# Joints in cm in the scene, facing -Y. Names are those of the current Boar Rider, so the game finds the same bones.
BOAR = {
    'root': (None, (0, 0, 0), (0, 0, 15)), 'barrel': ('root', (0, 30, 74), (0, -28, 74)), 'seat': ('barrel', (0, 28, 106), (0, 28, 116)),
    'head': ('barrel', (0, -34, 82), (0, -88, 66)), 'jaw': ('head', (0, -58, 56), (0, -84, 50)), 'tail': ('barrel', (0, 78, 94), (0, 106, 70)),
    'thigh_fore_r': ('barrel', (-30, -18, 76), (-29.5, -24, 38)), 'shin_fore_r': ('thigh_fore_r', (-29.5, -24, 38), (-31, -25, 18)), 'hoof_fore_r': ('shin_fore_r', (-31, -25, 18), (-32, -38, 3)),
    'thigh_fore_l': ('barrel', (33, -7, 76), (33.5, -13, 38)), 'shin_fore_l': ('thigh_fore_l', (33.5, -13, 38), (35, -14, 18)), 'hoof_fore_l': ('shin_fore_l', (35, -14, 18), (36, -28, 3)),
    'thigh_hind_r': ('barrel', (-26, 54, 76), (-26, 80, 36)), 'shin_hind_r': ('thigh_hind_r', (-26, 80, 36), (-27, 77, 18)), 'hoof_hind_r': ('shin_hind_r', (-27, 77, 18), (-28, 64, 3)),
    'thigh_hind_l': ('barrel', (26, 54, 76), (26, 80, 36)), 'shin_hind_l': ('thigh_hind_l', (26, 80, 36), (27, 77, 18)), 'hoof_hind_l': ('shin_hind_l', (27, 77, 18), (28, 64, 3)),
    'grip': ('root', (20, -8, 122), (20, -8, 127)),
}
RIDER = {
    'root': (None, (0, 28, 60), (0, 28, 75)), 'pelvis': ('root', (0, 28, 116), (0, 28, 131)), 'spine_01': ('pelvis', (0, 28, 131), (0, 29, 147)), 'spine_02': ('spine_01', (0, 29, 147), (0, 31, 171)),
    'neck_01': ('spine_02', (0, 31, 171), (0, 30, 180)), 'head': ('neck_01', (0, 30, 180), (0, 30, 216)),
    'clavicle_r': ('spine_02', (-6, 33, 166), (-29, 34, 160)), 'upperarm_r': ('clavicle_r', (-29, 34, 160), (-45, 32, 144.5)), 'lowerarm_r': ('upperarm_r', (-45, 32, 144.5), (-61, 26, 143)), 'hand_r': ('lowerarm_r', (-61, 26, 143), (-76, 24, 143)),
    'axe_r': ('hand_r', (-70.5, 14, 143), (-70.5, 14, 169)),
    'clavicle_l': ('spine_02', (6, 31, 166), (28, 27, 160)), 'upperarm_l': ('clavicle_l', (28, 27, 160), (43, 15, 145)), 'lowerarm_l': ('upperarm_l', (43, 15, 145), (60, 1, 143)), 'hand_l': ('lowerarm_l', (60, 1, 143), (75, -4, 143)),
    'thigh_r': ('pelvis', (-15, 26, 118), (-38, 2, 110)), 'calf_r': ('thigh_r', (-38, 2, 110), (-46, 8, 88)), 'foot_r': ('calf_r', (-46, 8, 88), (-52, -18, 78)),
    'thigh_l': ('pelvis', (15, 26, 118), (39, 2, 110)), 'calf_l': ('thigh_l', (39, 2, 110), (47, 8, 89)), 'foot_l': ('calf_l', (47, 8, 89), (53, -18, 80)),
}
# Digits of the right hand: base, tip, slot up the handle, start and end angle around it. The left hand is the same, mirrored and moved by LEFT.
DIGITS = [
    ((-72.5, 24.5, 152), (-79.5, 24, 161), 152.5, 45, 205), ((-76.5, 25.5, 147), (-87.2, 22.5, 150.7), 146, 45, 210),
    ((-76.8, 25.2, 139.7), (-88.6, 22.3, 139), 139.3, 45, 210), ((-74.8, 25, 132.7), (-84, 22.5, 129.8), 132.6, 45, 205),
    ((-66.5, 23.5, 154.5), (-66, 23.5, 164), 158.5, -40, -150),
]
LEFT = -28.5
GRIP = Vector((-70.5, 14, 143))  # center of the right fist
GRIP_ON_HANDLE = 55              # height of the fist on the hammer as Meshy made it, 28 cm above the pommel's end
HANDLE, REIN = 5.4, 3.6          # cm, radius each fist closes around


def close_fist(mesh, side):
    """Bend the spread fingers around a rod across the palm, adding two cuts per finger so they can bend."""
    flip = Matrix.Diagonal((1 if side == 'r' else -1, 1, 1, 1)) @ Matrix.Translation((0, 0 if side == 'r' else -LEFT, 0))
    rod, middle = (HANDLE if side == 'r' else REIN), Vector((GRIP.x, 19.4 - (HANDLE if side == 'r' else REIN), 0))
    work = bmesh.new()
    work.from_mesh(mesh)
    work.transform(flip)
    digits = [(Vector(b), Vector(t) - Vector(b), z, a, e) for b, t, z, a, e in DIGITS]

    def digit(p):
        """Nearest digit and how far along it the point is."""
        found = []
        for i, (base, along, *_) in enumerate(digits):
            share = (p - base).dot(along) / along.length_squared
            found.append(((p - base - along * min(max(share, 0), 1)).length, i, share))
        return min(found)

    for i, (base, along, *_) in enumerate(digits):
        for cut in (.3, .65):
            faces = [f for f in work.faces if (c := digit(f.calc_center_median())) and c[1] == i and c[0] < 7.5 and f.calc_center_median().x < -60]
            geom = list({e for f in faces for e in f.edges} | {v for f in faces for v in f.verts}) + faces
            bmesh.ops.bisect_plane(work, geom=geom, plane_co=base + along * cut, plane_no=along)
    bmesh.ops.triangulate(work, faces=[f for f in work.faces if len(f.verts) > 3])
    moved = {}
    for v in work.verts:
        if v.co.x > -60:
            continue
        far, i, share = digit(v.co)
        if share <= .04 or far > 7.5:
            continue
        base, along, slot, start, end = digits[i]
        ahead, palm = along.normalized(), Vector((0, -1, 0))
        palm = (palm - ahead * palm.dot(ahead)).normalized()
        across, rest = ahead.cross(palm), v.co - base - along * share
        share = min(share, 1.05)
        angle, radius = radians(start + (end - start) * share), rod + 3.4 - max(-3.4, min(3.4, rest.dot(palm) * .9))
        new = Vector((middle.x - sin(angle) * radius, middle.y + cos(angle) * radius, slot + (rest.dot(across) * .82) * (1 if i < 4 else -1)))
        ease = min(1, share / .25)
        moved[v] = v.co.lerp(new, ease * ease * (3 - 2 * ease))
    for v, p in moved.items():
        v.co = p
    work.transform(flip.inverted())
    work.to_mesh(mesh)
    work.free()


def tidy(mesh, owner):
    """True for rider faces. Scraps cut off from the main piece of their side go to the other side."""
    rider = np.array([o in split.RIDER for o in owner])
    edges = {}
    for p in mesh.polygons:
        for k in p.edge_keys:
            edges.setdefault(k, []).append(p.index)
    near = [[] for _ in rider]
    for a, b in (f for f in edges.values() if len(f) == 2):
        near[a].append(b)
        near[b].append(a)
    for _ in range(3):
        seen = np.zeros(len(rider), bool)
        for side in (True, False):
            groups = []
            for i in np.flatnonzero(rider == side):
                if seen[i]:
                    continue
                todo, group = [i], [i]
                seen[i] = True
                while todo:
                    for j in near[todo.pop()]:
                        if not seen[j] and rider[j] == side:
                            seen[j] = True
                            todo.append(j)
                            group.append(j)
                groups.append(group)
            for group in sorted(groups, key=len)[:-1]:
                rider[group] = not side
    return rider


def rings(work):
    """Open edges as closed rings of points, wound to match the faces around them. A ring that touches itself is cut into simple ones."""
    after = {}
    for edge in work.edges:
        if len(edge.link_faces) == 1:
            loop = edge.link_loops[0]
            after.setdefault(loop.link_loop_next.vert, []).append(loop.vert)
    found = []
    while after:
        path = [next(iter(after))]
        while path:
            v = path[-1]
            if v not in after:
                break
            new = after[v].pop()
            if not after[v]:
                del after[v]
            if new in path:
                start = path.index(new)
                found.append(path[start:])
                path = path[:start + 1] if new in after else path[:start + 1][:0] if start == 0 else path[:start + 1]
            else:
                path.append(new)
    return [r for r in found if len(r) > 2]


def level_soles(mesh, owner):
    """Meshy left the soles up to 2 cm off the floor. Stretch each leg, less and less up to 60 cm, until its hoof stands on it."""
    points = [v for v in mesh.vertices if owner[v.index] == 'boar']
    for right in (True, False):
        for fore in (True, False):
            leg = [v for v in points if (v.co.x < 0) == right and (v.co.y < 24) == fore and v.co.z < 60 and abs(v.co.x) > 10 and v.co.y > -45]
            sole = [v for v in leg if v.co.z < 4]
            drop = max(v.co.z for v in sole)
            for v in leg:
                v.co.z = 0 if v in sole else v.co.z - drop * (1 - v.co.z / 60)


def take(source, name, keep, cap_spot):
    """Copy the chosen faces to a new object and close the cut. The cap takes the color found at cap_spot."""
    mesh = source.data.copy()
    mesh.name = name
    work = bmesh.new()
    work.from_mesh(mesh)
    work.faces.ensure_lookup_table()
    bmesh.ops.delete(work, geom=[f for f in work.faces if not keep[f.index]], context='FACES')
    uv = work.loops.layers.uv.active
    tint = min(work.faces, key=lambda f: (f.calc_center_median() - Vector(cap_spot)).length)
    color = sum((l[uv].uv for l in tint.loops), Vector((0, 0))) / len(tint.loops)
    caps = bmesh.ops.poke(work, faces=[work.faces.new(ring) for ring in rings(work)])['faces']
    for f in caps:
        f.smooth = False
        for loop in f.loops:
            loop[uv].uv = color
    bmesh.ops.recalc_face_normals(work, faces=work.faces)
    print('CUT', name, 'faces', len(work.faces), 'caps', len(caps), 'open edges', sum(len(e.link_faces) != 2 for e in work.edges))
    work.to_mesh(mesh)
    work.free()
    obj = bpy.data.objects.new(name, mesh)
    return obj


def armature(name, joints):
    rig = bpy.data.objects.new(name, bpy.data.armatures.new(name))
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for bone, (parent, head, tail) in joints.items():
        b = rig.data.edit_bones.new(bone)
        b.head, b.tail = head, tail
        b.align_roll(Vector((0, 0, 1)) if abs((Vector(tail) - Vector(head)).normalized().z) < .8 else Vector((0, -1, 0)))
        if parent:
            b.parent = rig.data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.select_set(False)
    return rig


def along(p, joints, bone):
    a, b = Vector(joints[bone][1]), Vector(joints[bone][2])
    return (p - a).dot(b - a) / (b - a).length_squared


def ramp(x, low, high):
    t = min(1, max(0, (x - low) / (high - low)))
    return t * t * (3 - 2 * t)


def chain(p, joints, bones, soft):
    """Share a point between the bones of a limb. soft is the half width of each blend as a share of the next bone."""
    weights, left = {}, 1.
    for bone, after in zip(bones, bones[1:]):
        w = ramp(along(p, joints, after), -soft, soft)
        weights[bone] = left * (1 - w)
        left *= w
    weights[bones[-1]] = left
    return weights


def mix(a, b, share):
    return {k: a.get(k, 0) * (1 - share) + b.get(k, 0) * share for k in {*a, *b}}


def rider_weights(p, owner):
    side = 'r' if p.x < 0 else 'l'
    trunk = {'pelvis': 1 - ramp(p.z, 128, 137), 'spine_01': ramp(p.z, 128, 137) * (1 - ramp(p.z, 143, 153)), 'spine_02': ramp(p.z, 143, 153)}
    arm = chain(p, RIDER, [f'{b}_{side}' for b in ('clavicle', 'upperarm', 'lowerarm', 'hand')], .22)
    if owner in ('helmet', 'head', 'beard'):
        return {'head': 1}
    if owner == 'skirt':
        return {'pelvis': 1}
    if owner == 'belt':
        return {'pelvis': .35, 'spine_01': .65}
    if owner == 'torso':
        return mix(mix(trunk, {'neck_01': 1}, ramp(p.z, 168, 176)), {f'upperarm_{side}': 1}, ramp(abs(p.x), 26, 40))
    if owner.startswith('pauldron'):
        return {f'clavicle_{side}': .6, f'upperarm_{side}': .4}
    if owner.startswith('arm'):
        return arm
    if owner.startswith('hand'):
        w = ramp(along(p, RIDER, f'hand_{side}'), -.3, .15)
        return {f'lowerarm_{side}': 1 - w, f'hand_{side}': w}
    return chain(p, RIDER, [f'{b}_{side}' for b in ('thigh', 'calf', 'foot')], .25)


def boar_weights(p, owner):
    side, end = 'r' if p.x < 0 else 'l', 'fore' if p.y < 24 else 'hind'
    if owner == 'cloth':
        return {'barrel': 1}
    trunk = mix({'barrel': 1}, {'head': 1}, ramp(-p.y, 24, 50))
    if owner == 'strap':
        return trunk
    if p.y > 74 and p.z > 62 + (p.y - 74) * .1 and abs(p.x) < 15:
        return mix({'barrel': 1}, {'tail': 1}, ramp(p.y, 78, 88))
    bones = [f'{b}_{end}_{side}' for b in ('thigh', 'shin', 'hoof')]
    limb, hip = chain(p, BOAR, bones, .28), Vector(BOAR[bones[0]][1])
    column = ramp(abs(p.x), 9, 17) * (1 - ramp(p.z, 48, 74))
    reach = (hip.y - 24, hip.y + 24) if end == 'fore' else (hip.y - 16, 110)
    column *= ramp(p.y, reach[0] - 8, reach[0] + 2) * (1 - ramp(p.y, reach[1] - 2, reach[1] + 8))
    return mix(trunk, limb, column)


def skin(obj, rig, weigh, owners, rounds):
    """Weights from the rules above, evened out with the neighbors so that fused pieces do not tear. Parts in FIRM keep theirs."""
    mesh, names = obj.data, [b.name for b in rig.data.bones]
    spot = {n: i for i, n in enumerate(names)}
    table = np.zeros((len(mesh.vertices), len(names)))
    for v in mesh.vertices:
        for bone, w in weigh(v.co, owners[v.index]).items():
            table[v.index, spot[bone]] = w
    near = [[] for _ in mesh.vertices]
    for e in mesh.edges:
        a, b = e.vertices
        near[a].append(b)
        near[b].append(a)
    firm = np.array([owners[i] in ('helmet', 'head', 'cloth') for i in range(len(table))])
    for v in mesh.vertices:  # a hoof does not bend
        if owners[v.index] == 'boar' and v.co.z < 11:
            table[v.index] = 0
            table[v.index, spot[f"hoof_{'fore' if v.co.y < 24 else 'hind'}_{'r' if v.co.x < 0 else 'l'}"]] = 1
            firm[v.index] = True
    for _ in range(rounds):
        even = np.array([table[n].mean(0) if n else table[i] for i, n in enumerate(near)])
        table = np.where(firm[:, None], table, table * .5 + even * .5)
    for row in table:
        row[np.argsort(row)[:-4]] = 0
        row[row < .02] = 0
        row /= row.sum()
    for i, name in enumerate(names):
        used = np.flatnonzero(table[:, i])
        if len(used):
            group = obj.vertex_groups.new(name=name)
            for v in used:
                group.add([int(v)], float(table[v, i]), 'REPLACE')
    fix = obj.modifiers.new('Fixed diagonals', 'TRIANGULATE')
    fix.keep_custom_normals = True
    obj.modifiers.new('Skeleton', 'ARMATURE').object = rig


def nearest_owner(obj, mesh, owner):
    """Part of every vertex, taken from the nearest original face."""
    from mathutils.kdtree import KDTree
    tree = KDTree(len(mesh.polygons))
    for p in mesh.polygons:
        tree.insert(p.center, p.index)
    tree.balance()
    return [owner[tree.find(v.co)[1]] for v in obj.data.vertices]


def paint(obj):
    """The exporter needs a Color attribute. Alpha is how metallic the face is: none here, until the material is decided."""
    colors = split.face_colors(obj.data)
    layer = obj.data.color_attributes.new('Color', 'BYTE_COLOR', 'CORNER')
    for p in obj.data.polygons:
        for i in p.loop_indices:
            layer.data[i].color = (*colors[p.index], 0)


def main():
    scene = bpy.context.scene
    for obj in [o for o in bpy.data.objects if o.name != 'Mesh_0']:
        bpy.data.objects.remove(obj)
    scene.unit_settings.system, scene.unit_settings.scale_length, scene.render.fps = 'METRIC', .01, 30
    whole = split.source()
    mesh = whole.data
    for side in 'rl':
        close_fist(mesh, side)
    hammer_points = split.island(mesh, int(np.argmin([v.co.y for v in mesh.vertices])))
    hammer = np.array([p.vertices[0] in hammer_points for p in mesh.polygons])
    owner = split.parts(mesh, np.flatnonzero(hammer))
    owner = [o or 'boar' for o in owner]
    rider = tidy(mesh, owner) & ~hammer
    owner = [o if (o in split.RIDER) == bool(r) else ('skirt' if r else 'cloth') for o, r in zip(owner, rider)]
    touching = {v: owner[p.index] for p in mesh.polygons for v in p.vertices}
    level_soles(mesh, touching)
    level = bpy.data.collections.new('LOD0')
    scene.collection.children.link(level)
    objects = {
        'boar': take(whole, 'SK_Boar_LOD0', ~rider & ~hammer, (0, 20, 30)),
        'rider': take(whole, 'SK_Rider_LOD0', rider, (0, 58, 125)),
        'hammer': take(whole, 'Hammer_LOD0', hammer, (0, -98, 80)),
    }
    handle = [v.co for v in objects['hammer'].data.vertices]
    objects['hammer'].data.transform(Matrix.Translation(GRIP - Vector((0, (min(p.y for p in handle) + max(p.y for p in handle)) / 2, GRIP_ON_HANDLE))))
    mount, man = armature('Boar', BOAR), armature('Rider', RIDER)
    for key, rig, rule, rounds in (('boar', mount, boar_weights, 3), ('rider', man, rider_weights, 2)):
        obj = objects[key]
        skin(obj, rig, rule, nearest_owner(obj, mesh, owner), rounds)
    group = objects['hammer'].vertex_groups.new(name='axe_r')
    group.add(range(len(objects['hammer'].data.vertices)), 1, 'REPLACE')
    objects['hammer'].modifiers.new('Skeleton', 'ARMATURE').object = man
    for key, obj in objects.items():
        level.objects.link(obj)
        obj.parent = mount if key == 'boar' else man
        paint(obj)
    man.parent, man.parent_type, man.parent_bone = mount, 'BONE', 'seat'
    bpy.context.view_layer.update()
    man.matrix_world = Matrix.Identity(4)
    bpy.context.view_layer.update()
    bpy.data.objects.remove(whole)
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    print('TRIANGLES', {k: len(o.data.polygons) for k, o in objects.items()}, sum(len(o.data.polygons) for o in objects.values()))
    bpy.ops.wm.save_as_mainfile(filepath=str(HERE / 'Boar_Rider.blend'), compress=True)


if __name__ == '__main__':
    main()
