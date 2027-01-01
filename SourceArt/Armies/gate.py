"""Run every automatic check a stage of the art guide needs and say whether the unit is ready for that gate. Never saves the master.

Blender -b <unit>.blend --python-exit-code 1 -P SourceArt/Armies/gate.py -- <2a | 2b | 3 | 5 | 6> <review.json> <output folder>

READY means the automatic part is done. It is never an approval: the output lists what a person must still judge.
See Quality_Gates.md for the limits and for how the owner accepts a difference.
"""
import json
import re
import sys
from pathlib import Path

import bmesh
import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
import review

LIKENESS = ['outline', 'landmarks', 'sections']
MODEL = [*LIKENESS, 'equipment', 'color', 'unexpected parts', 'surface', 'material', 'triangles']
STAGES = {  # automatic checks, then what only a person can judge
    '2a': (LIKENESS, ['overlays from front, side and back', 'formation beside existing figures', 'follow view', 'owner approves silhouette and proportions']),
    '2b': (MODEL, ['detail review table in the guide', 'each must-match feature', 'review by an agent that did not build the model', 'owner approves the finished likeness']),
    '3': ([*MODEL, 'weights'], ['crouch, arm overhead, twist and full swing from two sides', 'no collapsed joints or parts passing through the body']),
    '5': ([*MODEL, 'weights', 'actions'], ["the unit's own motion verifier", 'every action beside its reference', 'owner approves the motion']),
    '6': ([*MODEL, 'weights', 'actions', 'levels'], ['same pose comparison at intended screen sizes', 'motion verifier at every level']),
}


def budget(figure):
    """Triangle ranges for LOD0 to LOD3, read from the technical settings so they are written down once."""
    row = re.search(rf'^\| {re.escape(figure)} \|(.+)\|$', (Path(__file__).parent / 'Army_Art_Technical.md').read_text(), re.M)
    assert row, f'no triangle range for {figure!r} in Army_Art_Technical.md'
    return [[int(n.replace(',', '')) for n in cell.split('–')] for cell in row[1].split('|')]


def surface(obj):
    """Defects of each separate closed piece, which a check of the joined mesh as a whole would miss."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    found = {'open or shared edges': sum(len(e.link_faces) != 2 for e in mesh.edges), 'mixed winding': sum(len(e.link_faces) == 2 and not e.is_contiguous for e in mesh.edges),
             'empty faces': sum(f.calc_area() < 1e-6 for f in mesh.faces), 'loose points': sum(not v.link_faces for v in mesh.verts),
             'duplicate faces': len(mesh.faces) - len({frozenset(v.index for v in f.verts) for f in mesh.faces}), 'inside-out pieces': 0}
    left = set(mesh.faces)
    while left:
        piece, edge = set(), [left.pop()]
        while edge:
            face = edge.pop()
            piece.add(face)
            near = {f for v in face.verts for f in v.link_faces} & left
            left -= near
            edge += near
        volume = sum(f.verts[0].co.dot(a.co.cross(b.co)) for f in piece for a, b in zip(f.verts[1:], f.verts[2:]))
        found['inside-out pieces'] += volume <= 0
    mesh.free()
    return {k: int(v) for k, v in found.items() if v}


def technical(config, unit):
    """Checks that do not need the drawing."""
    checks = []

    def add(kind, item, good, **detail):
        checks.append({'check': kind, 'item': item, 'state': 'pass' if good else 'fail', **detail})

    scene, rig = bpy.context.scene, next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
    levels = [[o for o in scene.objects if o.type == 'MESH' and o.name.endswith(f'_LOD{i}')] for i in range(4)]
    meshes = [o for level in levels for o in level]
    for obj in meshes:
        defects = surface(obj)
        add('surface', obj.name, not defects, **defects)
        shares = [[g.weight for g in v.groups if g.weight > 0] for v in obj.data.vertices]
        faults = {'not adding up to 1': sum(abs(sum(s) - 1) > .001 for s in shares), 'over 4 bones': sum(len(s) > 4 for s in shares)}
        unknown = [g.name for g in obj.vertex_groups if g.name not in rig.data.bones]
        add('weights', obj.name, not any(faults.values()) and not unknown, **faults, unknown_bones=unknown)
    used = {m.name if m else None for o in meshes for m in o.data.materials}
    add('material', 'all', len(used) == 1 and all(len(o.data.materials) == 1 and 'Color' in o.data.color_attributes for o in meshes), materials=sorted(map(str, used)))
    counts, ranges = [sum(len(f.vertices) - 2 for o in level for f in o.data.polygons) for level in levels], budget(config['figure'])
    for i, (count, (low, high)) in enumerate(zip(counts, ranges)):
        # The guide lets a lighter model pass, so only the top of the range is a limit.
        add('triangles' if i == 0 else 'levels', f'LOD{i}', 0 < count <= high, triangles=count, range=[low, high], **({'note': 'below the range'} if count < low else {}))
    add('levels', 'each simpler than the last', all(a > b for a, b in zip(counts, counts[1:])) and len({len(level) for level in levels}) == 1, triangles=counts)
    have, need = {a.name for a in bpy.data.actions}, {f'A_{unit}_{n}' for n in ['Idle', 'Walk', 'Run', 'Guard', 'Hit', 'Death', *config['attacks']]}
    add('actions', 'all', have == need and scene.render.fps == 30, missing=sorted(need - have), not_listed=sorted(have - need), fps=scene.render.fps)
    return checks


def verdict(stage, checks, config):
    """Sort the checks a stage needs. Nothing is averaged, and a check that never ran keeps the gate closed."""
    needs, people = STAGES[stage]
    accepted = config.get('accepted', {})
    for name, reason in accepted.items():
        assert not name.startswith('outline'), 'the outline minimum cannot be waived here'
        assert re.search(r'\d{4}-\d\d-\d\d', reason), f'{name}: give the date of the owner\'s answer'
    later = config.get('detail_points', []) if stage == '2a' else []
    result = {'stage': stage, 'open': [], 'accepted': {}, 'left_for_later': [], 'did_not_run': [k for k in needs if k not in {c['check'] for c in checks}], 'for_people': people}
    for c in checks:
        name = f"{c['check']}: {c['item']}"
        if c['check'] not in needs or c['state'] in ('pass', 'not_applicable'):
            continue
        if c['check'] == 'landmarks' and c['item'].rsplit(', ', 1)[0] in later or c['item'] in later:
            result['left_for_later'].append(name)
        elif name in accepted and c['state'] == 'fail':
            result['accepted'][name] = accepted[name]
        else:
            result['open'].append(f'{name} ({c["state"]})')
    result['accepted_but_not_failing'] = sorted(set(accepted) - set(result['accepted']))
    result['result'] = 'NOT READY' if result['open'] or result['did_not_run'] else 'READY'
    return result


def run(stage, config_path, out):
    config, unit = json.loads(config_path.read_text()), Path(bpy.data.filepath).stem
    checks = technical(config, unit)  # first, because the review adds wireframe copies to the scene
    checks += review.main(config_path, out)
    result = verdict(stage, checks, config)
    (out / f'gate_{stage}.json').write_text(json.dumps({**result, 'checks': checks}, indent=1) + '\n')
    for line in result['open']:
        print('OPEN', line)
    print('GATE', stage, result['result'], f"| {len(result['open'])} open, {len(result['accepted'])} accepted, {len(result['left_for_later'])} left for later, did not run: {result['did_not_run']}")
    print('STILL NEEDS A PERSON:', '; '.join(result['for_people']))


if __name__ == '__main__':
    stage, config_path, out = sys.argv[sys.argv.index('--') + 1:]
    assert stage in STAGES, f'stage must be one of {list(STAGES)}'
    run(stage, Path(config_path).resolve(), Path(out).resolve())
