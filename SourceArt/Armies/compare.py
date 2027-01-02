"""Compare a unit's former model with its rebuild, side by side from the same cameras. Never saves either file.

Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/compare.py -- <former>.blend <its review.json> <new>.blend <its review.json> <output folder>

Writes views, facets, details and actions as images, and numbers.json. Each model keeps its own approved drawing pose.
Color views use one plain studio light for both. The game's light and camera need the engine.
"""
import json
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from gate import technical
from review import SCALE, VIEWS, WIDTH, Unit, digest, drawn, evaluated, judge, pixels, save

MOMENTS = {'Idle': (0,), 'Walk': (0, .25, .5, .75), 'Run': (0, .25, .5, .75), 'Guard': (0,), 'Hit': (.25, .6), 'Death': (.25, .5, 1)}
ATTACK = (.25, .36, .45, .5, .6, .72, .85)  # an attack is read closest around its hit
DETAILS = {  # view, then the box in shares of the figure's height: across from the middle, up from the floor
    'head': ('front', -.3, .3, .68, 1.04), 'head side': ('profile', -.45, .25, .68, 1.04), 'weapon arm': ('front', -.62, -.02, .42, 1.08),
    'waist': ('front', -.3, .3, .3, .66), 'back': ('rear', -.35, .35, .35, .85), 'boots': ('front', -.35, .35, -.02, .3)}


def paper(image):
    return image[..., :3] * image[..., 3:] + 1 - image[..., 3:]


def lit(unit, path):
    """Stored colors under a plain light. Unlit, a model whose shape is in its facets looks flat."""
    unit.shoot('material', path)
    unit.scene.display.shading.light = 'STUDIO'
    bpy.ops.render.render(write_still=True)
    return paper(pixels(path))


def fit(image, width, height):
    """Nearest-pixel resize, enough for a contact sheet."""
    rows, columns = (np.linspace(0, n - 1, m).round().astype(int) for n, m in zip(image.shape, (height, width)))
    return image[rows][:, columns]


def sheet(path, rows):
    edge = .55
    save(path, np.vstack([np.pad(np.hstack([np.pad(c, ((0, 0), (0, 4), (0, 0)), constant_values=edge) for c in row]), ((0, 4), (0, 0), (0, 0)), constant_values=edge) for row in rows]))


def detail(image, scale, config, name):
    view, left, right, low, high = DETAILS[name]
    tall, middle = config['floor_row'] - config['top_row'], WIDTH / 2
    top, bottom = (config['floor_row'] - share * tall for share in (high, low))
    box = [int(max(v, 0) * scale) for v in (top, bottom, middle + left * tall, middle + right * tall)]
    return fit(image[box[0]:box[1], box[2]:box[3]], 480, round(480 * (high - low) / (right - left)))


def study(master, config_path, scratch):
    """Everything measured and drawn for one model."""
    before = digest(master)
    bpy.ops.wm.open_mainfile(filepath=str(master))
    config = json.loads(config_path.read_text())
    unit = Unit(config)
    spec = json.loads((config_path.parent / 'Reference/spec.json').read_text())
    checks = judge(drawn(spec, config, unit.drawing), unit.measure(spec, scratch), spec, config, unit.cm)
    name = next(n for n in unit.actions if n.endswith('_Idle'))[2:-5]
    numbers = {
        'outline': {c['item']: c['iou'] for c in checks if c['check'] == 'outline'},
        'checks': {k: {s: sum(c['state'] == s for c in checks if c['check'] == k) for s in ('pass', 'fail', 'blocked')} for k in dict.fromkeys(c['check'] for c in checks)},
        'largest position error cm': max(abs(v) for c in checks if c['check'] == 'landmarks' for v in (c.get('error_cm') or {0: 0}).values()),
        'triangles': [sum(unit.rest[o.name][1] for o in level) for level in unit.levels],
        'vertices': [sum(len(o.data.vertices) for o in level) for level in unit.levels],
        'influences': max(len(v.groups) for level in unit.levels for o in level for v in o.data.vertices),
        'bones': sorted(b.name for b in unit.rig.data.bones), 'materials': sorted({m.name for o in unit.levels[0] for m in o.data.materials}),
        'defects': [c for c in technical(config, name) if c['state'] == 'fail'], 'actions': {}}
    pictures, crops = {}, {}
    for view in VIEWS:
        unit.pose(view)
        unit.aim(view)
        pictures['color', view] = lit(unit, scratch)
        for mode in ('clay', 'wireframe'):
            pictures[mode, view] = paper(unit.shoot(mode, scratch))
        if view in config['center_columns']:
            crops[view] = unit.drawing[:, unit.left:unit.left + WIDTH]
    middle, side = Vector((0, 0, config['height_cm'] * .5)), Vector((-.6, -1, .35)).normalized()
    right = Vector((0, 0, 1)).cross(side).normalized()
    unit.camera.data.type, unit.camera.data.ortho_scale = 'ORTHO', config['height_cm'] * 1.9
    unit.camera.matrix_world = Matrix.Translation(middle + side * 1000) @ Matrix((right, side.cross(right), side)).transposed().to_4x4()
    unit.scene.render.resolution_x = unit.scene.render.resolution_y = 190
    data = unit.rig.animation_data or unit.rig.animation_data_create()
    strips = {}
    for action in (*MOMENTS, *config['attacks']):
        data.action = bpy.data.actions[f'A_{name}_{action}']
        data.action_slot = data.action.slots[0]
        first, last = unit.actions[data.action.name]
        ends, low = [], 0.
        for frame in range(first, last + 1):
            unit.scene.frame_set(frame)
            points = np.vstack([evaluated(o)[0] for o in unit.levels[0]])
            low = min(low, float(points[:, 2].min()))
            if frame in (first, last):
                ends.append(points)
        numbers['actions'][action] = {'frames': last - first + 1, 'lowest cm': round(low, 2), 'first to last cm': round(float(np.abs(ends[0] - ends[1]).max()), 2)}
        strips[action] = []
        for share in MOMENTS.get(action, ATTACK):
            unit.scene.frame_set(round(first + share * (last - first)))
            strips[action].append(lit(unit, scratch))
    assert digest(master) == before, 'the model file changed'
    return {'config': config, 'numbers': numbers, 'pictures': pictures, 'drawing': crops, 'strips': strips}


def main(former, former_config, new, new_config, out):
    out.mkdir(parents=True, exist_ok=True)
    scratch = out / 'scratch.png'
    pair = [study(former, former_config, scratch), study(new, new_config, scratch)]
    scratch.unlink()
    drawing, blank = pair[1]['drawing'], np.ones((pair[1]['pictures']['clay', 'front'].shape[0] // SCALE, WIDTH, 3))
    sheet(out / 'views.png', [[drawing.get(v, blank) for v in VIEWS]] + [[m['pictures']['color', v][::SCALE, ::SCALE] for v in VIEWS] for m in pair])
    sheet(out / 'facets.png', [[m['pictures'][mode, v][::SCALE, ::SCALE] for v in VIEWS] for mode in ('clay', 'wireframe') for m in pair])
    config = pair[1]['config']
    sheet(out / 'details.png', [[detail(drawing[view], 1, config, n), *(detail(m['pictures']['color', view], SCALE, config, n) for m in pair)] for n, (view, *_) in DETAILS.items()])
    for group, actions in {'movement': ('Walk', 'Run'), 'combat': tuple(config['attacks']), 'other': ('Idle', 'Guard', 'Hit', 'Death')}.items():
        rows = [[s for a in ([action] if group != 'other' else actions) for s in m['strips'][a]] for action in (actions if group != 'other' else actions[:1]) for m in pair]
        sheet(out / f'actions_{group}.png', rows)
    (out / 'numbers.json').write_text(json.dumps({'former': pair[0]['numbers'], 'new': pair[1]['numbers'], 'same bones': pair[0]['numbers']['bones'] == pair[1]['numbers']['bones']}, indent=1) + '\n')
    print('COMPARED', out)


# Self-check: a crop of the head box must come from the top of the picture.
_page = np.zeros((724, WIDTH, 3))
_page[:300] = 1
assert detail(_page, 1, {'floor_row': 706, 'top_row': 44}, 'head').mean() > .8 > .1 > detail(_page, 1, {'floor_row': 706, 'top_row': 44}, 'boots').mean()

if __name__ == '__main__':
    main(*(Path(a).resolve() for a in sys.argv[sys.argv.index('--') + 1:]))
