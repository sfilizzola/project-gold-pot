"""Stage 5: move between the approved key poses, bake the actions, play them back and check every frame.

Blender -b Draft/Ent.blend --python-exit-code 1 -P Draft/move.py -- <output folder> [--save] [--render] [action ...]

--save stores the actions in the draft. --render writes a side, a three-quarter and a game picture of every frame.
"""
import json
import sys
from copy import deepcopy
from math import cos, radians, sin
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE.parents[2])]
import pose
from animate import curve

K, FPS = json.loads((HERE / 'keys.json').read_text()), 30
LOOPS = ('Idle', 'Walk', 'Run', 'Guard')
LAG = {'boughs': 2, 'crown': 2}  # frames a part follows behind the body
CALM = {**LAG, 'head': 7, 'hands': 5, 'boughs': 9, 'crown': 9}  # the same while he stands
# A stretch of frames that speeds up into its last frame (power above 1) or starts at full speed and slows down (below 1).
RUSH = {'Smash': [(22, 29, 1.4)], 'Hit': [(1, 8, .7)], 'Death': [(1, 8, .6), (26, 54, 1.8)]}
# Per foot, from its landing: length, frames on the floor, sole travel per frame, where the sole lands, foot angle (frame, degrees),
# and the swing as (frame, ankle forward, clearance).
GAIT = {
    'Walk': dict(cycle=64, stance=40, pace=3.4, land=56, toe=[(0, -10), (5, 0), (22, 0), (32, 16), (40, 24), (48, 14), (57, -6), (64, -10)],
                 swing=[(48, 20, 42)], lift=[(40, 0), (48, 42), (57, 30), (64, 0)]),
    'Run': dict(cycle=32, stance=15, pace=9.25, land=88, toe=[(0, -16), (4, 0), (9, 0), (15, 18), (18, 44), (24, 10), (29, -12), (32, -16)],
                swing=[(18, -66, 20), (22, 4, 38), (26, 66, 56)], lift=[(15, 0), (18, 20), (22, 38), (26, 56), (29, 34), (32, 0)]),
}


def timed(action):
    return [(p['frame'], p) for p in K[action].values()]


def actions():
    """Per action: last frame, whole poses, and single channels keyed in between."""
    rest, ready, fall = K['Idle']['breath out'], K['Guard']['ready'], K['Death']
    still = lambda p: {**p, 'root': p.get('root', [0] * 6)}
    breath = deepcopy(ready)
    breath['hips'][2], breath['chest'][0], breath['head'][2] = -28, 16, -6
    breath['hands']['r'][0], breath['hands']['l'][0], breath['raise'] = [-106, 38, -38], [90, 70, -14], [4, 4]
    breath['curl'], breath['crown'] = {'r': 18, 'l': 14}, [2, 0, 0]
    return {
        'Idle': (91, timed('Idle'), {}),
        'Walk': (65, timed('Walk'), {('hips', 2): [(5, -19), (37, -19)]}),
        'Run': (33, timed('Run'), {('hips', 2): [(4, -29), (14, -6), (20, -29), (30, -6)]}),
        'Guard': (61, [(1, ready), (31, breath)], {}),
        'Smash': (66, [(1, rest), *timed('Smash'), (66, rest)], {
            # plants the right foot back, stamps the left forward, holds the fists up, and steps back at the end
            ('feet', 'r', 0, 1): [(3, 0), (9, -14), (57, -14), (63, 0)], ('feet', 'r', 0, 2): [(3, 0), (6, 9), (9, 0), (57, 0), (60, 9), (63, 0)],
            ('feet', 'r', 0, 0): [(3, 0), (9, -10), (57, -10), (63, 0)], ('feet', 'l', 0, 0): [(9, 0), (16, 10), (50, 10), (57, 0)],
            ('feet', 'l', 0, 1): [(9, 0), (16, 22), (50, 22), (57, 0)], ('feet', 'l', 0, 2): [(9, 0), (13, 20), (16, 0), (50, 0), (53, 12), (57, 0)],
            ('hands', 'r', 0): [(10, [-86, 70, -20]), (22, [-22, 26, 118]), (25.5, [-50, 112, 18]), (31, [-55, 66, -78])], ('hands', 'l', 0): [(10, [86, 70, -20]), (22, [22, 26, 118]), (25.5, [50, 112, 18]), (31, [55, 66, -78])],
            ('hands', 'r', 2): [(10, [-.6, 1, .1]), (25.5, [0, 1, -.1])], ('hands', 'l', 2): [(10, [.6, 1, .1]), (25.5, [0, 1, -.1])],
            ('hands', 'r', 3): [(10, [1, .6, 0]), (25.5, [.7, -.2, -.9])], ('hands', 'l', 3): [(10, [-1, .6, 0]), (25.5, [-.7, -.2, -.9])],
            ('chest', 0): [(22, -28)], ('hips', 3): [(22, -13)], ('hips', 2): [(22, -12)],
        }),
        'Hit': (32, [(1, rest), *timed('Hit'), (32, rest)], {
            ('feet', 'r', 0, 1): [(21, -38), (28, 0)], ('feet', 'r', 0, 0): [(21, -10), (28, 0)], ('feet', 'r', 0, 2): [(4, 14), (21, 0), (24, 12), (28, 0)],
        }),
        'Death': (72, [(1, still(rest)), (8, still(fall['struck'])), (26, still(fall['sways'])), (43, fall['topples']), (54, fall['down']), (72, fall['down'])], {
            ('root', 3): [(57, -86), (61, -93), (64, -92)], ('feet', 'r', 0, 2): [(4, 10), (8, 0), (16, 0), (19, 8), (22, 0)], ('feet', 'r', 0, 1): [(16, -22), (22, -10)],
            ('feet', 'r', 0, 0): [(16, -6), (22, -6)], **{('hands', s, i): [(54, [a + (b - a) * .25 for a, b in zip(fall['topples']['hands'][s][i], fall['down']['hands'][s][i])]), (end, fall['down']['hands'][s][i])] for s, end in (('r', 63), ('l', 62)) for i in range(4)},  # the arms land after the trunk
            ('crown', 0): [(54, 8), (59, 30), (64, 22)],
        }),
    }


def leaves(value, path=()):
    if isinstance(value, (dict, list, tuple)):
        for name, part in (value.items() if isinstance(value, dict) else enumerate(value)):
            yield from leaves(part, (*path, name))
    elif path[0] != 'frame':
        yield path, value


def rush(points, frame, stretch):
    """Value inside a rushed stretch: a line or parabola through its keys, with the time bent."""
    a, b, power = stretch
    s = (frame - a) / (b - a)
    at = a + (b - a) * (s ** power if power > 1 else 1 - (1 - s) ** (1 / power))
    inside = [(a, curve(*zip(*points), a)), *[p for p in points if a < p[0] < b], (b, curve(*zip(*points), b))]
    total = 0
    for i, (x, y) in enumerate(inside):
        for j, (u, _) in enumerate(inside):
            if i != j:
                y *= (at - u) / (x - u)
        total += y
    return total


def channels(last, poses, extra):
    found = {}
    for frame, key in poses:
        for path, value in leaves(key):
            found.setdefault(path, {})[frame] = value
    for start, points in extra.items():
        for frame, value in points:
            for path, v in leaves(value, start):
                found[path][frame] = v
    return {path: sorted(points.items()) for path, points in found.items()}


class Feet:
    """Turns where a planted sole is into where the ankle is, so that a foot rolls on its toes or heel instead of sliding."""

    def __init__(self, ent):
        self.reach = {s: (max(-p.y for p in ent.soles[s]), min(-p.y for p in ent.soles[s]), -sum(p.z for p in ent.soles[s]) / len(ent.soles[s])) for s in 'rl'}
        points = ent.body.data.vertices
        self.heels = [max((i for i, o in enumerate(ent.owner) if o == f'foot_{s}' and points[i].co.z < 6), key=lambda i: points[i].co.y) for s in 'rl']

    def rolled(self, side, toe):
        front, back, high = self.reach[side]
        edge, a = (front if toe > 0 else back), radians(toe)
        return edge * (1 - cos(a)) + high * sin(a)

    def step(self, action, side, frame):
        g = GAIT[action]
        t = (frame - 1 + (g['cycle'] / 2 if side == 'l' else 0)) % g['cycle']
        toe = curve(*zip(*g['toe']), t)
        if t <= g['stance']:
            return [g['land'] - g['pace'] * t + self.rolled(side, toe), 0, toe]
        knots = [(g['stance'], g['land'] - g['pace'] * g['stance'] + self.rolled(side, curve(*zip(*g['toe']), g['stance']))),
                 *[(f, y) for f, y, _ in g['swing']], (g['cycle'], g['land'] + self.rolled(side, g['toe'][0][1]))]
        i = next(i for i in range(1, len(knots)) if t <= knots[i][0])
        speed = lambda k: -g['pace'] if k in (0, len(knots) - 1) else 0 if (knots[k][1] - knots[k - 1][1]) * (knots[k + 1][1] - knots[k][1]) < 0 else (knots[k + 1][1] - knots[k - 1][1]) / (knots[k + 1][0] - knots[k - 1][0])
        (x, a), (z, b) = knots[i - 1], knots[i]
        h, s = z - x, (t - x) / (z - x)
        y = (2 * s**3 - 3 * s**2 + 1) * a + (s**3 - 2 * s**2 + s) * h * speed(i - 1) + (3 * s**2 - 2 * s**3) * b + (s**3 - s**2) * h * speed(i)
        return [y, curve(*zip(*g['lift']), t), toe]


def between(action, last, tracks, feet, frame):
    period = last - 1 if action in LOOPS else None
    made = {}
    for path, points in tracks.items():
        at = frame - (CALM if action in ('Idle', 'Guard') else LAG).get(path[0], 0)
        at = at if period else max(1, at)
        stretch = next((r for r in RUSH.get(action, ()) if r[0] < at < r[1]), None)
        value = rush(points, at, stretch) if stretch else curve(*zip(*points), at, period)
        spot = made
        for part in path[:-1]:
            spot = spot.setdefault(part, {})
        spot[path[-1]] = value
    listed = lambda v: {k: listed(x) for k, x in v.items()} if isinstance(v, dict) and not all(isinstance(k, int) for k in v) else [listed(v[i]) for i in sorted(v)] if isinstance(v, dict) else v
    made = listed(made)
    for s in 'rl':
        foot = made['feet'][s]
        if action in GAIT:
            foot[0][1], foot[0][2], foot[1] = feet.step(action, s, frame)
        else:
            foot[0][1] += feet.rolled(s, foot[1])
    return made


def store(ent, action, last, tracks, feet):
    data = ent.rig.animation_data or ent.rig.animation_data_create()
    data.action = made = bpy.data.actions.new(f'A_Ent_{action}')
    before, missed, held = {}, {}, None
    for frame in range(1, last + 1):
        data.action = None
        key = between(action, last, tracks, feet, frame)
        far = ent.pose(key)
        if 'root' in key:  # he tips over his heels, which stay where they were
            heels = sum(ent.surface()[0][i].y for i in feet.heels) / 2
            if key['root'][3] > -.01:
                held = heels
            else:
                key['root'][1] += heels - held
                ent.pose(key)
        if far:
            missed[frame] = far
        found = {b.name: b.matrix_basis.copy() for b in ent.bones}
        data.action = made
        for b in ent.bones:
            place, rotation, _ = found[b.name].decompose()
            if b.name in before and before[b.name].dot(rotation) < 0:
                rotation.negate()
            before[b.name] = rotation
            b.location, b.rotation_quaternion = place if b.name in ('root', 'pelvis') else (0, 0, 0), rotation
            b.scale = (1, 1, 1)
            b.keyframe_insert('location', frame=frame)
            b.keyframe_insert('rotation_quaternion', frame=frame)
    made.use_fake_user, made.use_cyclic = True, action in LOOPS
    return made, missed


def check(ent, action, last, tracks, feet):
    """Play the baked action and measure it."""
    found, before = {'frames': last, 'lowest_cm': 0, 'meets': {}, 'slip_cm': 0, 'slip_at': '', 'turn_deg': 0, 'turn_at': '', 'air_frames': 0}, None
    pace = GAIT[action]['pace'] if action in GAIT else 0
    sole = {s: [i for i, (v, o) in enumerate(zip(ent.body.data.vertices, ent.owner)) if o == f'foot_{s}' and v.co.z < 6] for s in 'rl'}
    for frame in range(1, last + 1):
        bpy.context.scene.frame_set(frame)
        seen = ent.measure()
        found['lowest_cm'] = min(found['lowest_cm'], seen['lowest_cm'])
        found['air_frames'] += min(seen['soles_cm'].values()) > .5
        for arm, bones in seen['arms_meet'].items():
            for bone in bones:
                if not bone.startswith(('bough', 'crown')):  # the owner accepted arms brushing the leaves
                    found['meets'].setdefault(f'{arm} {bone}', []).append(frame)
        points = ent.surface()[0]
        now = ({s: {i: points[i].copy() for i in sole[s]} for s in 'rl'}, {b.name: b.matrix.to_quaternion() for b in ent.bones})
        if before:
            for s in 'rl':
                held = [i for i in sole[s] if before[0][s][i].z < .3 and now[0][s][i].z < .3]
                if held and not (action == 'Death' and frame > 31):
                    slip = min((now[0][s][i] - before[0][s][i] - Vector((0, pace, 0))).xy.length for i in held)
                    if slip > found['slip_cm']:
                        found['slip_cm'], found['slip_at'] = slip, f'{frame} {s}'
            for name, q in now[1].items():
                turned = before[1][name].rotation_difference(q).angle * 57.3
                turned = min(turned, 360 - turned)
                if turned > found['turn_deg']:
                    found['turn_deg'], found['turn_at'] = turned, f'{frame} {name}'
        before = now
    if pace:
        found['speed_cm_s'] = round(pace * FPS, 1)
    if action in LOOPS:
        bpy.context.scene.frame_set(1)
        first = ent.surface()[0]
        bpy.context.scene.frame_set(last)
        found['seam_cm'] = max((a - b).length for a, b in zip(first, ent.surface()[0]))
    return {k: round(v, 2) if isinstance(v, float) else v for k, v in found.items()}


def reel(ent, every):
    """All actions in a row on the timeline, with a marker at the start of each."""
    scene, at = bpy.context.scene, 1
    scene.timeline_markers.clear()
    ent.rig.animation_data.action = None
    for action, (made, last) in every.items():
        scene.timeline_markers.new(action, frame=at)
        track = ent.rig.animation_data.nla_tracks.new()
        track.name = action
        track.strips.new(action, at, made)
        at += last
    scene.frame_start, scene.frame_end = 1, at - 1
    scene.frame_set(1)


def main(out, *flags):
    out, only = Path(out).resolve(), [f for f in flags if not f.startswith('--')]
    (out / 'frames').mkdir(parents=True, exist_ok=True)
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    ent, view, every, report = pose.Ent(), pose.studio(420), {}, {}
    feet = Feet(ent)
    for action, (last, poses, extra) in actions().items():
        if only and action not in only:
            continue
        tracks = channels(last, poses, extra)
        made, missed = store(ent, action, last, tracks, feet)
        every[action] = made, last
        report[action] = {**check(ent, action, last, tracks, feet), 'out_of_reach_cm': missed}
        print('CLIP', action, json.dumps(report[action]))
        if '--render' in flags:
            for frame in range(1, last + 1):
                bpy.context.scene.frame_set(frame)
                middle = sum(p.y for p in ent.surface()[0]) / len(ent.owner) if action == 'Death' else 0
                for name, spot in pose.VIEWS.items():
                    view.location, view.data.ortho_scale = spot + Vector((0, middle * .5, 0)), 900 if action == 'Death' else 560
                    view.rotation_euler = (Vector((0, middle * .5, 190)) - view.location).to_track_quat('-Z', 'Y').to_euler()
                    bpy.context.scene.render.filepath = str(out / 'frames' / f'{action}_{frame:03}_{name}.png')
                    bpy.ops.render.render(write_still=True)
    (out / 'motion.json').write_text(json.dumps(report, indent=2) + '\n')
    if '--save' in flags:
        assert not only, 'save all actions together'
        reel(ent, every)
        for name in ('View', 'Floor'):
            bpy.data.objects.remove(bpy.data.objects[name])
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(HERE / 'Ent.blend'), compress=True)
        print('SAVED')


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
