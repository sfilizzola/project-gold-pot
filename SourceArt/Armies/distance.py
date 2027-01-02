"""Stage 6: make LOD1 to LOD3 from the close model, compare them and check every action at every level.

Blender -b <draft>.blend --python-exit-code 1 -P SourceArt/Armies/distance.py -- <review.json> <output folder> [--save]

Each named piece is simplified on its own, in steps down to nothing. The step that changes the visible surface least per triangle
saved is taken first, until the level fits the top of its range.
"keep_until" in review.json names the pieces that may not vanish, with the last level that needs them;
"importance" makes changes to a piece cost that many times more. Needs a model built with shapes.py, with its final actions.
Without --save the result is only <output folder>/preview.blend. --save also replaces the draft, never a finished master.
"""
import json
import shutil
import sys
from collections import Counter
from math import cos, pi, sin, sqrt
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from gate import budget, surface
from motion import SUNK, VIEWS, Body, camera, shoot
from review import save
from shapes import piece_id

STEPS = [1, .8, .65, .5, .4, .3, .22, .16, .11, .07, .04, .02]
FILL = .995  # share of the top of the range to use
COLOR = 4  # cm of moved surface that count as much as a full change of color
HIDDEN = .05  # weight of a surface no camera sees at rest, because it may show in motion
SPACING = 6  # cm between the points where a face is compared
SWELL = .1, .5  # growing beyond the close model makes parts cut into each other, so it costs extra; more for a weapon
BARS = [(6, 1.05), (5, 1.1), (4, 1.2), (4, 1.38), (3, 1.35)]  # sides, and width compared with an oval that fits inside the piece
GROW = 1.05  # most that a piece is enlarged to get its volume back
FACE = 3  # the head counts for more, because people look there first
LARGE = 4  # cm of change that counts double, so that one big change costs more than many small ones
AROUND = [Vector((0, -1000, 150)), Vector((1000, 0, 150)), Vector((0, 1000, 200)), VIEWS['game']]  # front, left, behind, game
PIXELS = (435, 220, 110)  # figure height at 1080 lines when Unreal's default switch sizes change to LOD1, LOD2 and LOD3


def directions(count=40):
    """Evenly spread views, without those from under the floor."""
    for i in range(count):
        z = 1 - 1.3 * (i + .5) / count
        yield Vector((cos(i * pi * (3 - sqrt(5))) * sqrt(1 - z * z), sin(i * pi * (3 - sqrt(5))) * sqrt(1 - z * z), z))


def tree(mesh):
    return BVHTree.FromPolygons([v.co.copy() for v in mesh.vertices], [tuple(f.vertices) for f in mesh.polygons])


def volume(mesh):
    solid = bmesh.new()
    solid.from_mesh(mesh)
    size = solid.calc_volume()
    solid.free()
    return size


def spread(mesh, face):
    """Points all over a face as (place, normal, area it stands for, face). One in the middle would miss most of a long face."""
    corners = [mesh.vertices[v].co for v in face.vertices]
    for b, c in zip(corners[1:], corners[2:]):
        a, area = corners[0], (b - corners[0]).cross(c - corners[0]).length / 2
        cuts = max(1, round(max((a - b).length, (b - c).length, (c - a).length) / SPACING))
        for i in range(cuts):
            for j in range(2 * i + 1):  # the small triangles of row i, alternating up and down
                u, v = (i + (2 - j % 2) / 3) / cuts, (j // 2 + (1 + j % 2) / 3) / cuts
                yield a + (b - a) * (u - v) + (c - a) * v, face.normal.copy(), area / cuts ** 2, face.index


def cost(moved):
    return moved * (1 + moved / LARGE)


def bar(obj, sides, size):
    """A tapered bar along the longest direction of a piece: the best few triangles for a limb, a handle or a boot."""
    points = np.array([v.co for v in obj.data.vertices])
    middle = points.mean(0)
    axes = np.linalg.svd(points - middle, full_matrices=False)[2]
    if np.linalg.det(axes) < 0:
        axes[2] *= -1
    local = (points - middle) @ axes.T
    low, high = local[:, 0].min(), local[:, 0].max()
    rings = []
    for end, near in ((low, local[:, 0] < low + (high - low) * .35), (high, local[:, 0] > high - (high - low) * .35)):
        a, b = local[near, 1:].min(0), local[near, 1:].max(0)
        turns = (np.arange(sides) + .5) * 2 * pi / sides
        corners = (a + b) / 2 + np.stack([np.cos(turns), np.sin(turns)], 1) * (b - a) / 2 * size
        rings.append([middle + np.array((end, *c)) @ axes for c in corners])
    mesh = bmesh.new()
    first, last = ([mesh.verts.new(p) for p in ring] for ring in rings)
    for i in range(sides):
        j = (i + 1) % sides
        mesh.faces.new((first[i], first[j], last[j], last[i]))
    mesh.faces.new(first[::-1])
    mesh.faces.new(last)
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    return stored(mesh, obj)


def named(obj):
    """The named pieces of a joined mesh, each as its own object, with how many separate solids it has. Painted areas stay with the piece they are painted on."""
    source = bmesh.new()
    source.from_mesh(obj.data)
    source.faces.ensure_lookup_table()
    ids, left, groups, count = [d.value for d in obj.data.attributes['piece'].data], set(range(len(source.faces))), {}, Counter()
    while left:
        group, edge = set(), [left.pop()]
        while edge:
            group.add(face := edge.pop())
            near = {f.index for v in source.faces[face].verts for f in v.link_faces} & left
            left -= near
            edge += near
        name = Counter(ids[f] for f in group).most_common(1)[0][0]
        groups.setdefault(name, set()).update(group)
        count[name] += 1
    source.free()
    for name, group in groups.items():
        mesh = bmesh.new()
        mesh.from_mesh(obj.data)
        bmesh.ops.delete(mesh, geom=[f for f in mesh.faces if f.index not in group], context='FACES')
        part = obj.copy()
        part.data = obj.data.copy()
        mesh.to_mesh(part.data)
        mesh.free()
        part.modifiers.clear()
        bpy.context.scene.collection.objects.link(part)
        yield part, count[name]


def wrapped(obj):
    """One solid around a piece, so that strips of cloth become a panel instead of tearing apart."""
    mesh = bmesh.new()
    for v in obj.data.vertices:
        mesh.verts.new(v.co)
    found = bmesh.ops.convex_hull(mesh, input=mesh.verts)
    bmesh.ops.delete(mesh, geom=list({v for v in found['geom_interior'] + found['geom_unused'] if isinstance(v, bmesh.types.BMVert)}), context='VERTS')
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
    return stored(mesh, obj)


def stored(mesh, obj):
    made = obj.data.copy()
    mesh.to_mesh(made)
    mesh.free()
    for kind, domain in (('Color', 'CORNER'), ('piece', 'FACE')):
        if kind not in made.attributes:
            made.attributes.new(kind, 'FLOAT_COLOR' if kind == 'Color' else 'INT', domain)
    return made


class Piece:
    def __init__(self, obj, source, weapon, importance, strips):
        self.weapon, self.strips, self.bones = weapon, strips, {obj.vertex_groups[g.group].name for v in obj.data.vertices for g in v.groups}
        self.obj, self.source, mesh = obj, source, obj.data
        self.tree, self.samples = tree(mesh), [s for f in mesh.polygons for s in spread(mesh, f)]
        self.colors = [tuple(mesh.color_attributes['Color'].data[f.loop_start].color) for f in mesh.polygons]
        self.ids = [d.value for d in mesh.attributes['piece'].data]
        self.matters = max([importance[i] for i in set(self.ids) & importance.keys()], default=1)

    def look(self, everything, others, palette):
        """Weigh each face by how much of it shows, and what would be seen if the piece were gone."""
        views = list(directions())
        seen = [sum(n.dot(d) > .05 and everything.ray_cast(c + n * .02, d)[0] is None for d in views) / len(views) for c, n, _, _ in self.samples]
        self.weight = np.array([s[2] for s in self.samples]) * np.maximum(seen, HIDDEN) * (FACE if 'head' in self.bones else 1) * self.matters
        behind = [others.find_nearest(s[0]) for s in self.samples]
        change = [cost(b[3]) + COLOR * np.linalg.norm(np.sqrt(np.clip(palette[b[2]], 0, 1)) - np.sqrt(np.clip(c, 0, 1))) for b, c in zip(behind, (self.colors[s[3]] for s in self.samples))]
        self.options = [(sum(len(f.vertices) - 2 for f in self.obj.data.polygons), 0., self.obj.data), *self.simpler(), (0, float(self.weight @ change), None)]

    def simpler(self):
        """Every valid step as (triangles, visible change, mesh)."""
        box, close, meshes = np.array(self.obj.bound_box), self.obj.data, []
        for start in (close, wrapped(self.obj)) if self.strips else (close,):  # wrapping a head would close its mouth
            self.obj.data = start
            modifier = self.obj.modifiers.new('Simplify', 'DECIMATE')
            modifier.use_collapse_triangulate = True
            for modifier.ratio in STEPS if start != close else STEPS[1:]:
                graph = bpy.context.evaluated_depsgraph_get()
                meshes.append(bpy.data.meshes.new_from_object(self.obj.evaluated_get(graph), preserve_all_data_layers=True, depsgraph=graph))
            self.obj.modifiers.remove(modifier)
        self.obj.data = close
        found = []
        for mesh in [*meshes, *(bar(self.obj, *b) for b in BARS)]:
            points = np.array([v.co for v in mesh.vertices]) if mesh.vertices else box
            if not self.weapon and not self.strips:  # a simpler solid is smaller, which would open gaps between pieces
                points = points.mean(0) + (points - points.mean(0)) * min(max(volume(self.obj.data) / max(volume(mesh), 1e-6), 1) ** (1 / 3), GROW)
            for v, point in zip(mesh.vertices, points):  # never outside the approved size, so soles stay on the floor
                v.co = np.clip(point, box.min(0), box.max(0))
            probe = self.obj.copy()
            probe.data = mesh
            if mesh.polygons and all(len(f.vertices) == 3 for f in mesh.polygons) and not surface(probe):
                shape = tree(mesh)
                moved = np.array([shape.find_nearest(c)[3] for c, *_ in self.samples])
                swollen = max(self.tree.find_nearest(v.co)[3] for v in mesh.vertices)
                found.append((len(mesh.polygons), float(self.weight @ cost(moved) + self.weight.sum() * cost(swollen) * SWELL[self.weapon]), mesh))
            bpy.data.objects.remove(probe)
        return sorted(found, key=lambda f: (-f[0], f[1]))

    def made(self, mesh):
        """The chosen step with the exact colors, piece names and whole weights of the close model."""
        obj = self.obj.copy()
        obj.data = mesh = mesh.copy()
        colors, ids = mesh.color_attributes['Color'].data, mesh.attributes['piece'].data
        for face in mesh.polygons:
            near = self.tree.find_nearest(face.center)[2]
            face.use_smooth, ids[face.index].value = False, self.ids[near]
            for loop in face.loop_indices:
                colors[loop].color = self.colors[near]
        near = KDTree(len(self.obj.data.vertices))
        for v in self.obj.data.vertices:
            near.insert(v.co, v.index)
        near.balance()
        for v in mesh.vertices:  # the nearest corner of the close model bends the same way
            for group in obj.vertex_groups:
                group.remove([v.index])
            for g in self.obj.data.vertices[near.find(v.co)[1]].groups:
                obj.vertex_groups[g.group].add([v.index], g.weight, 'REPLACE')
        return obj


def choose(pieces, most, needed):
    """One step for each piece, within the triangles allowed. The pieces listed in needed may become simpler but not vanish."""
    at = [0] * len(pieces)
    total = sum(p.options[0][0] for p in pieces)
    while total > most:
        best = None
        for i, piece in enumerate(pieces):
            count, change, _ = piece.options[at[i]]
            for j in range(at[i] + 1, len(piece.options)):
                fewer, more, _ = piece.options[j]
                if fewer >= count or fewer == 0 and needed & set(piece.ids):
                    continue
                price = max(more - change, 0) / (count - fewer)
                if best is None or price < best[0]:
                    best = price, i, j
        _, i, j = best
        total -= pieces[i].options[at[i]][0] - pieces[i].options[j][0]
        at[i] = j
    return at


def build(rig, close, ranges, config):
    """Add the three simpler levels to the scene. Returns what each one dropped, by piece number."""
    importance = {piece_id(n): v for n, v in config['importance'].items()}
    pieces = [Piece(part, obj, obj.name.startswith(config['weapon']), importance, count > 1) for obj in close for part, count in named(obj)]
    for i, piece in enumerate(pieces):
        rest = [p for j, p in enumerate(pieces) if j != i]
        points, faces, palette = [], [], []
        for p in rest:
            faces += [tuple(v + len(points) for v in f.vertices) for f in p.obj.data.polygons]
            points += [v.co.copy() for v in p.obj.data.vertices]
            palette += p.colors
        others = BVHTree.FromPolygons(points, faces)
        faces += [tuple(v + len(points) for v in f.vertices) for f in piece.obj.data.polygons]
        points += [v.co.copy() for v in piece.obj.data.vertices]
        piece.look(BVHTree.FromPolygons(points, faces), others, palette)
    dropped = {}
    for level, (_, high) in enumerate(ranges[1:], 1):
        at = choose(pieces, int(high * FILL), {piece_id(n) for n, last in config['keep_until'].items() if level <= last})
        where = bpy.data.collections.get(f'LOD{level}') or bpy.data.collections.new(f'LOD{level}')
        if where.name not in bpy.context.scene.collection.children:
            bpy.context.scene.collection.children.link(where)
        for source in close:
            name = source.name[:-1] + str(level)
            if name in bpy.data.objects:
                bpy.data.objects.remove(bpy.data.objects[name])
            parts = [p.made(p.options[a][2]) for p, a in zip(pieces, at) if p.source == source and p.options[a][2]]
            for part in parts:
                where.objects.link(part)
            with bpy.context.temp_override(active_object=parts[0], selected_editable_objects=parts, selected_objects=parts):
                bpy.ops.object.join()
            parts[0].name = parts[0].data.name = name
            parts[0].parent = rig
            parts[0].modifiers.new('Armature', 'ARMATURE').object = rig
        dropped[level] = sorted({n for p, a in zip(pieces, at) if not p.options[a][2] for n in p.ids})
    for piece in pieces:
        bpy.data.objects.remove(piece.obj)
    return dropped


def found_levels():
    return [sorted((o for o in bpy.data.objects if o.type == 'MESH' and o.name.endswith(f'_LOD{i}')), key=lambda o: o.name) for i in range(4)]


def show(*shown):
    """Hidden collections do not follow the skeleton, so a level must be visible to be measured."""
    for i in range(4):
        where = bpy.data.collections[f'LOD{i}']
        where.hide_viewport = where.hide_render = i not in shown
    bpy.context.view_layer.update()


def main(config_path, out, *rest):
    config, out, draft = json.loads(Path(config_path).read_text()), Path(out).resolve(), Path(bpy.data.filepath)
    assert '--save' not in rest or draft.parent.name in ('Rebuild', 'Draft'), 'only a draft may be saved'
    out.mkdir(parents=True, exist_ok=True)
    rig, scene, ranges = next(o for o in bpy.data.objects if o.type == 'ARMATURE'), bpy.context.scene, budget(config['figure'])
    rig.data.pose_position = 'REST'
    dropped = build(rig, found_levels()[0], ranges, config)
    rig.data.pose_position, levels = 'POSE', found_levels()
    show(0)
    bpy.data.orphans_purge(do_local_ids=True)
    bpy.context.preferences.filepaths.save_version = 0
    preview = out / 'preview.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(preview), copy=True)

    body, report, faults = Body(config), {}, []
    data, unit = rig.animation_data_create(), draft.stem
    actions = {a.name.removeprefix(f'A_{unit}_'): a for a in bpy.data.actions if a.name.startswith(f'A_{unit}_')}
    for level, objects in enumerate(levels):
        body.objects = objects
        show(level)
        counts = {o.name: sum(len(f.vertices) - 2 for f in o.data.polygons) for o in objects}
        report[f'LOD{level}'] = about = {'triangles': sum(counts.values()), 'range': ranges[level], 'meshes': counts, 'actions': {},
                                         'dropped': [body.names.get(n, str(n)) for n in dropped.get(level, [])]}
        faults += [f'{o.name}: {surface(o)}' for o in objects if surface(o)]
        for name, action in actions.items():
            data.action, data.action_slot = action, action.slots[0]
            low, meets = 99, set()
            for frame in range(int(action.frame_range[0]), int(action.frame_range[1]) + 1):
                scene.frame_set(frame)
                now = body.measure()
                low, meets = min(low, now['lowest_cm']), meets | set(now['axe_meets'])
            about['actions'][name] = {'lowest_cm': low, 'axe_meets': sorted(meets)}
            if low < SUNK or meets:
                faults.append(f'LOD{level} {name}: {low} {sorted(meets)}')
        print('LEVEL', level, json.dumps(about))
    (out / 'distance.json').write_text(json.dumps(report, indent=1) + '\n')

    view, attack = camera(480), config['attacks'][0]
    poses = [('Guard', 1), ('Run', 5), (attack, int(actions[attack].frame_range[1]) // 3)]

    def draw(level, spot, name, frame):
        show(level)
        data.action, data.action_slot = actions[name], actions[name].slots[0]
        scene.frame_set(frame)
        return shoot(view, spot, out / '_.png')

    save(out / 'levels.png', np.vstack([np.hstack([draw(level, spot, 'Guard', 1) for level in range(4)]) for spot in VIEWS.values()]))
    for level, tall in enumerate(PIXELS, 1):  # the two levels on either side of each switch, drawn at the size where it happens
        scene.render.resolution_x = scene.render.resolution_y = side = round(tall * 330 / config['height_cm'])
        rows = [np.hstack([draw(shown, spot, *pose)[:, side // 5:-side // 5] for spot in AROUND for shown in (level - 1, level)]) for pose in poses]
        save(out / f'switch_{level}.png', np.vstack(rows).repeat(level, 0).repeat(level, 1))  # small ones are enlarged
    (out / '_.png').unlink()
    assert not faults, faults
    if '--save' in rest:
        shutil.move(preview, draft)
        print('SAVED', draft)
    print('DISTANCE OK', [r['triangles'] for r in report.values()], out)


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
