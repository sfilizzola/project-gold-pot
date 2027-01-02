"""Stage 6: make LOD1 to LOD3 from the close model, check every action at every level and draw them.

Blender -b Ent.blend --python-exit-code 1 -P lods.py -- <output folder> [--save]

The Ent is one supplied mesh, so the shared distance.py, which works on named pieces, cannot be used.
--save stores the levels in Ent.blend.
"""
import json
import sys
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE.parents[1])]
import pose
from build import face_colors
from gate import surface
from motion import SUNK

TRIANGLES = (4400, 2200, 1100)  # about a half, a quarter and an eighth of the close model
PIXELS = (270, 140, 70)  # figure height at 1080 lines when Unreal changes to LOD1, LOD2 and LOD3
SHOWN = ('Guard', 'Run', 'Smash')


def triangles(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def make(close, level, most):
    obj = close.copy()
    obj.data = close.data.copy()
    obj.name = obj.data.name = f'Ent_Body_LOD{level}'
    where = bpy.data.collections.new(f'LOD{level}')
    bpy.context.scene.collection.children.link(where)
    where.objects.link(obj)
    obj.modifiers.clear()
    simpler = obj.modifiers.new('Simplify', 'DECIMATE')
    simpler.ratio, simpler.use_collapse_triangulate = most / triangles(close), True
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=simpler.name)
    mesh = obj.data
    for v in mesh.vertices:
        v.co.z = max(v.co.z, 0)
    for v in mesh.vertices:  # at most four bones each, adding up to one
        kept = sorted(((g.weight, g.group) for g in v.groups), reverse=True)[:4]
        total = sum(w for w, _ in kept)
        for i in [g.group for g in v.groups]:
            obj.vertex_groups[i].remove([v.index])
        for weight, i in kept:
            obj.vertex_groups[i].add([v.index], weight / total, 'REPLACE')
    colors = face_colors(mesh)
    for p in mesh.polygons:
        p.use_smooth = False
        for i in p.loop_indices:
            mesh.color_attributes['Color'].data[i].color = (*colors[p.index], 0)
    obj.parent = close.parent
    obj.modifiers.new('Armature', 'ARMATURE').object = close.parent
    return obj


def main(out, *flags):
    out = Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    for level in (1, 2, 3):
        if old := bpy.data.collections.get(f'LOD{level}'):
            for obj in list(old.objects):
                bpy.data.meshes.remove(obj.data)
            bpy.data.collections.remove(old)
    rig, close = bpy.data.objects['Ent'], bpy.data.objects['Ent_Body_LOD0']
    tracks = rig.animation_data
    for track in tracks.nla_tracks:
        track.mute = True
    rig.data.pose_position = 'REST'
    levels = [close, *[make(close, i, most) for i, most in enumerate(TRIANGLES, 1)]]
    rig.data.pose_position = 'POSE'
    bpy.context.view_layer.update()

    def show(shown):
        for i, obj in enumerate(levels):
            obj.hide_viewport = obj.hide_render = i != shown
        bpy.context.view_layer.update()

    def play(name, frame):
        action = bpy.data.actions[f'A_Ent_{name}']
        tracks.action, tracks.action_slot = action, action.slots[0]
        bpy.context.scene.frame_set(frame)

    report, faults = {}, []
    for level, obj in enumerate(levels):
        show(level)
        report[f'LOD{level}'] = about = {'triangles': triangles(obj), 'defects': {k: v for k, v in (surface(obj) or {}).items() if v} if level else {}, 'lowest_cm': {}}
        for action in sorted(bpy.data.actions, key=lambda a: a.name):
            name, low = action.name.rsplit('_', 1)[1], 99.0
            for frame in range(int(action.frame_range[0]), int(action.frame_range[1]) + 1):
                play(name, frame)
                evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
                low = min(low, min(v.co.z for v in evaluated.data.vertices))
            about['lowest_cm'][name] = round(low, 2)
            if low < SUNK:
                faults.append(f'LOD{level} {name} sinks {low:.1f} cm')
        print('LEVEL', level, json.dumps(about))
    (out / 'distance.json').write_text(json.dumps(report, indent=1) + '\n')

    view = pose.studio(480)
    poses = [('Guard', 1), ('Run', 9), ('Smash', 29)]
    rows = []
    for name, frame in poses:
        play(name, frame)
        rows.append([(show(i), pose.shoot(view, pose.VIEWS[v], out / '_.png'))[1] for v in ('threequarter', 'game') for i in range(4)])
    pose.save(out / 'levels.png', rows)
    for level, tall in enumerate(PIXELS, 1):  # the two levels on either side of each switch, at the size where it happens
        bpy.context.scene.render.resolution_x = bpy.context.scene.render.resolution_y = round(tall * 560 / 400)
        rows = []
        for name, frame in poses:
            play(name, frame)
            rows.append([(show(i), pose.shoot(view, pose.VIEWS[v], out / '_.png'))[1] for v in ('threequarter', 'game') for i in (level - 1, level)])
        pose.save(out / f'switch_{level}.png', rows)
    (out / '_.png').unlink()
    assert not faults, faults
    if '--save' in flags:
        show(0)
        for name in ('View', 'Floor'):
            bpy.data.objects.remove(bpy.data.objects[name])
        for i, obj in enumerate(levels):
            obj.hide_viewport = obj.hide_render = False
            bpy.data.collections[f'LOD{i}'].hide_viewport = bpy.data.collections[f'LOD{i}'].hide_render = i > 0
        tracks.action = None
        for track in tracks.nla_tracks:
            track.mute = False
        bpy.context.scene.frame_set(1)
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(HERE / 'Ent.blend'), compress=True)
        print('SAVED')


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
