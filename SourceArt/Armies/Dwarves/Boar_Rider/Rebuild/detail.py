"""Stage 6: make LOD1 to LOD3 and play every action on every level.

Blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/detail.py -- <output folder> [--save]

The unit keeps Meshy's texture in the game, so the levels are plain reductions of the close mesh that keep its texture coordinates.
"""
import json
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
import pose

TRIANGLES = None, 3800, 1800, 900  # boar, rider and hammer together; the close level is the shape as supplied
KEEP = {'SK_Boar': 1, 'SK_Rider': 1.15, 'Hammer': 2.5}  # the rider and the hammer outline stay longest
AROUND = [Vector((0, -1000, 150)), Vector((1000, 0, 150)), Vector((0, 1000, 200)), pose.VIEWS['game']]
PIXELS = (435, 220, 110)  # figure height at 1080 lines when the game changes to LOD1, LOD2 and LOD3
TALL = 221


def triangles(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def finish(obj):
    """At most four bones a vertex, and the color attribute the exporter asks for, which the textured material does not read."""
    for v in obj.data.vertices:
        if len(v.groups) > 4:
            kept = sorted(((g.weight, g.group) for g in v.groups), reverse=True)
            for _, i in kept[4:]:
                obj.vertex_groups[i].remove([v.index])
            for w, i in kept[:4]:
                obj.vertex_groups[i].add([v.index], w / sum(w for w, _ in kept[:4]), 'REPLACE')
    if 'Color' not in obj.data.color_attributes:
        layer = obj.data.color_attributes.new('Color', 'BYTE_COLOR', 'CORNER')
        for corner in layer.data:
            corner.color = (1, 1, 1, 0)  # alpha is how metallic: none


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
    levels = [close]
    for level in range(1, 4):
        ratio = TRIANGLES[level] / sum(map(triangles, close))
        levels.append([reduced(o, level, ratio) for o in close])
    for obj in sum(levels, []):
        finish(obj)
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

    camera = pose.studio()  # draws with the texture

    def draw(level, spot, name, frame, scale=330):
        show(level)
        play(name, frame)
        return pose.shoot(camera, spot, out / '_.png', scale=scale)

    size = bpy.context.scene.render
    size.resolution_x = size.resolution_y = 700
    spots = [pose.VIEWS['threequarter'], pose.VIEWS['game']]
    pose.save(out / 'levels.png', [[draw(level, spot, 'Idle', 1, 270) for level in range(4)] for spot in spots])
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
