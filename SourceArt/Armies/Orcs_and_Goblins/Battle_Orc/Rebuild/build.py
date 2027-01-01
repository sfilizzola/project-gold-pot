"""Build the Battle Orc rough shape (stage 2a) from its measured drawing. Writes Rebuild/Battle_Orc.blend and never touches the master.

Blender -b SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Battle_Orc.blend --python-exit-code 1 -P <this file> -- [output].blend

Numbers are cm from the drawing: x to the character's left, f forward of the boots' midpoint, h above the floor.
Arms are shaped in the drawn pose and carried back to the bind pose, so both match the drawing when the checks pose them.
"""
import json
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parents[2]))
from review import frame, match_drawing
from shapes import loft, oval, problems

CONFIG = json.loads((HERE / 'review.json').read_text())
X0, Y0 = CONFIG['origin_cm']
GRAY = '#9a9a9a'
UP = Vector((0, 0, 1))


def at(x, f, h):
    return Vector((X0 + x, Y0 - f, h))


def slab(h, x0, x1, f0, f1, sides=12, square=.45):
    """A level ring given by its four edges, as they are read off the front and profile."""
    return oval(at((x0 + x1) / 2, (f0 + f1) / 2, h), x1 - x0, f1 - f0, sides, square)


def ring(center, along, side, width, depth, sides=10, square=.4):
    """A ring across any direction. width runs along side, depth across it."""
    along = along.normalized()
    side = (side - along * side.dot(along)).normalized()
    turn = Matrix((side, along.cross(side), along)).transposed()
    return [Vector(center) + turn @ Vector(p) for p in oval((0, 0, 0), width, depth, sides, square)]


def sheet(name, bone, front, thickness):
    """A hanging cloth from its front outline; each point is (x, f, h)."""
    points = [at(*p) for p in front]
    return loft(name, bone, GRAY, [points, [p + Vector((0, thickness, 0)) for p in points]])


def spike(name, bone, base, tip, width):
    base, tip = Vector(base), Vector(tip)
    side = UP.cross(tip - base) if abs((tip - base).normalized().z) < .9 else Vector((1, 0, 0))
    return loft(name, bone, GRAY, [ring(base, tip - base, side, width, width, 5, 0), ring(tip, tip - base, side, .3, .3, 5, 0)])


# --- a copy of the master, with its skeleton fitted to the drawing
rig = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
material = bpy.data.objects['SK_Battle_Orc_LOD0'].data.materials[0]
old = bpy.data.objects['Battleaxe_LOD0']
grip = rig.data.bones['axe_r']
shaft = grip.matrix_local.to_3x3().col[1].copy()
edge = max((p - shaft * p.dot(shaft) for p in (old.matrix_world @ v.co - grip.head_local for v in old.data.vertices)), key=lambda p: p.length)
for obj in [o for o in bpy.data.objects if o.type == 'MESH']:
    bpy.data.objects.remove(obj)

SHOULDER, UPPER, FORE, PALM = (40, -9, 146), 39.4, 37, 13
HIP, KNEE, ANKLE = (24, -4, 80), (31, 0, 50.7), (33.4, -7.8, 24.7)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
for side, sign in (('r', -1), ('l', 1)):
    bone = {n: rig.data.edit_bones[f'{n}_{side}'] for n in ('clavicle', 'upperarm', 'lowerarm', 'hand', 'thigh', 'calf', 'foot')}
    arm, fore = (bone[n].vector.normalized() for n in ('upperarm', 'lowerarm'))
    hand = bone['hand'].vector.copy()
    shoulder, hip, knee, ankle = (at(sign * p[0], *p[1:]) for p in (SHOULDER, HIP, KNEE, ANKLE))
    elbow = shoulder + arm * UPPER
    wrist = elbow + fore * FORE
    bone['clavicle'].tail = bone['upperarm'].head = shoulder
    bone['upperarm'].tail = bone['lowerarm'].head = elbow
    bone['lowerarm'].tail = bone['hand'].head = wrist
    bone['hand'].tail = wrist + hand
    bone['thigh'].head, bone['thigh'].tail, bone['calf'].head, bone['calf'].tail, bone['foot'].head = hip, knee, knee, ankle, ankle
    bone['foot'].tail = at(sign * 35, 18, 8)
    if side == 'r':
        axe = rig.data.edit_bones['axe_r']
        reach = axe.vector.copy()
        axe.head = wrist + fore * PALM
        axe.tail = axe.head + reach
bpy.ops.object.mode_set(mode='OBJECT')

# --- the axe, straight, traced from the profile where the blade is clearest
grip = rig.data.bones['axe_r']
pose = {**CONFIG['pose'], **CONFIG['pose_by_view']['profile']}
drawn = frame(Vector(pose['shaft']), Vector(pose['edge']))
rest = frame(shaft, edge)


def traced(f, h, n=0.):
    """A point seen at f, h in the profile, lying n off the middle of the blade, moved to the bind pose."""
    want = np.array([Y0 - f - pose['grip_r'][1] - n * drawn[1][2], h - pose['grip_r'][2] - n * drawn[2][2]])
    s, e = np.linalg.solve([[drawn[1][0], drawn[1][1]], [drawn[2][0], drawn[2][1]]], want)
    return along(s, e, n)


def along(s, e=0., n=0.):
    return grip.head_local + rest @ Vector((s + SLIDE, e, n))


def bar(name, stations, sides=8):
    """A straight solid on the shaft; each station is (distance from the grip, size along the edge, thickness, edge offset)."""
    return loft(name, 'axe_r', GRAY, [ring(along(s, o), rest.col[0], rest.col[1], w, d, sides, .3) for s, w, d, o in stations])


SLIDE = 1.5  # the fist holds the shaft a little lower than in profile, which shares the 6 cm the two views disagree by
BLADE = [(40.4, 207.2), (49.6, 208.5), (60.4, 206.4), (70, 198.2), (78.6, 185.4), (84, 170.3), (84.4, 159.6), (82.9, 150),
         (75.4, 156.4), (66.8, 160.7), (57, 159), (48, 166), (48, 184), (48.1, 190.7), (46.4, 199.3)]
middle = Vector((sum(p[0] for p in BLADE) / len(BLADE), sum(p[1] for p in BLADE) / len(BLADE)))
inner = [middle + (Vector(p) - middle) * .86 for p in BLADE]
weapon = [
    loft('axe head', 'axe_r', GRAY, [[traced(*p, -2.6) for p in inner], [traced(*p) for p in BLADE], [traced(*p, 2.6) for p in inner]]),
    bar('axe socket', [(31, 20, 12, 0), (34, 23.5, 15, .4), (58, 23.5, 15, .4), (62, 20, 12, 0)]),
    bar('axe handle', [(-28, 10.5, 10.5, 0), (33, 10.5, 10.5, 0)]),
    bar('axe pommel', [(-39.3, 12, 12, 0), (-36.5, 16, 16, 0), (-28.5, 16, 16, 0), (-26, 12, 12, 0)]),
]


def join(pieces, name):
    for p in pieces:
        assert not problems(p), (p.name, problems(p))
    with bpy.context.temp_override(active_object=pieces[0], selected_editable_objects=pieces, selected_objects=pieces):
        bpy.ops.object.join()
    obj = pieces[0]
    obj.name = obj.data.name = name
    obj.data.materials.clear()
    obj.data.materials.append(material)
    for c in obj.users_collection:
        c.objects.unlink(obj)
    bpy.data.collections['LOD0'].objects.link(obj)
    obj.parent = rig
    obj.modifiers.new('Armature', 'ARMATURE').object = rig
    return obj


weapon = join(weapon, 'Battleaxe_LOD0')

# --- arms, shaped in the drawn front pose
match_drawing(rig, weapon, CONFIG['pose'])
bpy.context.view_layer.update()
joint = {n: rig.pose.bones[n].head.copy() for n in ('upperarm_r', 'lowerarm_r', 'hand_r', 'axe_r', 'upperarm_l', 'lowerarm_l', 'hand_l')}
carry = {b.name: b.bone.matrix_local @ b.matrix.inverted() for b in rig.pose.bones}
lean = rig.pose.bones['axe_r'].matrix.to_3x3().col[1].normalized()


def arm(name, bone, rings):
    return loft(name, bone, GRAY, [[carry[bone] @ Vector(p) for p in r] for r in rings])


def tube(name, bone, start, end, stations, side):
    """Rings between two joints; each station is (share of the way, width, depth)."""
    return arm(name, bone, [ring(start.lerp(end, t), end - start, side, w, d) for t, w, d in stations])


E, F = joint['lowerarm_r'], joint['axe_r']
L, W = joint['lowerarm_l'], joint['hand_l']
M = L + (W - L).normalized() * (FORE + PALM)
ACROSS = Vector((1, 0, 0))
body = [
    arm('upper arm right', 'upperarm_r', [slab(*r, 10) for r in (
        (156, -37, -24, -18, 2), (151, -43, -24, -25, 9), (143.5, -48.6, -26, -26.5, 12.5), (137, -49.4, -27, -25, 12),
        (130, -48.7, -28, -22, 11), (118, -48, -31, -15, 11), (109, -46, -36.5, -9, 11), (102, -45, -40, -4, 9))]),
    tube('forearm right', 'lowerarm_r', E, F, ((-.12, 16, 14), (0, 22, 18), (.3, 22, 17), (.75, 18, 19)), UP),
    tube('arm band right', 'lowerarm_r', E + UP * 6, F + UP * 2, ((-.12, 26, 21), (-.05, 30, 23), (.14, 30.5, 23), (.18, 28, 21)), UP),
    tube('bracer right', 'lowerarm_r', E, F, ((.17, 30, 20.5), (.5, 29.5, 21), (.78, 22, 21)), UP),
    arm('hand right', 'hand_r', [ring(F + lean * s + Vector((1.5, 0, 0)), lean, ACROSS, w, d, 10, .55) for s, w, d in ((-16, 22, 17), (-12, 29, 22), (9, 29, 23), (14.5, 20, 17))]),
    arm('upper arm left', 'upperarm_l', [slab(*r, 10) for r in (
        (156, 24, 40, -20, 4), (147, 26, 54, -26, 9), (136, 29, 60, -26, 10), (128, 27.5, 62, -24, 9), (120, 31.5, 65.5, -23, 6), (113, 36, 70.5, -22, 4), (105, 42, 70, -19, 2))]),
    arm('arm band left', 'lowerarm_l', [ring(at(56.4, -8, 111), Vector((.22, 0, -1)), Vector((1, 0, .28)), 33, 29), ring(at(58.4, -5, 99), Vector((.22, 0, -1)), Vector((1, 0, .28)), 37.5, 31)]),
    arm('bracer left', 'lowerarm_l', [ring(at(x, f, h), Vector((.25, 0, -1)), Vector((1, 0, .22)), w, d) for x, f, h, w, d in ((59, -4, 100.3, 33, 28), (61, 1, 90.5, 31, 26), (62, 2, 89, 33, 28), (63.6, 5, 82.5, 34, 27))]),
    arm('hand left', 'hand_l', [slab(h, x0, x1, M_f - d, M_f + d, 10, .35) for h, x0, x1, d in ((91, 50, 75, 9), (84, 47.3, 77.7, 11.5), (73, 43.8, 77.8, 12.5), (64, 47.5, 77.2, 12), (57.5, 56, 72, 9), (55.3, 59, 67, 6)) for M_f in (Y0 - M.y,)]),
]
for bone in rig.pose.bones:
    bone.matrix_basis = Matrix()
rig.data.pose_position = 'REST'

# --- trunk, head and clothing need no pose
torso = loft('torso', 'spine_02', GRAY, [slab(*r, 14, .35) for r in (
    (104, -26, 26, -20, 21), (110, -27, 27, -20.5, 22), (118.8, -30.3, 31.3, -26, 24), (127, -32, 32.3, -30.8, 25.5), (133, -30.5, 31, -31.3, 26.3),
    (142, -31, 31.5, -31.5, 24.5), (150, -36, 34, -30, 21), (158.5, -32, 32, -25.2, 15), (166, -21, 23, -19, 10), (175, -17, 17, -17.5, 5))])
lower = torso.vertex_groups.new(name='spine_01')
lower.add(range(14 * 3), 1, 'REPLACE')
torso.vertex_groups['spine_02'].remove(range(14 * 3))
body += [
    torso,
    loft('head', 'head', GRAY, [slab(*r, 12, .4) for r in (
        (145.2, -7.5, 10, 12, 22), (149, -11, 13.5, 4, 31), (155, -15.5, 17.5, -4, 33.8), (162, -19.4, 20, -12, 33), (169, -18.8, 20, -19, 30.5),
        (175.5, -18.5, 19.5, -18.8, 34.5), (185, -17.5, 18, -18.3, 33), (191.5, -16, 17, -16.3, 29), (198, -11.5, 12.5, -12, 23), (202, -6.5, 8, -4, 14))]),
    loft('belt', 'pelvis', GRAY, [slab(*r, 14, .45) for r in ((93.6, -30, 30, -24, 23), (95, -31.8, 31.8, -25.6, 24), (108, -31, 31, -25.2, 24), (110, -29, 29, -23.5, 23))]),
    loft('buckle', 'pelvis', GRAY, [slab(*r, 8, .8) for r in ((88.3, -11.4, 13.6, 21, 26.6), (109.9, -11.4, 13.6, 21, 26.6))]),
    loft('skirt', 'pelvis', GRAY, [slab(*r, 14, .45) for r in ((96, -30, 30, -24.5, 20), (92, -32.3, 32.3, -25, 20.5), (84, -36.8, 36.8, -26.5, 20.7), (76.3, -41.3, 41.3, -30.8, 21), (72.5, -39.5, 39.5, -28.5, 20.5))]),
    sheet('front cloth', 'pelvis', [(-14.5, 23.5, 93), (16, 23.5, 93), (16, 28.6, 72), (16, 28.9, 54.5), (12.5, 28.1, 51), (8.5, 28.6, 57.5), (1.1, 26.9, 43.6), (-6.3, 28.6, 57.5), (-9.9, 28.1, 51), (-14.5, 28.9, 54.5), (-14.5, 28.6, 72)], 2.5),
    sheet('rear cloth', 'pelvis', [(-14.5, -24, 93), (15.2, -24, 93), (15.2, -28.5, 76), (15.2, -22.3, 71), (15.2, -22, 54.5), (11, -22, 51), (7.5, -22, 57.5), (.5, -22, 43.6), (-6.5, -22, 57.5), (-10.5, -22, 51), (-14.5, -22, 54.5), (-14.5, -22.3, 71), (-14.5, -28.5, 76)], 2),
]
for side, sign in (('right', -1), ('left', 1)):
    tag = side[0]

    def both(h, near, far, f0, f1):
        return (h, *sorted((sign * near, sign * far)), f0, f1)

    thigh = loft(f'thigh {side}', f'thigh_{tag}', GRAY, [slab(*both(*r), 12, .35) for r in (
        (82, 14, 35, -22, 14), (70, 13.5, 40.6, -25, 16.2), (63, 14.5, 42.3, -25.5, 16.4), (56, 15, 43, -23.8, 14.5), (47, 16, 44, -23, 12))])
    shaft_rows = [slab(*both(*r), 12, .45) for r in ((36, 16, 47, -25, 10.5), (26, 16, 49.6, -25, 10.2), (18, 17, 52, -25, 12))]
    body += [
        thigh,
        loft(f'boot {side}', f'calf_{tag}', GRAY, [slab(*both(*r), 12, .5) for r in ((31.5, 13, 48.5, -27, 13), (34, 11.3, 52, -28.8, 14.7), (48, 11.5, 50.5, -28.5, 14.3), (50.8, 14.5, 47.5, -26.5, 12.5))]),
        loft(f'boot shaft {side}', f'calf_{tag}', GRAY, shaft_rows),
        loft(f'boot foot {side}', f'foot_{tag}', GRAY, [slab(*both(*r), 12, .55) for r in (
            (0, 16, 59.5, -28, 28), (4, 15.4, 60, -28.3, 28.5), (14.5, 15.6, 58.6, -28.3, 27.5), (19, 17, 54, -26, 18), (22.5, 20, 51, -24.5, 9))]),
    ]
    ear = [at(sign * 29.2 + .3, -8.7, 188.8), at(sign * 17, 9, 185), at(sign * 17, 7, 171), at(sign * 22.5, 0, 173.5)]
    lift = (ear[1] - ear[0]).cross(ear[2] - ear[0]).normalized()
    body.append(loft(f'ear {side}', 'head', GRAY, [[p - lift * 1.2 for p in ear], [p + lift * 1.2 for p in ear]]))

# --- pauldron: the drawn outline is its widest section, and it closes toward front and back
OUTLINE = [(19.8, 143.5), (23.2, 166), (28.8, 173.4), (34, 171.5), (41, 169), (51, 163.5), (57, 159), (60.5, 153), (63.5, 141), (67, 135), (62.5, 130.3), (41.9, 126.8)]
cx, ch = (sum(p[i] for p in OUTLINE) / len(OUTLINE) for i in (0, 1))
body.append(loft('pauldron', 'clavicle_l', GRAY, [[at(cx + (x - cx) * k, f, ch + (h - ch) * k) for x, h in OUTLINE] for f, k in ((-26, .5), (-23, .85), (-10, 1), (7, .82), (12, .5))]))
body += [spike('pauldron spike top', 'clavicle_l', at(46, -9, 160), at(50, -9, 174.7), 18), spike('pauldron spike side', 'clavicle_l', at(57, -9, 146), at(69, -9, 151), 18),
         spike('pauldron spike front', 'clavicle_l', at(44, 9, 148), at(44, 19, 148.5), 12)]

rig.data.pose_position = 'POSE'
join(body, 'SK_Battle_Orc_LOD0')
target = Path(sys.argv[sys.argv.index('--') + 1]).resolve() if '--' in sys.argv else HERE / 'Battle_Orc.blend'
assert target != (HERE.parent / 'Battle_Orc.blend'), 'the master in the game stays as it is'
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(target), copy=True)
print('BUILT', target, {k: [round(v.x - X0, 1), round(Y0 - v.y, 1), round(v.z, 1)] for k, v in joint.items()}, 'left fist', [round(M.x, 1), round(Y0 - M.y, 1), round(M.z, 1)])
