"""Stage 6: paint the vertex colors from Meshy's texture, make LOD1 to LOD3 and play every action on every level.

Blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/detail.py -- <output folder> [--save]

The game reads one color per face, so triangles are split where the paint changes within them. The shape does not change.
"""
import json
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
import pose

# Triangles of boar, rider and hammer together. Mounted ranges: 16-28k, 8-14k, 3.2-5.6k and 1.6-2.8k.
PAINTED = 18000, 9000, 3800, 2000
SHAPE = None, 5000, 2400, 1300  # what the shape is reduced to before splitting for paint
KEEP = {'SK_Boar': 1, 'SK_Rider': 1.15, 'Hammer': 2.5}  # the rider and the hammer outline stay longest
# The nine small triangles of a face cut in three, so a sample does not sit on an edge.
SAMPLES = np.array([(1 - (i + j + 2 * k) / 3, (i + k) / 3, (j + k) / 3) for k in (1 / 3, 2 / 3) for i in range(3) for j in range(3) if i + j < 3 - (k > .5)])
AROUND = [Vector((0, -1000, 150)), Vector((1000, 0, 150)), Vector((0, 1000, 200)), pose.VIEWS['game']]
PIXELS = (435, 220, 110)  # figure height at 1080 lines when the game changes to LOD1, LOD2 and LOD3
TALL = 221


def triangles(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


class Paint:
    """The texture of one close mesh, read at the nearest place on its surface."""

    def __init__(self, obj):
        mesh = obj.data
        image = next(n.image for n in mesh.materials[0].node_tree.nodes
                     if n.type == 'TEX_IMAGE' and any(l.to_socket.name == 'Base Color' for l in n.outputs['Color'].links))
        w, h = image.size
        pixels = np.empty(w * h * 4, np.float32)
        image.pixels.foreach_get(pixels)
        self.pixels = pixels.reshape(h, w, 4)[..., :3]  # as stored, which is sRGB
        uv = mesh.uv_layers.active.data
        self.faces = [(np.array([mesh.vertices[v].co for v in t.vertices]), np.array([uv[l].uv for l in t.loops])) for t in mesh.loop_triangles]
        self.tree = BVHTree.FromPolygons([v.co.copy() for v in mesh.vertices], [tuple(t.vertices) for t in mesh.loop_triangles])

    def at(self, points):
        h, w = self.pixels.shape[:2]
        found = np.empty((len(points), 3))
        for n, point in enumerate(points):
            spot, _, i, _ = self.tree.find_nearest(point)
            (a, b, c), uv = self.faces[i]
            u, v = np.linalg.lstsq(np.array((b - a, c - a)).T, np.array(spot) - a, rcond=None)[0]
            x, y = (uv[0] + u * (uv[1] - uv[0]) + v * (uv[2] - uv[0])) % 1
            found[n] = self.pixels[int(y * h) % h, int(x * w) % w]
        return found


def look(face, paint, seen):
    """Color of a face and how much paint one color would lose on it."""
    key = tuple(sorted(tuple(round(c, 3) for c in v.co) for v in face.verts))
    if key not in seen:
        corners = np.array([v.co for v in face.verts])
        found = paint.at(SAMPLES @ corners)
        color = np.median(found, 0)
        lost = np.abs(found - color).sum(1).mean()
        seen[key] = color, face.calc_area() * lost if lost > .04 and face.calc_area() > 1 else 0
    return seen[key]


def colored(objects, paints, most):
    """Split the longest edge of the faces that lose the most paint until the triangles run out, then color every face."""
    works, seen = [], [{} for _ in objects]
    for obj in objects:
        work = bmesh.new()
        work.from_mesh(obj.data)
        bmesh.ops.triangulate(work, faces=work.faces[:])
        works.append(work)
    while (room := most - sum(len(w.faces) for w in works)) > 20:
        worst = sorted(((lost, n, f) for n, w in enumerate(works) for f in w.faces if (lost := look(f, paints[n], seen[n])[1])), key=lambda x: -x[0])
        if not worst:
            break
        take = worst[:max(1, min(room // 3, len(worst) // 3 + 1))]
        for n, work in enumerate(works):
            edges = list({max(f.edges, key=lambda e: e.calc_length()) for _, m, f in take if m == n})
            if edges:
                bmesh.ops.subdivide_edges(work, edges=edges, cuts=1)
                bmesh.ops.triangulate(work, faces=[f for f in work.faces if len(f.verts) > 3])
    for obj, work, paint, known in zip(objects, works, paints, seen):
        colors = [look(f, paint, known)[0] for f in work.faces]
        work.to_mesh(obj.data)
        work.free()
        old = obj.data.color_attributes.get('Color')
        if old:
            obj.data.color_attributes.remove(old)
        layer = obj.data.color_attributes.new('Color', 'BYTE_COLOR', 'CORNER')
        obj.data.color_attributes.active_color = layer
        for face, color in zip(obj.data.polygons, colors):
            for i in face.loop_indices:
                layer.data[i].color_srgb = (*color, 0)  # alpha is how metallic the face is: none
        for v in obj.data.vertices:  # a split edge can collect more than four bones
            if len(v.groups) > 4:
                kept = sorted(((g.weight, g.group) for g in v.groups), reverse=True)
                for _, i in kept[4:]:
                    obj.vertex_groups[i].remove([v.index])
                for w, i in kept[:4]:
                    obj.vertex_groups[i].add([v.index], w / sum(w for w, _ in kept[:4]), 'REPLACE')


def reduced(obj, level, ratio):
    name = obj.name[:-1] + str(level)
    copy = obj.copy()
    copy.data = obj.data.copy()
    copy.modifiers.clear()
    bpy.context.scene.collection.objects.link(copy)
    modifier = copy.modifiers.new('Simplify', 'DECIMATE')
    modifier.use_collapse_triangulate, modifier.ratio = True, min(1, ratio * KEEP[obj.name[:-5]])
    graph = bpy.context.evaluated_depsgraph_get()
    mesh = bpy.data.meshes.new_from_object(copy.evaluated_get(graph), preserve_all_data_layers=True, depsgraph=graph)
    bpy.data.objects.remove(copy)
    made = obj.copy()
    made.name, made.data = name, mesh
    mesh.name = name
    where = bpy.data.collections.new(f'LOD{level}')
    if f'LOD{level}' != where.name:  # the collection is already there
        bpy.data.collections.remove(where)
        where = bpy.data.collections[f'LOD{level}']
    else:
        bpy.context.scene.collection.children.link(where)
    where.objects.link(made)
    return made


def show(*shown):
    """Hidden collections do not follow the skeleton, so a level must be visible to be measured."""
    for i in range(4):
        where = bpy.data.collections[f'LOD{i}']
        where.hide_viewport = where.hide_render = i not in shown
    bpy.context.view_layer.update()


def play(action, frame=None):
    for rig in ('Boar', 'Rider'):
        data, made = bpy.data.objects[rig].animation_data, bpy.data.actions[f'A_{rig}_{action}']
        data.action, data.action_slot = made, made.slots[0]
    if frame:
        bpy.context.scene.frame_set(frame)
    return made


def main(out, *flags):
    out = Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    rigs = [bpy.data.objects[n] for n in ('Boar', 'Rider')]
    for rig in rigs:
        rig.data.pose_position = 'REST'
        for track in rig.animation_data.nla_tracks:
            track.mute = True
    for obj in [o for o in bpy.data.objects if o.type == 'MESH' and o.name[-5:] in ('_LOD1', '_LOD2', '_LOD3')]:
        bpy.data.objects.remove(obj)
    close = [bpy.data.objects[n + '_LOD0'] for n in KEEP]
    for obj in close:
        obj.data.calc_loop_triangles()
    paints = [Paint(o) for o in close]
    colored(close, paints, PAINTED[0])
    levels = [close]
    for level in range(1, 4):
        ratio = SHAPE[level] / sum(map(triangles, close))
        levels.append([reduced(o, level, ratio) for o in close])
        colored(levels[-1], paints, PAINTED[level])
    for rig in rigs:
        rig.data.pose_position = 'POSE'

    names = sorted(a.name.removeprefix('A_Boar_') for a in bpy.data.actions if a.name.startswith('A_Boar_'))
    pair_report = {}
    pair = pose.Pair.__new__(pose.Pair)  # only its measuring; posing would clear the actions
    pair.boar, pair.man = rigs
    for level, objects in enumerate(levels):
        show(level)
        pair.objects = objects
        pair_report[f'LOD{level}'] = about = {'triangles': sum(map(triangles, objects)), 'meshes': {o.name: triangles(o) for o in objects}, 'actions': {}}
        for name in names:
            low, meets = 99, {}
            for frame in range(1, int(play(name).frame_range[1]) + 1):
                bpy.context.scene.frame_set(frame)
                now = pair.measure()
                low = min(low, now['lowest_cm'])
                if now['hammer_meets']:
                    meets[frame] = now['hammer_meets']
            about['actions'][name] = {'lowest_cm': low, 'hammer_meets': meets}
        print('LEVEL', level, json.dumps(about))
    (out / 'detail.json').write_text(json.dumps(pair_report, indent=1) + '\n')

    camera = pose.studio()
    shade = bpy.context.scene.display.shading
    shade.color_type = 'VERTEX'

    def draw(level, spot, name, frame, scale=330):
        show(level)
        play(name, frame)
        return pose.shoot(camera, spot, out / '_.png', scale=scale)

    size = bpy.context.scene.render
    size.resolution_x = size.resolution_y = 700
    spots = [pose.VIEWS['threequarter'], pose.VIEWS['game']]
    pose.save(out / 'levels.png', [[draw(level, spot, 'Idle', 1, 270) for level in range(4)] for spot in spots])
    for spot, name in zip(spots, ('paint', 'paint_game')):
        close_up = [draw(0, spot, 'Idle', 1, 270)]
        shade.color_type = 'TEXTURE'
        close_up.insert(0, draw(0, spot, 'Idle', 1, 270))
        shade.color_type = 'VERTEX'
        pose.save(out / f'{name}.png', [close_up])
    for level, tall in enumerate(PIXELS, 1):  # the two levels on either side of each switch, at the size where it happens
        size.resolution_x = size.resolution_y = side = round(tall * 330 / TALL)
        rows = [np.hstack([draw(shown, spot, *at)[:, side // 8:-side // 8] for spot in AROUND for shown in (level - 1, level)])
                for at in (('Guard', 1), ('Run', 5), ('Chop', 11))]
        pose.save(out / f'switch_{level}.png', [[r.repeat(level, 0).repeat(level, 1)] for r in rows])  # small ones are enlarged
    (out / '_.png').unlink()

    faults = [f'{level} {name}: {found}' for level, about in pair_report.items() for name, found in about['actions'].items()
              if found['lowest_cm'] < -1 or found['hammer_meets']]
    print('FAULTS', faults)
    if '--save' in flags:
        for name in ('View', 'Floor'):
            bpy.data.objects.remove(bpy.data.objects[name])
        for rig in rigs:
            rig.animation_data.action = None
            for track in rig.animation_data.nla_tracks:
                track.mute = False
        show(0)
        bpy.context.scene.frame_set(1)
        bpy.data.orphans_purge(do_local_ids=True)
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(HERE / 'Boar_Rider.blend'), compress=True)
        print('SAVED')


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
