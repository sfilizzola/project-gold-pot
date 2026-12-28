"""Run in background Blender with a single new master open. Writes its checks JSON."""
import json
from pathlib import Path

import bmesh
import bpy

path = Path(bpy.data.filepath)
scene = bpy.context.scene
rigs = [o for o in scene.objects if o.type == 'ARMATURE']
meshes = [o for o in scene.objects if o.type == 'MESH']
assert scene.render.fps == 30 and abs(scene.unit_settings.scale_length - .01) < .00001
assert len(rigs) == (2 if path.stem == 'Goblin_Wolf_Rider' else 1)
counts = []
for level in range(4):
    parts = [o for o in meshes if o.name.endswith(f'_LOD{level}')]
    assert len(parts) == len(rigs) + 1
    counts.append(sum(len(f.vertices) - 2 for o in parts for f in o.data.polygons))
    for obj in parts:
        assert obj.parent in rigs and obj.data.color_attributes.get('Color')
        assert all(g.name in obj.parent.data.bones for g in obj.vertex_groups)
        assert all(1 <= len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < .001
                   for v in obj.data.vertices), obj.name
        mesh = bmesh.new()
        mesh.from_mesh(obj.data)
        assert all(e.is_manifold for e in mesh.edges), obj.name
        assert all(f.calc_area() > 1e-6 for f in mesh.faces), obj.name
        mesh.free()
assert all(a > b for a, b in zip(counts, counts[1:]))

graph = bpy.context.evaluated_depsgraph_get()
clips = {}
for rig in rigs:
    rig.animation_data.use_nla = False
for move in sorted({a.name.split('_')[-1] for a in bpy.data.actions}):
    ends = set()
    for rig in rigs:
        prefix = rig.name if len(rigs) > 1 else path.stem
        action = bpy.data.actions[f'A_{prefix}_{move}']
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        ends.add(int(action.frame_range[1]))
    assert len(ends) == 1
    end = ends.pop()
    low = float('inf')
    for frame in range(1, end + 1):
        scene.frame_set(frame)
        for obj in meshes:
            if obj.name.endswith('_LOD0'):
                evaluated = obj.evaluated_get(graph)
                low = min(low, min((evaluated.matrix_world @ v.co).z for v in evaluated.data.vertices))
    assert low >= -.05, (move, low)
    clips[move] = dict(last_frame=end, minimum_z_cm=round(low, 3))
assert len(clips) == 7
path.with_suffix('.checks.json').write_text(json.dumps(dict(triangles=counts, clips=clips), indent=2) + '\n')
print(path.stem, counts, 'PASS')
