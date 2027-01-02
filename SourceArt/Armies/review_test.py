"""Break copies of a unit on purpose and prove review.py notices. Everything happens in memory.

Blender -b --python-exit-code 1 -P SourceArt/Armies/review_test.py -- <master>.blend <review.json> [report.json]

The untouched model is the target, so any failure comes from the damage and not from an old difference with the drawing.
"""
import json
import sys
import tempfile
from pathlib import Path

import bmesh
import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from review import Unit, digest, drawn, judge
from shapes import piece_id


def shift(bones, offset):
    """Move everything carried by these bones, following the weights so joints stay connected."""
    def change(unit_config, meshes):
        for obj in meshes:
            groups = {obj.vertex_groups[b].index for b in bones if b in obj.vertex_groups}
            for v in obj.data.vertices:
                share = sum(g.weight for g in v.groups if g.group in groups)
                for axis in range(3):
                    v.co[axis] += offset[axis] * share
    return change


def both(*changes):
    return lambda config, meshes: [c(config, meshes) for c in changes]


def taller(config, meshes):
    for obj in meshes:
        for v in obj.data.vertices:
            v.co.z *= 1.05


def longer_boots(config, meshes):
    for obj in meshes:
        groups = {obj.vertex_groups[b].index for b in ('foot_l', 'foot_r') if b in obj.vertex_groups}
        for v in obj.data.vertices:
            v.co.y *= 1 + .4 * sum(g.weight for g in v.groups if g.group in groups)


def faces(obj, part):
    """Faces of a part, found the same way the checks find them."""
    return PARTS[part][obj.name]


def remove(part):
    def change(config, meshes):
        for obj in meshes:
            mesh = bmesh.new()
            mesh.from_mesh(obj.data)
            mesh.faces.ensure_lookup_table()
            bmesh.ops.delete(mesh, geom=[mesh.faces[i] for i in np.flatnonzero(faces(obj, part))], context='FACES')
            mesh.to_mesh(obj.data)
            mesh.free()
    return change


def paint(part, listed):
    def change(config, meshes):
        for obj in meshes:
            for i in np.flatnonzero(faces(obj, part)):
                for loop in obj.data.polygons[i].loop_indices:
                    obj.data.color_attributes['Color'].data[loop].color_srgb = (0x1c / 255, 0x2b / 255, 0xa6 / 255, 1)
        if listed:
            config['parts'][part]['colors'] = config['parts'][part]['colors'] + ['#1c2ba6']
    return change


def arm(side):
    return [f'{b}_{side}' for b in ('clavicle', 'upperarm', 'lowerarm', 'hand')]


def named(config, meshes):
    """Name every part as shapes.py does and find them by name alone, as on a rebuilt model."""
    for obj in meshes:
        names = obj.data.attributes.new('piece', 'INT', 'FACE')
        for part in PARTS:
            for i in np.flatnonzero(faces(obj, part)):
                names.data[i].value = piece_id(part)
    config['parts'] = {part: {'pieces': [part]} for part in config['parts']}


# name: (damage, checks that must fail, checks that must still pass)
STEADY = ['sections: boot foot right, front', 'landmarks: ankle right, front', 'equipment: boot left, rear']
CONTROLS = {
    'untouched copy': (lambda config, meshes: None, [], STEADY),
    'untouched copy, parts found by name': (named, [], STEADY),
    'shoulders 8 cm wider on each side': (both(shift(arm('l'), (8, 0, 0)), shift(arm('r'), (-8, 0, 0))),
                                          ['sections: shoulders with pauldron, front', 'outline: front'], STEADY + ['landmarks: crown, front']),
    'height 5% taller': (taller, ['landmarks: crown, front', 'landmarks: chin, front', 'outline: front'], ['sections: boot foot right, front']),
    'left forearm and hand 12 cm longer': (shift(['hand_l'], (0, 0, -12)), ['landmarks: fist center left, front'], STEADY + ['landmarks: fist center right, front']),
    'boots 40% longer': (longer_boots, ['sections: boot foot right, profile', 'landmarks: toe, profile'], ['landmarks: crown, front', 'landmarks: nose tip, profile', 'equipment: buckle, profile']),
    'feet 8 cm too far forward': (shift(['foot_l', 'foot_r'], (0, -8, 0)), ['landmarks: toe, profile', 'landmarks: heel, profile'], ['landmarks: nose tip, profile', 'equipment: buckle, profile']),
    'pauldron 8 cm too high': (shift(['clavicle_l'], (0, 0, 8)), ['equipment: pauldron, front', 'equipment: pauldron, rear'], STEADY + ['equipment: buckle, front']),
    'buckle missing': (remove('buckle'), ['equipment: buckle'], STEADY + ['outline: front', 'equipment: pauldron, front']),
    'front cloth painted blue': (paint('front cloth', True), ['color: front cloth'], STEADY + ['outline: front', 'color: rear cloth']),
    'unlisted blue part': (paint('front cloth', False), ['unexpected parts: all', 'equipment: front cloth'], STEADY + ['outline: front']),
}


def measured(master, config_text, spec, change):
    bpy.ops.wm.open_mainfile(filepath=str(master))
    config = json.loads(config_text)
    change(config, [o for o in bpy.context.scene.objects if o.type == 'MESH' and o.name.endswith('_LOD0')])
    unit = Unit(config)
    with tempfile.TemporaryDirectory() as folder:
        return unit, config, unit.measure(spec, Path(folder) / 'parts.png')


master, config_path, *report = [Path(p).resolve() for p in sys.argv[sys.argv.index('--') + 1:]]
before, config_text = digest(master), config_path.read_text()
spec = json.loads((config_path.parent / 'Reference/spec.json').read_text())
unit, config, good = measured(master, config_text, spec, lambda *_: None)
PARTS, cm = {name: {n: v.copy() for n, v in part.items()} for name, part in unit.parts.items()}, unit.cm
drawing = drawn(spec, config, unit.drawing)
states = {c['state'] for c in judge(drawing, drawing, spec, config, cm)}
assert states <= {'pass', 'not_applicable'}, 'the drawing must match itself'

results, wrong = [], []
for name, (change, must_fail, must_pass) in CONTROLS.items():
    _, config, broken = measured(master, config_text, spec, change)
    checks = {f"{c['check']}: {c['item']}": c for c in judge(good, broken, spec, config, cm)}
    failed = [k for k, c in checks.items() if c['state'] == 'fail']
    missed = [k for k in must_fail if k not in failed]
    alarms = [k for k in must_pass if checks[k]['state'] != 'pass'] + (failed if not must_fail else [])
    wrong += missed + alarms
    results.append({'damage': name, 'caught': not missed, 'must_fail': must_fail, 'missed': missed, 'false_alarms': alarms, 'all_failed': failed,
                    'iou': {k[9:]: c['iou'] for k, c in checks.items() if k.startswith('outline')}})
    print('CONTROL', 'WRONG' if missed or alarms else 'OK', name, '| missed', missed, '| false alarms', alarms, '| failed', len(failed), results[-1]['iou'], failed)
assert digest(master) == before, 'the master changed'
if report:
    report[0].write_text(json.dumps(results, indent=1) + '\n')
assert not wrong, wrong
print('REVIEW TEST OK')
