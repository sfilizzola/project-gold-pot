"""Prove that gate.py stays closed when it should. Works on copies in memory.

Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/gate_test.py -- <master>.blend <review.json>
"""
import json
import sys
from pathlib import Path

import bmesh
import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from gate import STAGES, budget, technical, verdict
from review import digest

master, config_path = (Path(p).resolve() for p in sys.argv[sys.argv.index('--') + 1:])
config, before = json.loads(config_path.read_text()), digest(master)


def edit(change):
    """Apply a bmesh change to the close-up body."""
    def damage(body):
        mesh = bmesh.new()
        mesh.from_mesh(body.data)
        mesh.faces.ensure_lookup_table()
        change(mesh)
        mesh.to_mesh(body.data)
        mesh.free()
    return damage


def flip_piece(mesh):
    piece, edge = set(), [mesh.faces[0]]
    while edge:
        face = edge.pop()
        piece.add(face)
        edge += {f for v in face.verts for f in v.link_faces} - piece - set(edge)
    bmesh.ops.reverse_faces(mesh, faces=list(piece))


def fifth_bone(body):
    for group in list(body.vertex_groups)[:5]:
        group.add([0], .2, 'REPLACE')


DAMAGE = {  # name: (damage, the only kinds of check that may fail)
    'untouched': (lambda body: None, set()),
    'hole in the mesh': (edit(lambda m: bmesh.ops.delete(m, geom=[m.faces[0]], context='FACES_ONLY')), {'surface'}),
    'one piece inside out': (edit(flip_piece), {'surface'}),
    'loose point': (edit(lambda m: m.verts.new((0, 0, 0))), {'surface', 'weights'}),
    'too many triangles': (edit(lambda m: bmesh.ops.subdivide_edges(m, edges=m.edges[:], cuts=1, use_grid_fill=True)), {'triangles'}),
    'weights not adding up': (lambda body: setattr(body.data.vertices[0].groups[0], 'weight', body.data.vertices[0].groups[0].weight / 2), {'weights'}),
    'five bones on one point': (fifth_bone, {'weights'}),
    'second material': (lambda body: body.data.materials.append(bpy.data.materials.new('Extra')), {'material'}),
    'no color attribute': (lambda body: body.data.color_attributes.remove(body.data.color_attributes['Color']), {'material'}),
    'Walk missing': (lambda body: bpy.data.actions.remove(bpy.data.actions[f'A_{unit}_Walk']), {'actions'}),
    'scratch action left in': (lambda body: bpy.data.actions.new('BendTest'), {'actions'}),
    'far version missing': (lambda body: [bpy.data.objects.remove(o) for o in list(bpy.context.scene.objects) if o.name.endswith('_LOD3')], {'levels'}),
}
wrong = []
for name, (damage, expected) in DAMAGE.items():
    bpy.ops.wm.open_mainfile(filepath=str(master))
    unit = next(a.name for a in bpy.data.actions if a.name.endswith('_Walk'))[2:-5]  # a kept former master is called Original.blend
    damage(next(o for o in bpy.context.scene.objects if o.type == 'MESH' and o.name.endswith('_LOD0') and not o.name.startswith(config['weapon'])))
    failed = {c['check'] for c in technical(config, unit) if c['state'] == 'fail'}
    print('DAMAGE', 'OK' if failed == expected else 'WRONG', name, sorted(failed))
    wrong += [name] * (failed != expected)
assert not wrong, wrong
assert digest(master) == before, 'the master changed'

# The decision itself, on made-up results.
good = [{'check': k, 'item': 'all', 'state': 'pass'} for k in STAGES['6'][0]]
fail, blocked = {'check': 'color', 'item': 'belt', 'state': 'fail'}, {'check': 'equipment', 'item': 'ears', 'state': 'blocked'}
plain, yes = {}, {'accepted': {'color: belt': 'Owner, 2026-12-31: darker on purpose'}}
assert all(verdict(s, good, plain)['result'] == 'READY' for s in STAGES)
assert verdict('2b', [*good, fail], plain)['result'] == 'NOT READY'
assert verdict('2b', [*good, fail], yes)['result'] == 'READY' and verdict('2b', [*good, fail], yes)['accepted']
assert verdict('2a', [*good, fail], plain)['result'] == 'READY', 'color does not belong to the rough shape'
assert verdict('2b', [*good, blocked], {'accepted': {'equipment: ears': 'Owner, 2026-12-31: fine'}})['result'] == 'NOT READY', 'a check that could not run cannot be accepted'
assert verdict('2b', good[1:], plain)['did_not_run'] == ['outline']
eye = {'check': 'landmarks', 'item': 'eye left, front', 'state': 'fail'}
assert [verdict(s, [*good, eye], {'detail_points': ['eye left']})['result'] for s in ('2a', '2b')] == ['READY', 'NOT READY']
for bad in ({'outline: front': 'Owner, 2026-12-31'}, {'color: belt': 'looks fine'}):
    try:
        verdict('2b', good, {'accepted': bad})
    except AssertionError:
        continue
    raise SystemExit(f'accepted without authority: {bad}')
assert budget('Standard infantry')[0] == [6000, 10000] and len(budget('Large creature')) == 4
print('GATE TEST OK')
