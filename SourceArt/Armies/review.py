"""Render a unit against its approved drawing from fixed cameras and check it. Never saves the master.

Blender -b <master>.blend --python-exit-code 1 -P SourceArt/Armies/review.py -- <review.json> <output folder>

The checks need Reference/spec.json beside review.json, written by reference.py. Each check is pass, fail,
not_applicable (the owner settled that difference, or the view cannot show it) or blocked (the settings do not say how to find it).
"""
import hashlib
import json
import sys
from collections import Counter
from colorsys import rgb_to_hsv
from math import acos, cos, radians, sin
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from shapes import piece_id

ROOT = Path(__file__).resolve().parents[2]
WIDTH, SCALE = 660, 2  # crop width in drawing pixels, render pixels per drawing pixel
VIEWS = {'front': Vector((0, -1, 0)), 'profile': Vector((-1, 0, 0)), 'rear': Vector((0, 1, 0)),
         'three_quarter': Vector((-1, -1, 0)).normalized()}


def iou(a, b):
    return int((a & b).sum()), int((a | b).sum())


def pixels(path):
    image = bpy.data.images.load(str(path))
    data = np.empty(len(image.pixels), 'f')
    image.pixels.foreach_get(data)
    data = data.reshape(image.size[1], image.size[0], -1)[::-1]
    bpy.data.images.remove(image)
    return data


def save(path, rgb):
    height, width = rgb.shape[:2]
    image = bpy.data.images.new(path.stem, width, height)
    image.pixels.foreach_set(np.dstack([rgb, np.ones((height, width))])[::-1].astype('f').ravel())
    image.filepath_raw, image.file_format = str(path), 'PNG'
    image.save()
    bpy.data.images.remove(image)


def drawing_mask(rgb, floor):
    """Drawing pixels darker than the paper. Near the floor they must also be colored, to drop the gray shadow."""
    mask = rgb.min(2) < .84
    mask[floor - 20:] &= np.ptp(rgb[floor - 20:], axis=2) > .12
    mask[floor:] = False
    return mask


def turn(bone, rotation, head):
    rest = bone.bone.matrix_local
    bone.matrix = Matrix.Translation(head) @ (rotation @ rest.to_3x3()).to_4x4()
    bpy.context.view_layer.update()


def reach(rig, side, wrist, pole, names=('upperarm', 'lowerarm', 'hand')):
    """Bend one arm in memory so that its wrist lands on the target. names can give a leg instead."""
    upper, lower, hand = (rig.pose.bones[f'{name}_{side}'] for name in names)
    shoulder = upper.head.copy()
    a, b = upper.bone.length, (hand.bone.head_local - lower.bone.head_local).length
    line = wrist - shoulder
    distance = min(line.length, a + b - .01)
    line.normalize()
    pole = (pole - line * pole.dot(line)).normalized()
    angle = acos((a * a + distance * distance - b * b) / (2 * a * distance))
    elbow = shoulder + (line * cos(angle) + pole * sin(angle)) * a
    end = shoulder + line * distance
    rest = lower.bone.head_local - upper.bone.head_local
    turn(upper, rest.rotation_difference(elbow - shoulder).to_matrix(), shoulder)
    rest = hand.bone.head_local - lower.bone.head_local
    turn(lower, rest.rotation_difference(end - elbow).to_matrix(), elbow)
    return (end - wrist).length


def frame(shaft, edge):
    shaft = shaft.normalized()
    edge = (edge - shaft * edge.dot(shaft)).normalized()
    return Matrix((shaft, edge, shaft.cross(edge))).transposed()


def match_drawing(rig, weapon, pose):
    rig.animation_data_clear()
    for bone in rig.pose.bones:
        bone.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    grip = rig.data.bones[pose['weapon_bone']]
    points = [weapon.matrix_world @ v.co - grip.head_local for v in weapon.data.vertices]
    shaft = grip.matrix_local.to_3x3().col[1].copy()
    edge = max((p - shaft * p.dot(shaft) for p in points), key=lambda p: p.length)
    rotation = frame(Vector(pose['shaft']), Vector(pose['edge'])) @ frame(shaft, edge).transposed()
    hand = rig.pose.bones['hand_r']
    offset = rotation @ (grip.head_local - hand.bone.head_local)
    misses = [reach(rig, 'r', Vector(pose['grip_r']) - offset, Vector(pose['elbow_r']))]
    turn(hand, rotation, hand.head.copy())
    misses.append(reach(rig, 'l', Vector(pose['wrist_l']), Vector(pose['elbow_l'])))
    return [round(m, 3) for m in misses]


def shells(obj, coords):
    """List the separate closed pieces, since the master joins them into two unnamed meshes."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    layer, color = mesh.verts.layers.deform.active, mesh.loops.layers.color.get('Color') or mesh.loops.layers.float_color['Color']
    unseen, found = set(mesh.verts), []
    for start in mesh.verts:
        if start not in unseen:
            continue
        unseen.remove(start)
        stack, piece = [start], []
        while stack:
            vert = stack.pop()
            piece.append(vert)
            for link in vert.link_edges:
                other = link.other_vert(vert)
                if other in unseen:
                    unseen.remove(other)
                    stack.append(other)
        faces = sorted({f for v in piece for f in v.link_faces}, key=lambda f: f.index)
        bone = Counter(max(v[layer].items(), key=lambda i: i[1])[0] for v in piece).most_common(1)[0][0]
        pigment = Counter(tuple(round(c, 2) for c in loop[color]) for f in faces for loop in f.loops).most_common(1)[0][0]
        box = np.array([coords[v.index] for v in piece])
        found.append({'bone': obj.vertex_groups[bone].name, 'triangles': sum(len(f.verts) - 2 for f in faces),
                      'main_color_linear': pigment, 'min_cm': box.min(0).round(1).tolist(), 'max_cm': box.max(0).round(1).tolist()})
    mesh.free()
    return sorted(found, key=lambda s: (s['bone'], -s['triangles']))


def evaluated(obj):
    done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    return np.array([done.matrix_world @ v.co for v in done.data.vertices]), sum(len(p.vertices) - 2 for p in done.data.polygons)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def srgb(linear):
    return np.where(np.asarray(linear) < .0031308, np.asarray(linear) * 12.92, 1.055 * np.maximum(linear, 0) ** (1 / 2.4) - .055)


def hue(color):
    """Hue in degrees, or None for grays, where it means nothing."""
    h, saturation, _ = rgb_to_hsv(*color)
    return h * 360 if saturation > .35 else None


def gap_map(a, b):
    """For each pixel in only one shape, the distance in pixels to the other shape, up to 80."""
    distance = np.zeros(a.shape)
    for own, other in ((a, b), (b, a)):
        reached, left = other.copy(), own & ~other
        for step in range(1, 81):
            grown = reached.copy()
            grown[1:] |= reached[:-1]
            grown[:-1] |= reached[1:]
            grown[:, 1:] |= reached[:, :-1]
            grown[:, :-1] |= reached[:, 1:]
            distance[grown & left] = step
            left, reached = left & ~grown, grown
        distance[left] = 80
    return distance


def fitted(shape, target):
    """Rescale to the target's height and center. Reported beside the real score, never in place of it."""
    rows, columns = np.flatnonzero(shape.any(1)), np.flatnonzero(shape.any(0))
    goal_rows, goal_columns = np.flatnonzero(target.any(1)), np.flatnonzero(target.any(0))
    ratio = (rows[-1] - rows[0]) / (goal_rows[-1] - goal_rows[0])
    y = np.round((np.arange(shape.shape[0]) - goal_rows[-1]) * ratio + rows[-1]).astype(int)
    x = np.round((np.arange(shape.shape[1]) - goal_columns[[0, -1]].mean()) * ratio + columns[[0, -1]].mean()).astype(int)
    inside = ((y >= 0) & (y < shape.shape[0]))[:, None] & ((x >= 0) & (x < shape.shape[1]))
    return shape[np.clip(y, 0, shape.shape[0] - 1)][:, np.clip(x, 0, shape.shape[1] - 1)] & inside


class Unit:
    """The open master, posed and rendered in memory."""

    def __init__(self, config):
        self.config = config
        self.scene = scene = bpy.context.scene
        assert abs(scene.unit_settings.scale_length - .01) < 1e-6
        self.rig = next(o for o in scene.objects if o.type == 'ARMATURE')
        self.levels = [[o for o in scene.objects if o.type == 'MESH' and o.name.endswith(f'_LOD{i}')] for i in range(4)]
        for collection in bpy.data.collections:
            collection.hide_viewport = collection.hide_render = False
        self.body, self.weapon = sorted(self.levels[0], key=lambda o: o.name.startswith(config['weapon']))
        self.actions = {a.name: [int(f) for f in a.frame_range] for a in bpy.data.actions}
        self.rig.data.pose_position = 'REST'
        bpy.context.view_layer.update()
        self.rest = {o.name: evaluated(o) for level in self.levels for o in level}
        self.rig.data.pose_position = 'POSE'
        self.cm = config['height_cm'] / (config['floor_row'] - config['top_row'])
        self.drawing = pixels(ROOT / config['drawing'])[..., :3]
        self.faces = {o.name: self._faces(o) for o in self.levels[0]}
        self.parts, taken = {}, {n: np.zeros(len(f['bone']), bool) for n, f in self.faces.items()}
        for name, rule in config['parts'].items():
            self.parts[name] = {n: self.pick(n, rule) & ~taken[n] for n in taken}
            for n, chosen in self.parts[name].items():
                taken[n] |= chosen
        self.unexpected = sorted({f['piece'][i] or f"{f['bone'][i]} {f['color'][i]}" for n, f in self.faces.items() for i in np.flatnonzero(~taken[n])})
        self._prepare()

    def _faces(self, obj):
        """Bone, stored color, rest position and, on models built with shapes.py, the piece name of each face."""
        colors, bones, coords = obj.data.color_attributes['Color'].data, [], self.rest[obj.name][0]
        for face in obj.data.polygons:
            votes = Counter(max(obj.data.vertices[v].groups, key=lambda g: g.weight).group for v in face.vertices)
            bones.append(obj.vertex_groups[votes.most_common(1)[0][0]].name)
        shades = ['#' + ''.join(f'{round(float(c) * 255):02x}' for c in srgb(colors[f.loop_start].color[:3])) for f in obj.data.polygons]
        known = {0: ''} | {piece_id(n): n for group in ('parts', 'points', 'slices') for rule in self.config[group].values() for n in rule.get('pieces', [])}
        ids = obj.data.attributes.get('piece')
        names = [known.get(a.value, f'unlisted piece {a.value}') for a in ids.data] if ids else [''] * len(bones)
        return {'piece': np.array(names), 'bone': np.array(bones), 'color': np.array(shades), 'verts': [list(f.vertices) for f in obj.data.polygons],
                'center': np.array([coords[list(f.vertices)].mean(0) for f in obj.data.polygons])}

    def pick(self, name, rule):
        faces = self.faces[name]
        chosen = np.isin(faces['bone'], rule['bones']) if 'bones' in rule else np.ones(len(faces['bone']), bool)
        if 'pieces' in rule:
            chosen &= np.isin(faces['piece'], rule['pieces'])
        if 'colors' in rule:
            chosen &= np.isin(faces['color'], rule['colors'])
        for axis, letter in enumerate('xyz'):
            if letter in rule:
                chosen &= (faces['center'][:, axis] >= rule[letter][0]) & (faces['center'][:, axis] < rule[letter][1])
        return chosen

    def _prepare(self):
        scene = self.scene
        rows = self.drawing.shape[0]
        scene.render.engine = 'BLENDER_WORKBENCH'
        scene.render.film_transparent = True
        scene.render.resolution_x, scene.render.resolution_y = WIDTH, rows
        scene.render.resolution_percentage = 100 * SCALE
        scene.render.image_settings.file_format = 'PNG'
        scene.render.image_settings.color_mode = 'RGBA'
        scene.render.image_settings.compression = 90
        scene.view_settings.view_transform = 'Standard'
        scene.view_settings.look = 'None'
        scene.view_settings.exposure, scene.view_settings.gamma = 0, 1
        scene.display.shading.show_cavity = scene.display.shading.show_shadows = False
        for name in dir(scene.render):  # dates and render times would make identical renders differ
            if name.startswith('use_stamp'):
                setattr(scene.render, name, False)
        self.camera = camera = bpy.data.objects.new('Review', bpy.data.cameras.new('Review'))
        scene.collection.objects.link(camera)
        scene.camera = camera
        camera.data.clip_end, camera.data.sensor_fit = 5000, 'HORIZONTAL'
        for obj in (o for level in self.levels[1:] for o in level):
            obj.hide_render = True
        self.wires = []
        for obj in self.levels[0]:
            wire = obj.copy()
            scene.collection.objects.link(wire)
            wire.modifiers.new('Wire', 'WIREFRAME').thickness = .5
            wire.color, obj.color = (0, 0, 0, 1), (.75, .75, .75, 1)
            self.wires.append(wire)
            # One flat color per part, so a render shows which part is visible at each pixel.
            layer = obj.data.color_attributes.new('Part', 'FLOAT_COLOR', 'CORNER')
            for number, name in enumerate(self.parts, 1):
                assert number < 27, 'three steps per channel tell 26 parts apart'
                shade = [(number // 3 ** k % 3) / 2 for k in range(3)]
                shade = [c / 12.92 if c < .04045 else ((c + .055) / 1.055) ** 2.4 for c in shade]
                for index in np.flatnonzero(self.parts[name][obj.name]):
                    for loop in obj.data.polygons[index].loop_indices:
                        layer.data[loop].color = (*shade, 1)

    def pose(self, view):
        return match_drawing(self.rig, self.weapon, {**self.config['pose'], **self.config['pose_by_view'].get(view, {})})

    def aim(self, view):
        config, cm, side = self.config, self.cm, VIEWS[view]
        # The drawing's boot midpoint always lands on this fixed point, so a wrong boot cannot move the comparison.
        middle = config['origin_cm']
        right = Vector((0, 0, 1)).cross(side)
        center = config['center_columns'].get(view)
        self.left = int(center - WIDTH / 2) if center else 0
        # The crop starts on a whole pixel, so the camera takes up the half pixel left over.
        shift = (self.left + WIDTH / 2 - center) * cm if center else 0
        self.origin = {'x': middle[0], 'forward': -middle[1]}
        position = right * (Vector((middle[0], middle[1], 0)).dot(right) + shift) + side * 1000
        position.z = (config['floor_row'] - self.drawing.shape[0] / 2) * cm
        self.camera.data.type, self.camera.data.ortho_scale = 'ORTHO', WIDTH * cm
        self.camera.matrix_world = Matrix.Translation(position) @ Matrix((right, Vector((0, 0, 1)), side)).transposed().to_4x4()
        return {'position_cm': [round(v, 3) for v in position], 'looks_toward': [round(-v, 3) for v in side], 'ortho_width_cm': round(WIDTH * cm, 3)}

    def follow(self):
        """Stands in for the game's lone-character camera: 420 cm back, 15 degrees down, 87 degree field of view."""
        focus, back = Vector((0, 0, self.config['height_cm'] * .75)), Vector((0, cos(radians(15)), sin(radians(15))))
        self.camera.data.type, self.camera.data.angle = 'PERSP', radians(87)
        up = Vector((0, -sin(radians(15)), cos(radians(15))))
        self.camera.matrix_world = Matrix.Translation(focus + back * 420) @ Matrix((up.cross(back), up, back)).transposed().to_4x4()

    def shoot(self, mode, path):
        shading = self.scene.display.shading
        # Unlit, so the material view shows the stored pigment and can be compared with the drawing.
        shading.light, shading.color_type = ('STUDIO', 'OBJECT') if mode in ('clay', 'wireframe') else ('FLAT', 'VERTEX')
        self.scene.display.render_aa = 'OFF' if mode == 'parts' else '8'
        for obj in self.levels[0]:
            obj.data.color_attributes.active_color = obj.data.color_attributes['Part' if mode == 'parts' else 'Color']
        for wire in self.wires:
            wire.hide_render = mode != 'wireframe'
        self.scene.render.filepath = str(path)
        bpy.ops.render.render(write_still=True)
        return pixels(path)

    def spot(self, rule):
        """Find a landmark on the posed model: a joint, or an extreme or the center of some faces."""
        if 'joint' in rule:
            point, axes = np.array(self.rig.pose.bones[rule['joint']].head), ('x', 'forward', 'height')
        else:
            points = [evaluated(o)[0][sorted({v for i in np.flatnonzero(self.pick(o.name, rule)) for v in self.faces[o.name]['verts'][i]})]
                      for o in self.levels[0] if self.pick(o.name, rule).any()]
            if not points:
                return {}
            points, at = np.vstack(points), rule['at']
            if at == 'center':
                point, axes = (points.min(0) + points.max(0)) / 2, ('x', 'forward', 'height')
            else:
                axis, sign = {'top': (2, 1), 'bottom': (2, -1), 'left': (0, 1), 'right': (0, -1), 'front': (1, -1), 'back': (1, 1)}[at]
                point = points[(points[:, axis] * sign).argmax()]
                axes = {2: ('height',), 0: ('x', 'height'), 1: ('forward',)}[axis]
        full = {'x': point[0] - self.origin['x'], 'forward': -point[1] - self.origin['forward'], 'height': point[2]}
        return {a: float(full[a]) for a in axes}

    def slice(self, rule, height, axis):
        """Width or depth of some faces where they cross a height."""
        found = []
        for obj in self.levels[0]:
            coords = evaluated(obj)[0]
            for i in np.flatnonzero(self.pick(obj.name, rule)):
                ring = coords[self.faces[obj.name]['verts'][i]]
                for a, b in zip(ring, np.roll(ring, -1, 0)):
                    if (a[2] - height) * (b[2] - height) < 0:
                        found.append((a + (b - a) * (height - a[2]) / (b[2] - a[2]))[axis])
        return float(max(found) - min(found)) if found else 0.

    def measure(self, spec, scratch):
        """Measure the model exactly as the drawing was measured, view by view."""
        cm, config = self.cm, self.config
        result = {'masks': {}, 'sections': {}, 'landmarks': {}, 'equipment': {}, 'hues': {}, 'unexpected': self.unexpected}
        for view in config['center_columns']:
            self.pose(view)
            self.aim(view)
            image = self.shoot('parts', scratch)
            shape = image[..., 3] > .5
            result['masks'][view] = shape
            code = (np.round(image[..., :3] * 2) @ [1, 3, 9]).astype(int) * shape

            def convert(x, y):
                axis, value = {'front': ('x', x), 'rear': ('x', -x), 'profile': ('forward', x)}[view]
                return {axis: value, 'height': y}

            for number, name in enumerate(self.parts, 1):
                # A drawn box can cover a neighbor too, such as an axe head with its separately colored edge.
                group = [number] + [list(self.parts).index(n) + 1 for n in config['parts'][name].get('with', [])]
                rows, columns = np.nonzero(np.isin(code, group))
                if len(rows):
                    left, right = columns.min() / SCALE + self.left, (columns.max() + 1) / SCALE + self.left
                    top, bottom = rows.min() / SCALE, (rows.max() + 1) / SCALE
                    center = convert(((left + right) / 2 - config['center_columns'][view]) * cm, (config['floor_row'] - (top + bottom) / 2) * cm)
                    result['equipment'].setdefault(name, {})[view] = {'depth' if view == 'profile' else 'width': (right - left) * cm, 'tall': (bottom - top) * cm, **center}
            for name, item in spec['landmarks'].items():
                if view in item['views'] and name in config['points']:
                    result['landmarks'].setdefault(name, {})[view] = self.spot(config['points'][name])
            for name, item in spec['sections'].items():
                if view not in item['views']:
                    continue
                row, low, high = item['views'][view]
                axis = 'depth' if view == 'profile' else 'width'
                full, first, last = shape[row * SCALE], (low - self.left) * SCALE, (high - self.left + 1) * SCALE
                # Follow a shape that runs past the drawn window, or the window would hide extra width.
                while item['edges'] == 'outline' and first > 0 and full[first] and full[first - 1]:
                    first -= 1
                while item['edges'] == 'outline' and last < len(full) and full[last - 1] and full[last]:
                    last += 1
                line = full[first:last]
                if item['edges'] == 'outline':
                    found = np.flatnonzero(line)
                    size = (found[-1] + 1 - found[0]) / SCALE * cm if len(found) else 0.
                elif item['edges'] == 'gap':
                    filled, half = np.flatnonzero(line), len(line) // 2
                    before, after = filled[filled < half], filled[filled >= half]
                    size = (after[0] - before[-1] - 1) / SCALE * cm if len(before) and len(after) and not line[half] else 0.
                elif name in config['slices']:
                    size = self.slice(config['slices'][name], (config['floor_row'] - row) * cm, 1 if view == 'profile' else 0)
                else:
                    continue
                result['sections'].setdefault(name, {})[view] = {axis: size}
        for name, chosen in self.parts.items():
            shades = [np.array([int(c[k:k + 2], 16) / 255 for k in (1, 3, 5)]) for n, f in self.faces.items() for c in f['color'][chosen[n]]]
            if shades:
                result['hues'][name] = hue(np.median(shades, axis=0))
        return result


def drawn(spec, config, drawing):
    """The approved drawing in the same form as Unit.measure()."""
    result = {'masks': {}, 'sections': {}, 'landmarks': {}, 'equipment': {}, 'hues': {}, 'unexpected': []}
    for view, center in config['center_columns'].items():
        left = int(center - WIDTH / 2)
        result['masks'][view] = np.kron(drawing_mask(drawing[:, left:left + WIDTH], config['floor_row']), np.ones((SCALE, SCALE), bool))
    for name, item in spec['landmarks'].items():
        result['landmarks'][name] = item['cm']
    for name, item in spec['sections'].items():
        result['sections'][name] = {v: {k: s[k] for k in ('width', 'depth') if k in s} for v, s in item['cm'].items()}
    for name, item in spec['equipment'].items():
        result['equipment'][name] = {v: {**{k: b[k] for k in ('width', 'depth', 'tall') if k in b}, **b['center']} for v, b in item['cm'].items()}
        result['hues'][name] = hue([int(item['drawn_color'][k:k + 2], 16) / 255 for k in (1, 3, 5)])
    return result


def judge(target, model, spec, config, cm):
    """Compare two measurements. Every check stands alone, so a good view cannot hide a bad one."""
    limits, checks = config['limits'], []

    def add(kind, name, state, **detail):
        checks.append({'check': kind, 'item': name, 'state': state, **detail})

    for view, goal in target['masks'].items():
        both, either = iou(goal, model['masks'][view])
        distance = gap_map(goal[::SCALE, ::SCALE], model['masks'][view][::SCALE, ::SCALE])
        same = iou(goal, fitted(model['masks'][view], goal))
        least = limits['iou'][view] if isinstance(limits['iou'], dict) else limits['iou']
        add('outline', view, 'pass' if both / either >= least else 'fail', iou=round(both / either, 4), limit=least, intersection_px=both,
            union_px=either, iou_if_rescaled=round(same[0] / same[1], 4), largest_gap_cm=round(float(distance.max()) * cm, 1))
    for kind, limit in (('landmarks', limits['position_cm']), ('sections', limits['size_cm']), ('equipment', None)):
        for name, item in spec[kind].items():
            found = model[kind].get(name)
            if not target[kind].get(name):
                continue
            if item.get('color_only'):
                add(kind, name, 'not_applicable', reason='color sample, not a whole part')
                continue
            if kind == 'equipment' and name in config['parts'] and not found:
                add(kind, name, 'fail', reason='missing or never visible')
                continue
            if not found:
                add(kind, name, 'blocked', reason='the settings do not say how to find it on this model')
                continue
            for view, goal in target[kind].get(name, {}).items():
                if kind == 'landmarks' and not found.get(view):
                    add(kind, f'{name}, {view}', 'fail', reason='its faces are not on the model')
                    continue
                settled = item.get('settled', {}).get(view, [])
                if kind == 'equipment' and view not in found:
                    add(kind, f'{name}, {view}', 'fail', reason='not visible in this view')
                    continue
                errors = {a: round(found[view][a] - v, 1) for a, v in goal.items() if a in found[view] and a not in settled}
                if not errors:
                    add(kind, f'{name}, {view}', 'not_applicable', reason='settled by the owner' if settled else 'this view does not show it')
                    continue
                bad = [a for a, e in errors.items() if abs(e) > (limit or limits['size_cm' if a in ('width', 'depth', 'tall') else 'position_cm'])]
                add(kind, f'{name}, {view}', 'fail' if bad else 'pass', error_cm=errors, **({'over_limit': bad} if bad else {}))
    for name, goal in target['hues'].items():
        if name in model['hues']:
            own = model['hues'][name]
            if goal is None or own is None:
                state, error = ('not_applicable', None) if goal is None and own is None else ('fail', None)
            else:
                error = round((own - goal + 180) % 360 - 180, 1)
                state = 'pass' if abs(error) <= limits['hue_degrees'] else 'fail'
            add('color', name, state, hue_error_degrees=error)
    extra = sorted(set(model['unexpected']) - set(target['unexpected']))
    add('unexpected parts', 'all', 'fail' if extra else 'pass', bone_and_color=extra)
    return checks


def main(config_path, out):
    config = json.loads(config_path.read_text())
    spec = json.loads((config_path.parent / 'Reference/spec.json').read_text())
    out.mkdir(parents=True, exist_ok=True)
    master = Path(bpy.data.filepath)
    before = digest(master)
    unit = Unit(config)
    pieces = {o.name: shells(o, unit.rest[o.name][0]) for o in unit.levels[0]}
    scratch = out / 'parts.png'
    target, model = drawn(spec, config, unit.drawing), unit.measure(spec, scratch)
    scratch.unlink()
    checks = judge(target, model, spec, config, unit.cm)

    cameras, misses, columns = {}, {}, []
    for view in VIEWS:
        misses[view] = unit.pose(view)
        cameras[view] = unit.aim(view)
        flat = {}
        for mode in ('material', 'clay', 'wireframe'):
            shot = unit.shoot(mode, out / f'{view}_{mode}.png')
            flat[mode] = shot[..., :3] * shot[..., 3:] + 1 - shot[..., 3:]
        if view not in target['masks']:
            continue
        goal, shape = target['masks'][view], model['masks'][view]
        save(out / f'{view}_silhouette.png', np.repeat(np.where(shape, 0., 1.)[..., None], 3, 2))
        crop = np.kron(unit.drawing[:, unit.left:unit.left + WIDTH], np.ones((SCALE, SCALE, 1)))
        save(out / f'{view}_overlay.png', crop * .5 + flat['material'] * .5)
        depth = np.kron(np.minimum(gap_map(goal[::SCALE, ::SCALE], shape[::SCALE, ::SCALE]) * unit.cm / 10, 1), np.ones((SCALE, SCALE)))[..., None]
        heat = np.ones(goal.shape + (3,))
        heat[goal & shape] = (.8, .8, .8)
        for only, pale, strong in ((goal & ~shape, (1, .75, .7), (.75, 0, 0)), (shape & ~goal, (.7, .82, 1), (0, .1, .75))):
            heat[only] = (np.array(pale) * (1 - depth) + np.array(strong) * depth)[only]
        save(out / f'{view}_heat.png', heat)
        columns.append(np.vstack([crop, flat['material'], heat, flat['wireframe']]))
    save(out / 'sheet.png', np.hstack(columns)[::2, ::2])
    unit.follow()
    unit.shoot('material', out / 'follow.png')

    files = [master, ROOT / config['drawing'], *sorted((ROOT / config['fbx']).glob('*')), *sorted((ROOT / config['unreal']).glob('*.uasset'))]
    manifest = {
        'blender': bpy.app.version_string, 'units': 'cm, Z up, faces -Y, origin on the floor between the feet',
        'cm_per_drawing_pixel': round(unit.cm, 5), 'settings': config, 'cameras': cameras, 'wrist_target_miss_cm': misses,
        'triangles_per_level': [sum(unit.rest[o.name][1] for o in level) for level in unit.levels],
        'rest_bounds_cm': {n: [v.min(0).round(2).tolist(), v.max(0).round(2).tolist()] for n, (v, _) in unit.rest.items()},
        'max_bone_influences': {o.name: max(len(v.groups) for v in o.data.vertices) for level in unit.levels for o in level},
        'actions': unit.actions, 'bones': {b.name: b.parent.name if b.parent else None for b in unit.rig.data.bones},
        'pieces': pieces, 'sha256': {str(f.relative_to(ROOT)): digest(f) for f in files},
    }
    assert digest(master) == before, 'the master changed'
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=1) + '\n')
    totals = Counter(c['state'] for c in checks)
    (out / 'report.json').write_text(json.dumps({'spec_version': spec['version'], 'totals': totals, 'checks': checks}, indent=1) + '\n')
    for c in checks:
        print('CHECK', c['state'].upper(), c['check'], '|', c['item'], '|', json.dumps({k: v for k, v in c.items() if k not in ('state', 'check', 'item')}))
    print('TOTAL', dict(totals))
    return checks


# Self-check: identical shapes score 1, and a 10% taller shape must not.
_a = np.zeros((100, 100), bool)
_a[20:80, 30:70] = True
_b = _a.copy()
_b[14:20, 30:70] = True
assert iou(_a, _a) == (2400, 2400) and iou(_a, _b) == (2400, 2640)
assert gap_map(_a, _a).max() == 0 and gap_map(_a, _b).max() == 6

if __name__ == '__main__':
    args = sys.argv[sys.argv.index('--') + 1:]
    main(Path(args[0]).resolve(), Path(args[1]).resolve())
