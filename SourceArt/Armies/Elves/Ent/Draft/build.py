"""Stage 3: scale the supplied Ent to 400 cm, add its skeleton and weights. Writes Ent.blend beside this file.

Blender -b Draft/Meshy.blend --python-exit-code 1 -P Draft/build.py
"""
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
HEIGHT = 400

# Joints in cm, facing -Y. The right side is listed; the left is its mirror.
CENTER = {
    'root': (None, (0, 0, 0), (0, 0, 25)), 'pelvis': ('root', (0, 5, 160), (0, 5, 188)), 'spine_01': ('pelvis', (0, 5, 188), (0, 6, 236)),
    'spine_02': ('spine_01', (0, 6, 236), (0, 2, 288)), 'neck_01': ('spine_02', (0, 2, 288), (0, -14, 300)), 'head': ('neck_01', (0, -14, 300), (0, -22, 345)),
    'crown': ('head', (0, -22, 345), (0, -12, 392)),
}
SIDE = {
    'bough': ('spine_02', (-22, 16, 296), (-112, 14, 346)),
    'clavicle': ('spine_02', (-20, 18, 276), (-74, 20, 270)), 'upperarm': ('clavicle', (-74, 20, 270), (-112, 24, 224)),
    'lowerarm': ('upperarm', (-112, 24, 224), (-153, 13, 172)), 'hand': ('lowerarm', (-153, 13, 172), (-178, 8, 134)),
    'thigh': ('pelvis', (-38, 6, 164), (-50, -1, 97)), 'calf': ('thigh', (-50, -1, 97), (-65, 12, 42)), 'foot': ('calf', (-65, 12, 42), (-78, -48, 6)),
}
# Base, middle joint and tip of every digit of the right hand.
DIGITS = {
    'thumb': ((-166, 2, 170), (-197, -11, 167), (-234, -12, 163)), 'index': ((-198, 7, 142), (-216, 8, 126), (-236, 8, 109)),
    'middle': ((-185, 8, 127), (-200, 8, 105), (-214, 8, 82)), 'ring': ((-167, 8, 121), (-174, 8, 98), (-183, 8, 72)), 'pinky': ((-149, 8, 119), (-145, 8, 99), (-143, 8, 78)),
}
for digit, (base, joint, tip) in DIGITS.items():
    SIDE[f'{digit}_01'] = ('hand', base, joint)
    SIDE[f'{digit}_02'] = (f'{digit}_01', joint, tip)


def mirrored(p):
    return (-p[0], *p[1:])


JOINTS = dict(CENTER)
for bone, (parent, head, tail) in SIDE.items():
    for s, place in (('r', tuple), ('l', mirrored)):
        JOINTS[f'{bone}_{s}'] = (parent if parent in CENTER else f'{parent}_{s}', place(head), place(tail))


def ramp(x, low, high):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def cut_fingers(mesh):
    """Meshy's fingers have one long face from knuckle to tip. Add edges beside each joint so they can bend; the surface does not move."""
    work = bmesh.new()
    work.from_mesh(mesh)
    for s in (1, -1):
        for base, joint, tip in DIGITS.values():
            a, b, c = (Vector((p[0] * s, *p[1:])) for p in (base, joint, tip))
            for spot, along in ((a.lerp(b, .25), b - a), (a.lerp(b, .8), c - a), (b.lerp(c, .2), c - a)):
                near = [f for f in work.faces if min((f.calc_center_median() - a.lerp(c, t / 8)).length for t in range(2, 9)) < 13]
                geom = list({e for f in near for e in f.edges} | {v for f in near for v in f.verts}) + near
                bmesh.ops.bisect_plane(work, geom=geom, plane_co=spot, plane_no=along.normalized(), dist=.3)
    bmesh.ops.triangulate(work, faces=[f for f in work.faces if len(f.verts) > 3])
    work.to_mesh(mesh)
    work.free()


def face_colors(mesh):
    """Mean texture color of every face, linear."""
    nodes = mesh.materials[0].node_tree.nodes
    image = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED').inputs['Base Color'].links[0].from_node.image
    wide, high = image.size
    grid = np.empty(wide * high * 4, np.float32)
    image.pixels.foreach_get(grid)
    grid = grid.reshape(high, wide, 4)[..., :3]
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.data.foreach_get('uv', uv)
    corners = uv.reshape(-1, 3, 2)  # every face is a triangle
    shares = np.array([(a, b, 6 - a - b) for a in range(1, 5) for b in range(1, 6 - a)]) / 6
    spots = np.einsum('sc,fcx->fsx', shares, corners) % 1
    color = grid[(spots[..., 1] * (high - 1)).astype(int), (spots[..., 0] * (wide - 1)).astype(int)].mean(1)
    return np.where(color <= .04045, color / 12.92, ((color + .055) / 1.055) ** 2.4)


def clumps(mesh, green):
    """Connected groups of leaf faces, as sets of vertices."""
    at, groups, seen = {}, [], set()
    for p in mesh.polygons:
        if green[p.index]:
            for v in p.vertices:
                at.setdefault(v, []).append(p.index)
    for start in np.flatnonzero(green):
        if start in seen:
            continue
        seen.add(start)
        todo, points = [start], set()
        while todo:
            for v in mesh.polygons[todo.pop()].vertices:
                points.add(v)
                for f in at[v]:
                    if f not in seen:
                        seen.add(f)
                        todo.append(f)
        if len(points) > 12:
            groups.append(sorted(points))
    return groups


def armature():
    rig = bpy.data.objects.new('Ent', bpy.data.armatures.new('Ent'))
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    for bone, (parent, head, tail) in JOINTS.items():
        b = rig.data.edit_bones.new(bone)
        b.head, b.tail = head, tail
        b.align_roll(Vector((0, -1, 0)) if abs((Vector(tail) - Vector(head)).normalized().y) < .8 else Vector((0, 0, 1)))
        if parent:
            b.parent = rig.data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    return rig


def weigh(obj, rig, leaves):
    """Blender's automatic weights, then rules for what must not bend: feet, face, crown and leaves."""
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = rig
    rig.data.bones['root'].use_deform = False
    bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    rig.data.bones['root'].use_deform = True
    mesh = obj.data
    names = [g.name for g in obj.vertex_groups]
    spot = {n: i for i, n in enumerate(names)}
    table = np.zeros((len(mesh.vertices), len(names)))
    for v in mesh.vertices:
        for g in v.groups:
            table[v.index, g.group] = g.weight
    bare = table.sum(1) < .01
    print('NO AUTOMATIC WEIGHT', int(bare.sum()))
    assert bare.mean() < .02
    p = np.array([v.co for v in mesh.vertices])
    x, y, z = p.T
    wide = abs(x)

    def give(bones, share):
        """Move this share of every vertex to the given bones."""
        nonlocal table
        target = np.zeros_like(table)
        for bone, part in bones.items():
            target[:, spot[bone]] = part
        table = table * (1 - share[:, None]) + target * share[:, None]

    # Weights never cross the body: each limb moves only its own side.
    for i, n in enumerate(names):
        if n.endswith(('_r', '_l')) and not n.startswith(('clavicle', 'bough')):
            table[:, i] *= ramp(x * (-1 if n.endswith('_r') else 1), -6, 6)
    table[bare, spot['spine_02']] = 1
    table /= table.sum(1, keepdims=True)
    face = ramp(-y, 32, 44) * (1 - ramp(wide, 38, 48)) * ramp(z, 158, 166) * (1 - ramp(z, 300, 312))
    brow = ramp(-y, -12, 8) * (1 - ramp(wide, 32, 46)) * ramp(z, 296, 314)
    give({'head': 1}, np.maximum(face, brow))
    for s, sign in (('r', -1), ('l', 1)):
        give({f'foot_{s}': 1}, (1 - ramp(z, 24, 50)) * (x * sign > 0) * (wide < 158))
        outer = ramp(x * sign, 34, 70) * ramp(z, 306, 318)
        give({f'bough_{s}': 1}, outer)
    for group in leaves:  # a clump of leaves stays stiff and rides on what it grows from
        center = p[group].mean(0)
        s = 'r' if center[0] < 0 else 'l'
        table[group] = 0
        if center[2] > 320:
            rides = {'crown': 1} if abs(center[0]) < 30 else {f'bough_{s}': 1}
        elif center[2] > 250:
            rides = {f'clavicle_{s}': .45, f'upperarm_{s}': .55}
        elif abs(center[0]) > 100:
            rides = {f'lowerarm_{s}': .8, f'upperarm_{s}': .2}
        elif center[2] > 145:
            rides = {'pelvis': .5, f'thigh_{s}': .5}
        elif abs(center[0]) < 20:
            rides = {'pelvis': 1}
        else:
            rides = {f'calf_{s}': .6, f'foot_{s}': .4}
        for bone, part in rides.items():
            table[group, spot[bone]] = part
    firm = np.zeros(len(p), bool)
    firm[[v for g in leaves for v in g]] = True
    firm |= (z < 20) & (wide < 158)
    near = [[] for _ in p]
    for e in mesh.edges:
        a, b = e.vertices
        near[a].append(b)
        near[b].append(a)
    for _ in range(2):  # even out the seams between rules
        even = np.array([table[n].mean(0) for n in near])
        table = np.where(firm[:, None], table, table * .6 + even * .4)
    for row in table:
        row[np.argsort(row)[:-4]] = 0
        row[row < .02] = 0
        row /= row.sum()
    obj.vertex_groups.clear()
    for i, n in enumerate(names):
        used = np.flatnonzero(table[:, i])
        if len(used):
            group = obj.vertex_groups.new(name=n)
            for v in used:
                group.add([int(v)], float(table[v, i]), 'REPLACE')


def main():
    scene = bpy.context.scene
    scene.unit_settings.system, scene.unit_settings.scale_length, scene.render.fps = 'METRIC', .01, 30
    obj = bpy.data.objects['Mesh_0']
    mesh = obj.data
    low, high = min(v.co.z for v in mesh.vertices), max(v.co.z for v in mesh.vertices)
    size = HEIGHT / (high - low)
    mesh.transform(Matrix.Scale(size, 4) @ Matrix.Translation((0, 0, -low)))
    before = len(mesh.polygons)
    cut_fingers(mesh)
    obj.name = mesh.name = 'Ent_Body_LOD0'
    level = bpy.data.collections.new('LOD0')
    scene.collection.children.link(level)
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    level.objects.link(obj)
    colors = face_colors(mesh)
    layer = mesh.color_attributes.new('Color', 'BYTE_COLOR', 'CORNER')
    for p in mesh.polygons:
        for i in p.loop_indices:
            layer.data[i].color = (*colors[p.index], 0)
    weigh(obj, armature(), clumps(mesh, colors[:, 1] > colors[:, 0] * .9))
    edges = {}
    for p in mesh.polygons:
        for k in p.edge_keys:
            edges[k] = edges.get(k, 0) + 1
    print('TRIANGLES', before, '->', len(mesh.polygons), '| edges not shared by two faces', sum(n != 2 for n in edges.values()), '| bones', len(JOINTS))
    bpy.ops.wm.save_as_mainfile(filepath=str(HERE / 'Ent.blend'), compress=True)


if __name__ == '__main__':
    main()
