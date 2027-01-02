"""Turn positions read off an approved drawing into a measured specification with annotated views.

Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/reference.py -- <review.json> <reference.json> <output folder>

review.json holds the calibration. reference.json holds what a person or agent read, in drawing pixels:
  landmarks  name: {status, views: {view: [x, y]}}
  sections   name: {status, views: {view: [row, left, right]}, edges: outline | gap | read}
             outline: left and right are a search window, and the drawn outline inside it is measured.
             gap: the empty space around the middle of the window is measured.
             read: left and right are the edges themselves, for parts the outline does not separate.
  equipment  name: {status, count, bone, material, views: {view: [left, top, right, bottom]}, color_at: [view, left, top, right, bottom]}
Equipment with color_only marks a color sample, whose size means nothing.
Any item can add settled: {view: [axes]} for differences the owner has decided, which are then not checked.
status is observed, inferred (hidden but implied) or ambiguous (the views disagree or do not show it).
"""
import json
import sys
from pathlib import Path

import blf
import imbuf
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from review import ROOT, digest, drawing_mask, pixels, save  # noqa: E402

STATUS = {'observed', 'inferred', 'ambiguous'}
COLORS = {'landmarks': (.9, 0, .6), 'sections': (0, .35, .95), 'equipment': (0, .55, .25)}
LIMIT_CM = 2  # views that disagree by more than this are reported


def convert(view, x, y, config, cm):
    """X is the character's left, forward is where it faces, height is above the floor."""
    offset = (x - config['center_columns'][view]) * cm
    axis = {'front': ('x', offset), 'rear': ('x', -offset), 'profile': ('forward', offset)}[view]
    return {axis[0]: round(axis[1], 1), 'height': round((config['floor_row'] - y) * cm, 1)}


def spread(points):
    """Largest difference between views for each axis that more than one view shows."""
    axes = {}
    for point in points.values():
        for axis, value in point.items():
            axes.setdefault(axis, []).append(value)
    return {a: round(max(v) - min(v), 1) for a, v in axes.items() if len(v) > 1}


def main(config_path, reference_path, out):
    config, read = json.loads(config_path.read_text()), json.loads(reference_path.read_text())
    out.mkdir(parents=True, exist_ok=True)
    path = ROOT / config['drawing']
    drawing = pixels(path)[..., :3]
    mask = drawing_mask(drawing, config['floor_row'])
    height = config['height_cm']
    cm = height / (config['floor_row'] - config['top_row'])
    spec = {'version': read['version'], 'drawing': config['drawing'], 'drawing_sha256': digest(path), 'cm_per_pixel': round(cm, 5),
            'axes': 'cm. x: character left. forward: facing direction. height: above the floor. Origin between the boots.',
            'height_cm': height, 'landmarks': {}, 'sections': {}, 'equipment': {}, 'conflicts': []}
    art, labels = np.kron(drawing, np.ones((2, 2, 1))), []

    def line(kind, left, top, right, bottom):
        art[2 * top - 1:2 * bottom + 2, 2 * left - 1:2 * right + 2] = COLORS[kind]

    def note(kind, number, x, y):
        labels.append((f"{kind[0].upper()}{number}", COLORS[kind], 2 * x + 5, 2 * y - 5))

    def disagree(kind, name, points):
        for axis, gap in spread(points).items():
            if gap > LIMIT_CM:  # settled ones stay listed: the drawing still disagrees with itself
                spec['conflicts'].append({'item': f'{kind}: {name}', 'axis': axis, 'gap_cm': gap, 'views': {v: p[axis] for v, p in points.items() if axis in p}})

    for kind in ('landmarks', 'sections', 'equipment'):
        for number, (name, item) in enumerate(read[kind].items(), 1):
            assert item['status'] in STATUS and item['views'], (kind, name)
            entry = {'id': f'{kind[0].upper()}{number}', **item}
            if kind == 'landmarks':
                entry['cm'] = {v: convert(v, *p, config, cm) for v, p in item['views'].items()}
                entry['height_ratio'] = {v: round(p['height'] / height, 3) for v, p in entry['cm'].items()}
                disagree(kind, name, entry['cm'])
                for x, y in item['views'].values():
                    line(kind, x - 5, y, x + 5, y)
                    line(kind, x, y - 5, x, y + 5)
                    note(kind, number, x, y)
            elif kind == 'sections':
                entry['cm'], widths = {}, {}
                for view, (row, left, right) in item['views'].items():
                    if item['edges'] == 'outline':
                        found = np.flatnonzero(mask[row, left:right + 1]) + left
                        assert len(found) and found[0] > left and found[-1] < right, (name, view, 'outline touches the search window')
                        left, right = int(found[0]), int(found[-1]) + 1
                    elif item['edges'] == 'gap':
                        filled, middle = np.flatnonzero(mask[row, left:right + 1]) + left, (left + right) / 2
                        left, right = int(filled[filled < middle][-1]) + 1, int(filled[filled > middle][0])
                    size = (right - left) * cm
                    entry['cm'][view] = {'depth' if view == 'profile' else 'width': round(size, 1), 'height': round((config['floor_row'] - row) * cm, 1),
                                         'height_ratio': round(size / height, 3), 'edges_px': [left, right]}
                    widths[view] = {k: v for k, v in entry['cm'][view].items() if k in ('width', 'depth')}
                    line(kind, left, row, right, row)
                    note(kind, number, right, row)
                disagree(kind, name, widths)
            else:
                entry['cm'], centers = {}, {}
                for view, (left, top, right, bottom) in item['views'].items():
                    entry['cm'][view] = {'depth' if view == 'profile' else 'width': round((right - left) * cm, 1), 'tall': round((bottom - top) * cm, 1),
                                         'center': convert(view, (left + right) / 2, (top + bottom) / 2, config, cm)}
                    centers[view] = entry['cm'][view]['center']
                    for box in ((left, top, right, top), (left, bottom, right, bottom), (left, top, left, bottom), (right, top, right, bottom)):
                        line(kind, *box)
                    note(kind, number, left, bottom)
                disagree(kind, name, centers)
                view, left, top, right, bottom = item['color_at']
                median = np.median(drawing[top:bottom, left:right].reshape(-1, 3), axis=0)
                entry['drawn_color'] = '#' + ''.join(f'{round(float(c) * 255):02x}' for c in median)
            spec[kind][name] = entry

    save(out / 'annotated.png', art)
    canvas = imbuf.load(str(out / 'annotated.png'))
    blf.size(0, 20)
    with blf.bind_imbuf(0, canvas):
        for text, color, x, y in labels:
            for dx, dy, shade in ((-1, 0, (1, 1, 1)), (1, 0, (1, 1, 1)), (0, -1, (1, 1, 1)), (0, 1, (1, 1, 1)), (0, 0, color)):
                blf.position(0, x + dx, art.shape[0] - y + dy, 0)
                blf.color(0, *shade, 1)
                blf.draw_buffer(0, text)
    imbuf.write(canvas, filepath=str(out / 'annotated.png'))
    (out / 'spec.json').write_text(json.dumps(spec, indent=1) + '\n')
    for kind in ('landmarks', 'sections', 'equipment'):
        for name, e in spec[kind].items():
            print('SPEC', e['id'], name, e['status'], e.get('drawn_color', ''), json.dumps(e['cm']))
    for conflict in spec['conflicts']:
        print('CONFLICT', json.dumps(conflict))


# Self-check: the same point seen from front and rear must agree, and a 10 px height error must not.
_c = {'center_columns': {'front': 100, 'rear': 500, 'profile': 300}, 'floor_row': 700}
assert convert('front', 120, 600, _c, .5) == convert('rear', 480, 600, _c, .5) == {'x': 10, 'height': 50}
assert spread({'front': convert('front', 120, 600, _c, .5), 'profile': convert('profile', 300, 590, _c, .5)}) == {'height': 5}

if __name__ == '__main__':
    args = [Path(a).resolve() for a in sys.argv[sys.argv.index('--') + 1:]]
    main(*args)
