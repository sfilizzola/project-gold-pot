"""Stage 5: animate between the key poses, check every frame, and store the actions in a draft.

Blender -b <draft>.blend --python-exit-code 1 -P SourceArt/Armies/animate.py -- <keys.json> <review.json> <output folder> [--save] [action ...]

Each action in the keys file has 'clip': {last, loop, planted: {side: [[from, to], ...]}, speed}. Speed is cm/s along the floor.
A key may give only some parts; every number then runs smoothly through the keys that name it. 'like' copies another pose and may change parts of it.
Planted boots roll over heel and toe without slipping. --save replaces the draft's actions; it refuses a unit's master.
"""
import json
import sys
from math import cos, radians, sin
from pathlib import Path

import bpy
import numpy as np
from mathutils import Quaternion, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import SUNK, Body, angles

SLIP, SEAM, LEAP, FPS = .1, .05, 3, 30  # cm a planted boot may slide per frame, between a loop's ends, and as it lifts


def curve(frames, values, at, period=None):
    """A smooth line through the keys that never overshoots them (Fritsch-Carlson)."""
    x, y = list(map(float, frames)), list(map(float, values))
    if len(x) == 1:
        return y[0]
    if period:
        keys = {a % period: b for a, b in zip(x, y)}
        x = sorted(keys)
        y = [keys[a] for a in x]
        x, y = [a + period * k for k in (-1, 0, 1) for a in x], y * 3
        at = at % period
    if at <= x[0] or at >= x[-1]:
        return y[0] if at <= x[0] else y[-1]
    step = np.diff(x)
    slope = np.diff(y) / step
    tangent = np.zeros(len(x))
    for i in range(1, len(x) - 1):
        if slope[i - 1] * slope[i] > 0:
            a, b = 2 * step[i] + step[i - 1], step[i] + 2 * step[i - 1]
            tangent[i] = (a + b) / (a / slope[i - 1] + b / slope[i])
    i = int(np.searchsorted(x, at, 'right')) - 1
    t, h = (at - x[i]) / step[i], step[i]
    return float((2 * t**3 - 3 * t**2 + 1) * y[i] + (t**3 - 2 * t**2 + t) * h * tangent[i]
                 + (3 * t**2 - 2 * t**3) * y[i + 1] + (t**3 - t**2) * h * tangent[i + 1])


def flat(key, path=()):
    for name, value in (key.items() if isinstance(key, dict) else enumerate(key)):
        if isinstance(value, (dict, list)):
            yield from flat(value, (*path, name))
        elif not isinstance(value, bool) and name != 'frame':
            yield (*path, name), value


class Clip:
    def __init__(self, body, library, action):
        self.body, self.about = body, library[action]['clip']
        self.period = self.about['last'] - 1 if self.about.get('loop') else None
        self.channels, self.free, self.rolls = {}, [], {}
        for name, key in library[action].items():
            if name == 'clip':
                continue
            if 'like' in key:
                key = {**library[key['like'][0]][key['like'][1]], **key}
                del key['like']
            if key.get('free'):
                self.free.append(key)
                continue
            for side, foot in key.get('feet', {}).items():  # follow the footprint, not the ankle
                key = {**key, 'feet': {**key['feet'], side: self.rolled(side, foot, -1)}}
            for path, value in flat({'raise': [0, 0], **key} if 'hips' in key and 'axe' in key else key):
                self.channels.setdefault(path, []).append((key['frame'], value))
        for keys in self.channels.values():
            keys.sort()

    def roll(self, side, heel):
        """How far the ankle moves forward when the boot tips on the floor without slipping."""
        sign = 1 if heel > 0 else -1
        path = self.rolls.setdefault((side, sign), [0.])
        while len(path) < abs(heel) + 2:
            now, then = angles(sign * (len(path) - 1), 0, 0), angles(sign * len(path), 0, 0)
            contact = min(self.body.soles[side], key=lambda p: (now @ p).z)
            path.append(path[-1] + (then @ contact - now @ contact).y)
        return float(np.interp(abs(heel), range(len(path)), path))

    def rolled(self, side, foot, way):
        """From footprint to ankle, or back with way -1. A boot rolls along its own direction."""
        moved, toes = way * self.roll(side, foot[3]), radians(foot[4])
        return [foot[0] + moved * sin(toes) * (1 if side == 'l' else -1), foot[1] + moved * cos(toes), *foot[2:]]

    def key(self, frame):
        made = {'hips': [0] * 6, 'chest': [0] * 3, 'head': [0] * 3, 'raise': [0, 0], 'feet': {'r': [0] * 5, 'l': [0] * 5},
                'axe': [[0] * 3 for _ in range(3)], 'left': [[0] * 3 for _ in range(2)]}
        for path, keys in self.channels.items():
            spot = made
            for part in path[:-1]:
                spot = spot[part]
            spot[path[-1]] = curve(*zip(*keys), frame, self.period)
        for side, foot in made['feet'].items():
            held = self.held(side, frame)
            if held is not None:
                start, now = held
                foot[0], foot[1], foot[4] = (curve(*zip(*self.channels['feet', side, i]), start, self.period) for i in (0, 1, 4))
                foot[1] -= self.about.get('speed', 0) * (now - start) / FPS
            made['feet'][side] = self.rolled(side, foot, 1)
        return made

    def held(self, side, frame):
        for start, end in self.about.get('planted', {}).get(side, []):
            for now in (frame, frame + (self.period or 0)):
                if start <= now <= end:
                    return start, now
        return None

    def leaps(self):
        """Where a boot would jump as it leaves the floor, because the keys disagree with its planted path."""
        found = {}
        for side, spans in self.about.get('planted', {}).items():
            for start, end in spans:
                x, forward = (curve(*zip(*self.channels['feet', side, i]), end, self.period) for i in (0, 1))
                x0, forward0 = (curve(*zip(*self.channels['feet', side, i]), start, self.period) for i in (0, 1))
                gap = Vector((x - x0, forward - forward0 + self.about.get('speed', 0) * (end - start) / FPS)).length
                if gap > LEAP:
                    found[f'{side} at {end}'] = round(gap, 1)
        return found

    def solve(self, frame):
        """Pose the body. Keys lying on the floor come last, and every bone turns from one to the next."""
        last = max(k for ks in self.channels.values() for k, _ in ks)
        if not self.free or frame <= last:
            return self.body.pose(self.key(frame))
        bones, lying = self.body.rig.pose.bones, sorted(self.free, key=lambda k: k['frame'])
        after = next((i for i, k in enumerate(lying) if k['frame'] >= frame), len(lying) - 1)
        start, end = lying[after - 1]['frame'] if after else last, lying[after]
        self.body.pose(lying[after - 1] if after else self.key(last))
        before = {b.name: (b.location.copy(), b.rotation_quaternion.copy()) for b in bones}
        missed = self.body.pose(end)
        share = min((frame - start) / (end['frame'] - start), 1)
        share = share * share * (3 - 2 * share) if after else share ** 1.6  # the fall speeds up, what follows settles
        for bone in bones:
            place, rotation = before[bone.name]
            bone.location, bone.rotation_quaternion = place.lerp(bone.location, share), rotation.slerp(bone.rotation_quaternion, share)
        bpy.context.view_layer.update()
        self.body.ground(1 if after else min(share * 6, 1))
        return missed


def check(clip, body, name):
    """Solve and measure every frame. Returns the baked pose per frame, the record and the faults."""
    baked, faults, slips, low, air = [], [], 0., [], 0
    previous = {}
    for frame in range(1, clip.about['last'] + 1):
        missed = clip.solve(frame)
        found = body.measure()
        baked.append({b.name: (b.location.copy(), b.rotation_quaternion.copy()) for b in body.rig.pose.bones})
        low.append(found['lowest_cm'])
        air += min(found['soles_cm'].values()) > 1
        if missed or found['axe_meets'] or found['lowest_cm'] < SUNK:
            faults.append({'frame': frame, 'out_of_reach_cm': missed, **{k: found[k] for k in ('lowest_cm', 'lowest', 'axe_meets')}})
        for side, points in body.soles.items():
            foot = body.rig.pose.bones[f'foot_{side}']
            turned = foot.matrix.to_3x3() @ foot.bone.matrix_local.to_3x3().inverted()
            now = [foot.head + turned @ p for p in points]
            if side in previous and clip.held(side, frame) and clip.held(side, frame - 1):
                travel = Vector((0, clip.about.get('speed', 0) / FPS, 0))
                slips = max(slips, min(Vector((n - p - travel)[:2]).length for n, p in zip(now, previous[side]) if min(n.z, p.z) < .3))
            previous[side] = now
    seam = max((baked[0][b][0] - baked[-1][b][0]).length + baked[0][b][1].rotation_difference(baked[-1][b][1]).angle * 30 for b in baked[0]) if clip.period else None
    record = {'frames': len(baked), 'lowest_cm': min(low), 'largest_slip_cm_per_frame': round(slips, 2), 'frames_in_the_air': air,
              'loop_seam_cm': None if seam is None else round(seam, 3), 'speed_cm_s': clip.about.get('speed', 0)}
    if clip.leaps():
        faults.append({'leaps_cm': clip.leaps()})
    if slips > SLIP:
        faults.append({'slip': round(slips, 2)})
    if seam and seam > SEAM:
        faults.append({'seam': round(seam, 3)})
    print('CLIP', name, json.dumps(record), 'FAULTS', json.dumps(faults))
    return baked, record, faults


def store(rig, name, baked, loop):
    """One action with a key on every frame."""
    old = bpy.data.actions.get(name)
    if old:
        bpy.data.actions.remove(old)
    data = rig.animation_data or rig.animation_data_create()
    data.action = bpy.data.actions.new(name)
    before = {}
    for frame, pose in enumerate(baked, 1):
        for bone in rig.pose.bones:
            place, rotation = pose[bone.name]
            rotation = Quaternion(rotation)
            if bone.name in before and before[bone.name].dot(rotation) < 0:
                rotation.negate()
            before[bone.name] = rotation
            bone.location, bone.rotation_quaternion = place, rotation
            bone.keyframe_insert('rotation_quaternion', frame=frame)
            if bone.name in ('root', 'pelvis'):
                bone.keyframe_insert('location', frame=frame)
    data.action.use_fake_user, data.action.use_cyclic = True, loop
    return data.action


def reel(rig, scene, actions):
    """Play every action in turn on the timeline, with a marker where each starts."""
    scene.timeline_markers.clear()
    rig.animation_data.action, track, at = None, rig.animation_data.nla_tracks.new(), 1
    for name, action in actions.items():
        scene.timeline_markers.new(name, frame=at)
        strip = track.strips.new(name, at, action)
        at = int(strip.frame_end) + 1
    scene.frame_start, scene.frame_end, scene.render.fps = 1, at - 1, FPS


def main(keys_path, config_path, out, *rest):
    library, body = json.loads(Path(keys_path).read_text()), Body(json.loads(Path(config_path).read_text()))
    only, out, rig, scene = [a for a in rest if a != '--save'], Path(out).resolve(), body.rig, bpy.context.scene
    out.mkdir(parents=True, exist_ok=True)
    report, broken, made = {}, [], {}
    for action in library:
        if only and action not in only:
            continue
        clip = Clip(body, library, action)
        made[action], report[action], faults = check(clip, body, action)
        broken += [action] if faults else []
    (out / 'motion.json').write_text(json.dumps(report, indent=2) + '\n')
    actions = {action: store(rig, f'A_{Path(bpy.data.filepath).stem}_{action}', baked, bool(library[action]['clip'].get('loop')))
               for action, baked in made.items()}
    reel(rig, scene, actions)
    if '--save' in rest:
        draft = Path(bpy.data.filepath)
        assert draft.parent.name in ('Rebuild', 'Draft'), 'only a draft may be saved'
        assert not broken and not only, ('faults left, or not every action made', broken)
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(draft), copy=True)
        print('SAVED', draft)
    else:
        bpy.ops.wm.save_as_mainfile(filepath=str(out / 'preview.blend'), copy=True)
    assert not broken, ('faults in', broken)
    print('MOTION OK', len(report), out)


if __name__ == '__main__':
    main(*sys.argv[sys.argv.index('--') + 1:])
