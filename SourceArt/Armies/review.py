"""Render a unit against its approved drawing from fixed cameras. Never saves the master.

Blender -b <master>.blend --python-exit-code 1 -P SourceArt/Armies/review.py -- <review.json> <output folder>
"""
import hashlib
import json
import sys
from collections import Counter
from math import acos, cos, radians, sin, sqrt
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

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


def reach(rig, side, wrist, pole):
    """Bend one arm in memory so that its wrist lands on the target."""
    upper, lower = (rig.pose.bones[f'{name}_{side}'] for name in ('upperarm', 'lowerarm'))
    shoulder = upper.head.copy()
    a, b = upper.bone.length, (rig.data.bones[f'hand_{side}'].head_local - lower.bone.head_local).length
    line = wrist - shoulder
    distance = min(line.length, a + b - .01)
    line.normalize()
    pole = (pole - line * pole.dot(line)).normalized()
    angle = acos((a * a + distance * distance - b * b) / (2 * a * distance))
    elbow = shoulder + (line * cos(angle) + pole * sin(angle)) * a
    end = shoulder + line * distance
    rest = lower.bone.head_local - upper.bone.head_local
    turn(upper, rest.rotation_difference(elbow - shoulder).to_matrix(), shoulder)
    rest = rig.data.bones[f'hand_{side}'].head_local - lower.bone.head_local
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


def main(config_path, out):
    config = json.loads(config_path.read_text())
    out.mkdir(parents=True, exist_ok=True)
    master = Path(bpy.data.filepath)
    before = digest(master)
    scene = bpy.context.scene
    assert abs(scene.unit_settings.scale_length - .01) < 1e-6
    rig = next(o for o in scene.objects if o.type == 'ARMATURE')
    levels = [[o for o in scene.objects if o.type == 'MESH' and o.name.endswith(f'_LOD{i}')] for i in range(4)]
    for collection in bpy.data.collections:
        collection.hide_viewport = collection.hide_render = False
    body, weapon = sorted(levels[0], key=lambda o: o.name.startswith(config['weapon']))
    actions = {a.name: [int(f) for f in a.frame_range] for a in bpy.data.actions}

    rig.data.pose_position = 'REST'
    bpy.context.view_layer.update()
    rest = {o.name: evaluated(o) for level in levels for o in level}
    pieces = {o.name: shells(o, rest[o.name][0]) for o in levels[0]}
    influences = {o.name: max(len(v.groups) for v in o.data.vertices) for level in levels for o in level}
    rig.data.pose_position = 'POSE'

    drawing_path = ROOT / config['drawing']
    drawing = pixels(drawing_path)[..., :3]
    top, floor = config['top_row'], config['floor_row']
    cm = config['height_cm'] / (floor - top)
    rows = drawing.shape[0]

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
    shading = scene.display.shading
    shading.show_cavity = shading.show_shadows = False
    for name in dir(scene.render):  # dates and render times would make identical renders differ
        if name.startswith('use_stamp'):
            setattr(scene.render, name, False)
    camera = bpy.data.objects.new('Review', bpy.data.cameras.new('Review'))
    scene.collection.objects.link(camera)
    scene.camera = camera
    camera.data.type, camera.data.clip_end = 'ORTHO', 5000
    camera.data.sensor_fit = 'HORIZONTAL'
    camera.data.ortho_scale = WIDTH * cm
    for obj in (o for level in levels[1:] for o in level):
        obj.hide_render = True
    wires = []
    for obj in levels[0]:
        wire = obj.copy()
        scene.collection.objects.link(wire)
        wire.modifiers.new('Wire', 'WIREFRAME').thickness = .5
        wire.color, obj.color = (0, 0, 0, 1), (.75, .75, .75, 1)
        wires.append(wire)

    def shoot(view, mode):
        # Unlit, so the material view shows the stored pigment and can be compared with the drawing.
        shading.light, shading.color_type = ('FLAT', 'VERTEX') if mode == 'material' else ('STUDIO', 'OBJECT')
        for wire in wires:
            wire.hide_render = mode != 'wireframe'
        path = out / f'{view}_{mode}.png'
        scene.render.filepath = str(path)
        bpy.ops.render.render(write_still=True)
        return pixels(path)

    def review():
        coords = np.vstack([evaluated(o)[0] for o in levels[0]])
        soles = evaluated(body)[0]
        soles = soles[soles[:, 2] < 5]
        middle = (soles.min(0) + soles.max(0)) / 2
        result = {'bounds_cm': [coords.min(0).round(2).tolist(), coords.max(0).round(2).tolist()], 'cameras': {}, 'silhouette': {}}
        columns = []
        for view, side in VIEWS.items():
            right = Vector((0, 0, 1)).cross(side)
            center = config['center_columns'].get(view)
            left = int(center - WIDTH / 2) if center else 0
            # The crop starts on a whole pixel, so the camera takes up the half pixel left over.
            shift = (left + WIDTH / 2 - center) * cm if center else 0
            # The drawing only fixes the feet, so the boots' midpoint is the shared horizontal origin.
            position = right * (Vector((middle[0], middle[1], 0)).dot(right) + shift) + side * 1000
            position.z = (floor - rows / 2) * cm
            camera.matrix_world = Matrix.Translation(position) @ Matrix((right, Vector((0, 0, 1)), side)).transposed().to_4x4()
            result['cameras'][view] = {'position_cm': [round(v, 3) for v in position], 'looks_toward': [round(-v, 3) for v in side],
                                       'ortho_width_cm': round(WIDTH * cm, 3)}
            shots = {mode: shoot(view, mode) for mode in ('material', 'clay', 'wireframe')}
            flat = {m: s[..., :3] * s[..., 3:] + 1 - s[..., 3:] for m, s in shots.items()}
            shape = shots['clay'][..., 3] > .5
            save(out / f'{view}_silhouette.png', np.repeat(np.where(shape, 0., 1.)[..., None], 3, 2))
            if center:
                crop = drawing[:, left:left + WIDTH]
                target = np.kron(drawing_mask(crop, floor), np.ones((SCALE, SCALE), bool))
                both, either = iou(target, shape)
                result['silhouette'][view] = {'intersection_px': both, 'union_px': either, 'iou': round(both / either, 4)}
                overlay = np.ones(target.shape + (3,))
                overlay[target & shape] = (.75, .75, .75)
                overlay[target & ~shape] = (.85, .15, .1)
                overlay[shape & ~target] = (.1, .35, .9)
                save(out / f'{view}_overlay.png', overlay)
                columns.append(np.vstack([np.kron(crop, np.ones((SCALE, SCALE, 1))), flat['material'], overlay, flat['wireframe']]))
        save(out / 'sheet.png', np.hstack(columns)[::2, ::2])
        return result

    misses = match_drawing(rig, weapon, config['pose'])
    result = review()
    result['wrist_target_miss_cm'] = misses

    files = [master, drawing_path, *sorted((ROOT / config['fbx']).glob('*')), *sorted((ROOT / config['unreal']).glob('*.uasset'))]
    manifest = {
        'blender': bpy.app.version_string, 'units': 'cm, Z up, faces -Y, origin on the floor between the feet',
        'cm_per_drawing_pixel': round(cm, 5), 'settings': config,
        'triangles_per_level': [sum(rest[o.name][1] for o in level) for level in levels],
        'rest_bounds_cm': {n: [v.min(0).round(2).tolist(), v.max(0).round(2).tolist()] for n, (v, _) in rest.items()},
        'max_bone_influences': influences, 'actions': actions,
        'bones': {b.name: b.parent.name if b.parent else None for b in rig.data.bones},
        'review': result, 'pieces': pieces, 'sha256': {str(f.relative_to(ROOT)): digest(f) for f in files},
    }
    assert digest(master) == before, 'the master changed'
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=1) + '\n')
    print('IOU', {v: s['iou'] for v, s in result['silhouette'].items()})
    print('MISS', misses, 'PIECES', {n: len(p) for n, p in pieces.items()})


# Self-check: identical shapes score 1, and a 10% taller shape must not.
_a = np.zeros((100, 100), bool)
_a[20:80, 30:70] = True
_b = _a.copy()
_b[14:20, 30:70] = True
assert iou(_a, _a) == (2400, 2400) and iou(_a, _b) == (2400, 2640)

if __name__ == '__main__':
    args = sys.argv[sys.argv.index('--') + 1:]
    main(Path(args[0]).resolve(), Path(args[1]).resolve())
