"""Stage 5: move between the approved key poses, bake both rigs, then play the actions back and check every frame.

Blender -b Rebuild/Boar_Rider.blend --python-exit-code 1 -P Rebuild/move.py -- <output folder> [--save] [--render]

--save stores the actions in the draft. --render writes a side and a game picture of every frame.
"""
import json
import sys
from copy import deepcopy
from math import hypot
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE.parents[2])]
import keys
import pose
from animate import curve

K, FPS = keys.KEYS, 30
IMPACT = 31  # the frame of the death on which the pair lands on its side
REST = K['Idle']['breath out']
DEFAULT = {'barrel': [[0, 0, 0], [0, 0, 0]], 'head': [0, 0, 0], 'tail': [0, 0, 0], 'rider_head': [0, 0, 0], 'chest': [0, 0, 0],
           'hips': [[0, 0, 0], [0, 0, 0]], 'raise': [0, 0], 'hammer': keys.CARRY}
GAIT = {'Walk': (keys.walk, .66, 32), 'Run': (keys.run, .3, 38)}  # hooves, share of the cycle on the ground, stride in cm
LOOPS = ('Idle', 'Walk', 'Run', 'Guard')
SIDE = {'Chop': 'side', 'Hit': 'side'}  # the weapon side; the others are seen from the left


def actions():
    """Per action: last frame and the keys as (frame, pose)."""
    ready, lie = K['Guard']['ready'], K['Death']['on its side']
    breath = {**ready, 'barrel': [[0, -2, -3.2], [1.5, 0, 0]], 'head': [4, 0, 9], 'tail': [-20, 0, 16], 'chest': [8, 0, -16], 'rider_head': [-11, 0, 9],
              'hammer': [[-25.5, 13.5, 16], *ready['hammer'][1:]]}
    # the fall: the hind legs give way first, it rolls faster and faster, bounces once and lies still
    tucked = {leg: lie['hooves'][leg] for leg in ('fore_r', 'fore_l')}
    sag = {**lie, 'body_only': True, 'barrel': [[14, 6, -8], [9, 45, 0]], 'hooves': {**tucked, 'hind_r': [[0, -4, 18], 20], 'hind_l': [[2, 2, 18], 20]},
           'boots': {'l': [-5, 6, 15]}, 'head': [0, 3, 6], 'chest': [30, 16, 0], 'rider_head': [18, 10, 0]}
    bounce = {**lie, 'body_only': True, 'barrel': [[30, 4, 0], [0, 89, 0]], 'head': [15, 14, 0], 'rider_head': [16, 12, 0]}
    named = lambda action: [(p['frame'], p) for p in K[action].values()]
    return {
        'Idle': (61, named('Idle')),
        'Walk': (33, named('Walk')),
        'Run': (21, named('Run')),
        'Guard': (61, [(1, ready), (31, breath)]),
        'Chop': (33, [(1, REST), *named('Chop'), (33, REST)]),
        'Hit': (19, [(1, REST), *named('Hit'), (19, REST)]),
        'Death': (43, [(1, REST), *[k for k in named('Death') if not k[1].get('lying')],
                       (24, sag), (IMPACT, lie), (34, bounce), (38, {**lie, 'head': [10, 10, 0], 'tail': [-6, 0, 0], 'rider_head': [26, 22, 0]})]),
    }


def full(key):
    """A key pose with every part written out, so a missing part means rest and not 'skip this key'."""
    made = {**DEFAULT, **{n: v for n, v in key.items() if n in DEFAULT}}
    made['hammer'] = [made['hammer'][0], *[list(Vector(v).normalized()) for v in made['hammer'][1:]]]
    made['hooves'] = {leg: key.get('hooves', {}).get(leg, [[0, 0, 0], 0]) for leg in pose.LEGS}
    made['boots'] = {s: key.get('boots', {}).get(s, [0, 0, 0]) for s in 'rl'}
    at, hint = key['left']
    made['strap'], made['hint'] = int(at == 'strap'), hint
    if at != 'strap':
        made['at'] = at
    return deepcopy(made)  # between() writes into it, and the key poses must stay as approved


def leaves(value, path=()):
    if isinstance(value, (dict, list, tuple)):
        for name, part in (value.items() if isinstance(value, dict) else enumerate(value)):
            yield from leaves(part, (*path, name))
    else:
        yield path, value


def between(action, last, poses, frame):
    period = last - 1 if action in LOOPS else None
    made = full(poses[0][1])
    made.setdefault('at', [25, 20, 6])
    channels = {}
    for at, key in poses:
        for path, value in leaves(full(key)):
            if key.get('body_only') and path[0] in ('hammer', 'strap', 'at', 'hint'):
                continue
            channels.setdefault(path, []).append((at, value))
    for at, part in keys.BREAKS.get(action, {}).items():
        if 'hammer' in part:
            part = {**part, 'hammer': full({**REST, 'hammer': part['hammer']})['hammer']}
        for path, value in leaves(part):
            channels[path] = sorted(channels[path] + [(at, value)])
    for path, points in channels.items():
        spot = made
        for part in path[:-1]:
            spot = spot[part]
        spot[path[-1]] = curve(*zip(*points), frame, period)
    if action in GAIT:
        made['hooves'] = GAIT[action][0]((frame - 1) / period)
    elif action in ('Chop', 'Hit'):  # a hoof that changes place is lifted there, the right one first, not dragged
        for (a, one), (b, two) in zip(poses, poses[1:]):
            if a < frame < b:
                for leg in pose.LEGS:
                    p, q = (full(k)['hooves'][leg][0] for k in (one, two))
                    if hypot(q[0] - p[0], q[1] - p[1]) > 1:
                        s = min(1, max(0, ((frame - a) / (b - a) - (.35 if leg.endswith('l') else 0)) / .65))
                        made['hooves'][leg][0] = [u + (v - u) * s * s * (3 - 2 * s) for u, v in zip(p, q)]
                        made['hooves'][leg][0][2] += min(4, hypot(q[0] - p[0], q[1] - p[1]) * .35) * 4 * s * (1 - s)
    made['left'] = [made.pop('at'), made.pop('hint')]
    return made


def read(pair):
    return {(rig.name, b.name): (b.location.copy(), b.rotation_quaternion.copy()) for rig in (pair.boar, pair.man) for b in rig.pose.bones}


def write(baked):
    for (rig, bone), (place, rotation) in baked.items():
        b = bpy.data.objects[rig].pose.bones[bone]
        b.location, b.rotation_quaternion = place, rotation
    bpy.context.view_layer.update()


def blend(a, b, share):
    return {k: (a[k][0].lerp(b[k][0], share), a[k][1].slerp(b[k][1], share)) for k in a}


def ground(pair):
    low = min(p.z for points, _ in pair.surfaces() for p in points)
    pair.put(pair.boar, 'root', Matrix.Translation((0, 0, -low)) @ pair.world(pair.boar, 'root'))


def swing(pair, hammer, start=None):
    """Bring the right fist to the hammer. From the rest arm as in pose.py, or from `start`: once the pair is rolling over, a
    turn from rest can go either way round, and the elbow would snap between frames."""
    if start:
        write(start)
    else:
        for bone in ('upperarm_r', 'lowerarm_r', 'hand_r'):
            pair.man.pose.bones[bone].matrix_basis = Matrix()
        bpy.context.view_layer.update()
    grip, shaft, hint, strike = (pose.scene(v) for v in hammer)
    pair.fist('r', pair.world(pair.man, 'upperarm_r').to_translation() + grip, hint, shaft, strike)


def parts(pair):
    """World points of the boar and rider: each leg of the boar on its own, and everything else as the body."""
    found, names = pair.surfaces(), [g.name for g in pair.objects[0].vertex_groups]
    legs, body = {leg: [] for leg in pose.LEGS}, list(found[1][0])
    for point, v in zip(found[0][0], pair.objects[0].data.vertices):
        bone = names[max(v.groups, key=lambda g: g.weight).group]
        legs.get(bone.split('_', 1)[-1], body).append(point)
    return legs, body


def sink(pair, clearance):
    """Set the body's lowest point, and fold any leg that would then go through the floor."""
    low = min(p.z for p in parts(pair)[1])
    pair.put(pair.boar, 'root', Matrix.Translation((0, 0, clearance - low)) @ pair.world(pair.boar, 'root'))
    for leg in pose.LEGS:
        for _ in range(3):  # raising the ankle does not raise the whole hoof by as much
            low = min(p.z for p in parts(pair)[0][leg])
            if low > -.5:
                break
            foot = pair.world(pair.boar, f'hoof_{leg}')
            ankle = foot.to_translation() - Vector((0, 0, low))
            pair.limb(pair.boar, f'thigh_{leg}', f'shin_{leg}', ankle, Vector((0, -1 if leg.startswith('fore') else 1, 0)))
            foot.translation = pair.world(pair.boar, f'shin_{leg}') @ Vector((0, pair.boar.data.bones[f'shin_{leg}'].length, 0))
            pair.put(pair.boar, f'hoof_{leg}', foot)


def solve(pair, action, last, poses, seen=None):
    """Bone transforms per frame, and the frames on which something could not be reached."""
    baked, missed = [], {}
    lying = [(at, k) for at, k in poses if k.get('lying')]
    standing = [(at, k) for at, k in poses if not k.get('lying')]
    if lying:
        fall = standing[-1][0]
        pair.pose(between(action, last, standing, fall))
        down = [(fall, read(pair))]
        for at, key in lying:
            pair.pose(key)
            down.append((at, read(pair)))
        clearances = []  # of the body at the start of the fall and on impact
        for state in (down[0][1], next(s for at, s in down if at == IMPACT)):
            write(state)
            clearances.append(min(p.z for p in parts(pair)[1]))
    for frame in range(1, last + 1):
        pair.before = None
        if lying and frame > fall:
            i = next((i for i in range(1, len(down)) if frame <= down[i][0]), len(down) - 1)
            (a, one), (b, two) = down[i - 1], down[i]
            if frame <= IMPACT:  # one accelerating fall through all the poses on the way down
                eased = lambda f: ((f - fall) / (IMPACT - fall)) ** 1.7
                share = (eased(frame) - eased(a)) / (eased(b) - eased(a))
            else:
                share = min(1, (frame - a) / (b - a))
                share = share * share * (3 - 2 * share)
            write(blend(one, two, share))
            if frame < IMPACT:
                top, end = clearances
                sink(pair, top + (end - top) * eased(frame))  # the body only goes down, whatever the legs do
            else:
                ground(pair)
            # Blended arms alone take the hammer through the body; the full poses are already solved.
            if frame not in [at for at, k in lying if not k.get('body_only')]:
                pair.before = read(pair)
                swing(pair, between(action, last, poses, frame)['hammer'], pair.before)
        else:
            key = between(action, last, standing, frame)
            if lying:
                key['hammer'] = between(action, last, poses, frame)['hammer']
            far = pair.pose(key)
            if far:
                missed[frame] = far
        if seen:
            seen(frame)
        baked.append(read(pair))
    return baked, missed


def store(pair, action, baked):
    made = {}
    for rig in (pair.boar, pair.man):
        data = rig.animation_data or rig.animation_data_create()
        data.action = bpy.data.actions.new(f'A_{rig.name}_{action}')
        before = {}
        for frame, found in enumerate(baked, 1):
            for b in rig.pose.bones:
                place, rotation = found[rig.name, b.name]
                rotation = rotation.copy()
                if b.name in before and before[b.name].dot(rotation) < 0:
                    rotation.negate()
                before[b.name] = rotation
                b.location, b.rotation_quaternion = place, rotation
                b.keyframe_insert('location', frame=frame)
                b.keyframe_insert('rotation_quaternion', frame=frame)
        data.action.use_fake_user, data.action.use_cyclic = True, action in LOOPS
        made[rig.name] = data.action
        data.action = None
    return made


def play(pair, made):
    for rig in (pair.boar, pair.man):
        rig.animation_data.action = made[rig.name]
        rig.animation_data.action_slot = made[rig.name].slots[0]


def soles(pair):
    """World position of every sole point, per leg."""
    return {leg: [pair.world(pair.boar, f'hoof_{leg}') @ pair.rest(pair.boar, f'hoof_{leg}').inverted() @ v for v in points] for leg, points in pair.soles.items()}


def check(pair, action, last):
    """Play the baked action and measure it."""
    scene, found, before = bpy.context.scene, {'frames': last, 'lowest_cm': 0, 'meets': {}, 'slip_cm': 0, 'turn_deg': 0, 'turn_at': '', 'air_frames': 0}, None
    for frame in range(1, last + 1):
        scene.frame_set(frame)
        seen = pair.measure()
        found['lowest_cm'] = min(found['lowest_cm'], seen['lowest_cm'])
        found['air_frames'] += min(seen['hooves_cm'].values()) > 1
        if seen['hammer_meets']:
            found['meets'][frame] = seen['hammer_meets']
        now = (soles(pair), {k: v[1] for k, v in read(pair).items()})
        if before:
            for key, q in now[1].items():
                turned = before[1][key].rotation_difference(q).angle * 57.3
                turned = min(turned, 360 - turned)
                if turned > found['turn_deg']:
                    found['turn_deg'], found['turn_at'] = turned, f'{frame} {key[1]}'
            if action in GAIT:
                _, stance, stride = GAIT[action]
                step = Vector((0, stride / (stance * (last - 1)), 0))
                starts = keys.WALK if action == 'Walk' else keys.RUN
                for leg, start in starts.items():
                    phases = [((f - 1) / (last - 1) - start) % 1 for f in (frame - 1, frame)]
                    if phases[0] < phases[1] < stance * (keys.ROLL if action == 'Run' else .7):  # flat on the floor, before it rolls off its toe
                        slip = max((b - a - step).xy.length for a, b in zip(before[0][leg], now[0][leg]))
                        found['slip_cm'] = max(found['slip_cm'], slip)
        before = now
    if action in GAIT:
        _, stance, stride = GAIT[action]
        found['speed_cm_s'] = round(stride / (stance * (last - 1) / FPS), 1)
    if action in LOOPS:
        scene.frame_set(1)
        first = read(pair)
        scene.frame_set(last)
        found['seam'] = round(max((first[k][0] - v[0]).length + first[k][1].rotation_difference(v[1]).angle % 6.28 for k, v in read(pair).items()), 3)
    return {k: round(v, 2) if isinstance(v, float) else v for k, v in found.items()}


def reel(pair, every):
    """All actions in a row on the timeline, with a marker at the start of each."""
    scene, at = bpy.context.scene, 1
    scene.timeline_markers.clear()
    for rig in (pair.boar, pair.man):
        rig.animation_data.action = None
    for action, (made, last) in every.items():
        scene.timeline_markers.new(action, frame=at)
        for rig in (pair.boar, pair.man):
            track = rig.animation_data.nla_tracks.new()
            track.name = action
            track.strips.new(action, at, made[rig.name])
        at += last
    scene.frame_start, scene.frame_end = 1, at - 1
    scene.frame_set(1)


def main(out, *flags):
    out = Path(out).resolve()
    (out / 'frames').mkdir(parents=True, exist_ok=True)
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    pair, camera, every, report = pose.Pair(), pose.studio(), {}, {}
    for action, (last, poses) in actions().items():
        baked, missed = solve(pair, action, last, poses)
        made = store(pair, action, baked)
        every[action] = made, last
        play(pair, made)
        report[action] = {**check(pair, action, last), 'out_of_reach_cm': missed}
        print('CLIP', action, json.dumps(report[action]))
        if '--render' in flags:
            bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y = 500, 560
            for frame in range(1, last + 1):
                bpy.context.scene.frame_set(frame)
                for view, spot in (('side', SIDE.get(action, 'left')), ('game', 'game')):
                    camera.location, camera.data.ortho_scale = pose.VIEWS[spot], 450 if action == 'Death' else 330  # lies off to one side
                    camera.rotation_euler = (Vector((0, 0, 115)) - pose.VIEWS[spot]).to_track_quat('-Z', 'Y').to_euler()
                    bpy.context.scene.render.filepath = str(out / 'frames' / f'{action}_{frame:03}_{view}.png')
                    bpy.ops.render.render(write_still=True)
    (out / 'motion.json').write_text(json.dumps(report, indent=2) + '\n')
    if '--save' in flags:
        reel(pair, every)
        for name in ('View', 'Floor'):
            bpy.data.objects.remove(bpy.data.objects[name])
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(HERE / 'Boar_Rider.blend'), compress=True)
        print('SAVED')


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
