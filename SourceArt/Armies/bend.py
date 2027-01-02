"""Stage 3 bend test: hard poses from two sides, and the pieces that come apart or pass through each other. Never saves the master.

Blender -b <unit>.blend --python-exit-code 1 -P SourceArt/Armies/bend.py -- <review.json> <output folder>

Needs the standard skeleton, a weapon in the right hand and a model built with shapes.py. Poses are cm in the scene, facing -Y.
"""
import json
import sys
from collections import defaultdict
from math import radians
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from review import match_drawing, pixels, reach, save, turn
from shapes import piece_id

# drop lowers the hips over flat feet; raise lifts both collarbones; turns are (bone, axis, degrees) from the hips up; action is a share of the unit's own clip
POSES = {
    'drawn': {},
    'crouch': {'drop': 24, 'turns': [('spine_01', 'X', 22), ('spine_02', 'X', 12), ('head', 'X', -25)]},
    'overhead': {'raise': 32, 'wrists': {'r': ((-58, -16, 214), (-1, -.4, 0)), 'l': ((58, -16, 214), (1, -.4, 0))}},
    'twist': {'turns': [('spine_01', 'Z', 28), ('spine_02', 'Z', 28), ('head', 'Z', -30)]},
    **{f'swing {round(share * 100)}%': {'action': (None, share)} for share in (.2, .35, .5, .7)},
    **{f'run {round(share * 100)}%': {'action': ('Run', share)} for share in (.35, .85)},
}
VIEWS = {'front': Vector((620, -900, 330)), 'back': Vector((-660, 880, 350))}
LOOSE, FLOOR = 1., -.5  # cm a neighbor may open up, and how deep a sole may sink


def swing(bone, axis, angle):
    """Turn a bone about its own joint, around an axis of the scene."""
    spot = Matrix.Translation(bone.head)
    bone.matrix = spot @ Matrix.Rotation(radians(angle), 4, axis) @ spot.inverted() @ bone.matrix
    bpy.context.view_layer.update()


def pose(rig, weapon, config, name):
    want = POSES[name]
    if 'action' in want:
        clip, share = want['action'][0] or config['attacks'][0], want['action'][1]
        clip = next(a for a in bpy.data.actions if a.name.endswith(f'_{clip}'))
        data = rig.animation_data or rig.animation_data_create()
        data.action, data.action_slot = clip, clip.slots[0]
        bpy.context.scene.frame_set(round(1 + share * (clip.frame_range[1] - 1)))
        return
    match_drawing(rig, weapon, config['pose'])
    for side, (wrist, elbow) in want.get('wrists', {}).items():
        swing(rig.pose.bones[f'clavicle_{side}'], 'Y', want['raise'] * (1 if side == 'r' else -1))
        reach(rig, side, Vector(wrist), Vector(elbow))
        rig.pose.bones[f'hand_{side}'].matrix_basis = Matrix()
        bpy.context.view_layer.update()
    ankles = {s: rig.pose.bones[f'foot_{s}'].head.copy() for s in 'rl'}
    hips = rig.pose.bones['pelvis']
    hips.matrix = Matrix.Translation((0, want.get('drop', 0) * .35, -want.get('drop', 0))) @ hips.matrix
    bpy.context.view_layer.update()
    for bone, axis, angle in want.get('turns', []):
        swing(rig.pose.bones[bone], axis, angle)
    for side, ankle in ankles.items():
        out = 1 if side == 'l' else -1
        miss = reach(rig, side, ankle, Vector((out * .45, -1, 0)), ('thigh', 'calf', 'foot')) if 'drop' in want else 0
        assert miss < .1, (name, 'a foot leaves the floor', miss)
        turn(rig.pose.bones[f'foot_{side}'], Matrix.Identity(3), ankle)


def pieces(objects, names):
    """The posed surface of every named piece, with the bone that moves it most."""
    found, graph = {}, bpy.context.evaluated_depsgraph_get()
    for obj in objects:
        mesh, groups = obj.evaluated_get(graph).data, [g.name for g in obj.vertex_groups]
        where, faces = [obj.matrix_world @ v.co for v in mesh.vertices], defaultdict(list)
        for face, number in zip(obj.data.polygons, obj.data.attributes['piece'].data):
            faces[number.value].append(tuple(face.vertices))
        for number, chosen in faces.items():
            weight = defaultdict(float)
            for v in {v for f in chosen for v in f}:
                for g in obj.data.vertices[v].groups:
                    weight[groups[g.group]] += g.weight
            used = sorted({v for f in chosen for v in f})
            spot = {v: i for i, v in enumerate(used)}
            points = [where[v] for v in used]
            found[names.get(number, str(number))] = (max(weight, key=weight.get), points, BVHTree.FromPolygons(points, [[spot[v] for v in f] for f in chosen]))
    return found


def touching(found):
    """Pairs that meet and follow different bones. Two names on one continuous surface share corners and do not count."""
    corners = {n: {tuple(p) for p in points} for n, (_, points, _) in found.items()}
    return {(a, b) for a in found for b in found if a < b and found[a][0] != found[b][0] and not corners[a] & corners[b] and found[a][2].overlap(found[b][2])}


def gap(a, b):
    return min(min(tree.find_nearest(p)[3] for p in points) for (_, points, _), (_, _, tree) in ((a, b), (b, a)))


def main(config_path, out):
    config, out = json.loads(Path(config_path).read_text()), Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    rig = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    rig.data.pose_position = 'POSE'
    objects = [o for o in bpy.data.objects if o.type == 'MESH' and o.name.endswith('_LOD0')]
    weapon = next(o for o in objects if o.name.startswith(config['weapon']))
    names = {piece_id(n): n for group in ('parts', 'points', 'slices') for rule in config[group].values() for n in rule.get('pieces', [])}
    names |= {piece_id(n): n for n in config.get('other_pieces', [])}
    scene, camera = bpy.context.scene, bpy.data.objects.new('Bend', bpy.data.cameras.new('Bend'))
    scene.collection.objects.link(camera)
    scene.camera, camera.data.clip_end, camera.data.type, camera.data.ortho_scale = camera, 5000, 'ORTHO', 330
    scene.render.engine, scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = 'BLENDER_WORKBENCH', 620, 620, 100
    shading = scene.display.shading
    shading.light, shading.color_type, shading.show_shadows, shading.background_type = 'STUDIO', 'VERTEX', True, 'WORLD'
    scene.world = scene.world or bpy.data.worlds.new('Bend')
    scene.world.color, scene.view_settings.view_transform, scene.view_settings.exposure, shading.show_specular_highlight = (.8, .8, .8), 'Standard', .9, False
    report, rows, before = {}, defaultdict(list), None
    for name in POSES:
        pose(rig, weapon, config, name)
        found = pieces(objects, names)
        now = touching(found)
        before = now if before is None else before
        loose = {f'{a} | {b}': round(gap(found[a], found[b]), 1) for a, b in sorted(before - now)}
        report[name] = {'lowest_cm': round(min(p.z for _, points, _ in found.values() for p in points), 1),
                        'came_loose_cm': {k: v for k, v in loose.items() if v > LOOSE},
                        'new_contacts': [f'{a} | {b}' for a, b in sorted(now - before)]}
        print('BEND', name, json.dumps(report[name]))
        for view, spot in VIEWS.items():
            camera.location = spot
            camera.rotation_euler = (Vector((0, -12, 130)) - spot).to_track_quat('-Z', 'Y').to_euler()
            scene.render.filepath = str(out / f'{name.replace(" ", "_")}_{view}.png')
            bpy.ops.render.render(write_still=True)
            rows[view].append(pixels(scene.render.filepath)[..., :3])
    save(out / 'sheet.png', np.vstack([np.hstack(r) for r in rows.values()])[::2, ::2])
    (out / 'bend.json').write_text(json.dumps(report, indent=2) + '\n')
    sunk = [n for n, r in report.items() if r['lowest_cm'] < FLOOR]
    print('BEND DONE', out, '| below the floor:', sunk)


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:][:2])
