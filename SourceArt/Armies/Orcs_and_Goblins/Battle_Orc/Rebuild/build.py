"""Build the Battle Orc from its measured drawing. Writes Rebuild/Battle_Orc.blend and never touches the master.

Blender -b SourceArt/Armies/Orcs_and_Goblins/Battle_Orc/Rebuild/Original.blend --python-exit-code 1 -P <this file> -- [output].blend

Numbers are cm from the drawing: x to the character's left, f forward of the boots' midpoint, h above the floor.
Arms are shaped in the drawn pose and carried back to the bind pose, so both match the drawing when the checks pose them.
"""
import json
import sys
from math import cos, radians, sin
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parents[2]))
from review import frame, match_drawing
from shapes import facets, loft, oval, piece_id, problems

CONFIG = json.loads((HERE / 'review.json').read_text())
X0, Y0 = CONFIG['origin_cm']
SKIN, EAR, EAR_IN, NOSE = '#a9961c', '#dba20e', '#9a7010', '#c89a14'
LEATHER, TRIM, CLOTH, WOOD = '#77482a', '#8d5836', '#c03a26', '#8a4320'
IRON, STEEL, BRONZE = '#74605a', '#c7aca4', '#b28a62'
EYE, TOOTH, DARK, TONGUE, SOCKET, HOLE = '#f8d814', '#efc184', '#1a0b04', '#9c2a1e', '#5f420b', '#3b2012'
METAL = {IRON: 1., STEEL: 1., BRONZE: 1.}
BLADE_METAL = .3  # a large flat blade of full metal mirrors the dark ground in Unreal and looks black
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


def solid(name, bone, color, rings, closed=False):
    return loft(name, bone, color, rings, METAL.get(color, 0.), closed)


def sheet(name, bone, thickness, *panels):
    """A hanging cloth from the outlines of its flat panels, top to bottom; each point is (x, f, h)."""
    faces = [[at(*p) for p in panel] for panel in panels]
    return [solid(name, bone, CLOTH, [panel, [p + Vector((0, thickness, 0)) for p in panel]]) for panel in faces]


def spike(name, bone, color, base, tip, width, sides=5, end=.3):
    base, tip = Vector(base), Vector(tip)
    side = UP.cross(tip - base) if abs((tip - base).normalized().z) < .9 else Vector((1, 0, 0))
    return solid(name, bone, color, [ring(base, tip - base, side, width, width, sides, 0), ring(tip, tip - base, side, end, end, sides, 0)])


def rod(name, bone, color, path, up, tall, thick, sizes=None):
    """A finger or bar with a rounded box section that follows a path; up is the direction of its height."""
    path, rings = [Vector(p) for p in path], []
    for i, p in enumerate(path):
        along, end = path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)], sizes[i] if sizes else .78 if i in (0, len(path) - 1) else 1
        rings.append(ring(p, along, up, tall * end, thick * end, 8, .55))
    return solid(name, bone, color, rings)


def paint(obj, name, color, chosen):
    """Give some faces of a piece another name and color."""
    ids, colors = obj.data.attributes['piece'].data, obj.data.color_attributes['Color'].data
    for face in obj.data.polygons:
        if chosen(face):
            ids[face.index].value = piece_id(name)
            for corner in face.loop_indices:
                colors[corner].color_srgb = (*(int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)), METAL.get(color, 0.))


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
    """A point of the blade's middle plane seen at f, h in the profile, moved to the bind pose and then n to one side."""
    want = np.array([Y0 - f - pose['grip_r'][1], h - pose['grip_r'][2]])
    s, e = np.linalg.solve([[drawn[1][0], drawn[1][1]], [drawn[2][0], drawn[2][1]]], want)
    return along(s, e, n)


def along(s, e=0., n=0.):
    return grip.head_local + rest @ Vector((s + SLIDE, e, n))


def bar(name, color, stations, sides=8):
    """A straight solid on the shaft; each station is (distance from the grip, size along the edge, thickness, edge offset)."""
    return solid(name, 'axe_r', color, [ring(along(s, o), rest.col[0], rest.col[1], w, d, sides, .3) for s, w, d, o in stations])


SLIDE = 1.5  # the fist holds the shaft a little lower than in profile, which shares the 6 cm the two views disagree by
OUTER = [(40.3, 206.3), (48, 207.6), (57.3, 206), (65.8, 202.2), (74.2, 194.7), (81.2, 182.3), (83.8, 169), (84.2, 160.4), (82.7, 149.7)]
INNER = [(41.3, 205.8), (47, 202.2), (55, 199.8), (62.1, 195.6), (68.4, 188.5), (72.2, 180.1), (75.4, 170.3), (76.1, 159.8), (81.9, 151.2)]
BACK = [((75.4, 156.2), (72.5, 161)), ((70.8, 159.4), (68.5, 164)), ((65.6, 161), (63.6, 165.4)), ((61, 160.6), (59, 164.6)), ((57, 158.9), (54.5, 161.6)), ((48, 164), (48, 165)), ((48.3, 185), (51, 185)), ((48.4, 192), (51, 191.5)), ((46, 199), (48, 198.6))]
THICK = 2.9
OUTER, INNER = ([(f + (f - 48) * .016, h + max(0, h - 160) * .02) for f, h in line] for line in (OUTER, INNER))  # the front and rear draw a larger head
face = INNER + [b for _, b in BACK]
depth = [.3] + [THICK] * 7 + [.3] + [THICK] * len(BACK)  # both ends of the crescent close to a point
weapon = [
    loft('axe head', 'axe_r', IRON, [[traced(*p, -t) for p, t in zip(face, depth)], [traced(*p) for p in INNER + [a for a, _ in BACK]], [traced(*p, t) for p, t in zip(face, depth)]], BLADE_METAL),
    loft('axe edge bevel', 'axe_r', STEEL, [[traced(*i, -t), traced(*o), traced(*i, t)] for i, o, t in zip(INNER, OUTER, [.4] + [THICK + .1] * 7 + [.4])], BLADE_METAL),
    bar('axe socket', IRON, [(31, 19, 11, .4), (34, 23.5, 15, .4), (58, 23.5, 15, .4), (62, 18.5, 11, .4)]),
    bar('axe handle', WOOD, [(-28, 10.5, 10.5, 0), (33, 10.5, 10.5, 0)]),
    bar('axe pommel', STEEL, [(-39.3, 12, 12, 0), (-36.5, 16, 16, 0), (-28.5, 16, 16, 0), (-26, 12, 12, 0)]),
]
for side in (-1, 1):
    weapon += [spike('axe stud', 'axe_r', STEEL, traced(47.5, h, side * 7.2), traced(47.5, h, side * 9.6), 6.2, 6) for h in (176.7, 165.4)]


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


def arm(name, bone, color, rings):
    return solid(name, bone, color, [[carry[bone] @ Vector(p) for p in r] for r in rings])


def blended(name, upper, lower, color, rings, shares):
    """Skin across a joint. Each ring follows the lower bone by its share, and still has its drawn shape in the drawn pose."""
    mix = [carry[upper].inverted() * (1 - s) + carry[lower].inverted() * s for s in shares]
    obj = solid(name, lower, color, [[m.inverted() @ Vector(p) for p in r] for m, r in zip(mix, rings)])
    obj.vertex_groups.new(name=upper)
    for i, s in enumerate(shares):
        points = range(i * len(rings[0]), (i + 1) * len(rings[0]))
        for bone, weight in ((lower, s), (upper, 1 - s)):
            obj.vertex_groups[bone].add(points, weight, 'REPLACE') if weight else obj.vertex_groups[bone].remove(points)
    return obj


def posed(obj, bone):
    """Carry a piece made in the drawn pose back to the bind pose."""
    obj.data.transform(carry[bone])
    return obj


def tube(name, bone, color, start, end, stations, side):
    """Rings between two joints; each station is (share of the way, width, depth)."""
    return arm(name, bone, color, [ring(start.lerp(end, t), end - start, side, w, d) for t, w, d in stations])


E, F = joint['lowerarm_r'], joint['axe_r']
L, W = joint['lowerarm_l'], joint['hand_l']
M = L + (W - L).normalized() * (FORE + PALM)
ACROSS = Vector((1, 0, 0))
CUFF, BAND = at(-51, .9, 116.1), Vector((-.68, -1, -.3)).normalized()  # the drawn band stands nearly upright and wraps outward
SLEEVE = E + Vector((-3, 0, -.3))  # the bracer sits a little outside the elbow


def cuff(x, f, h, width, depth):
    """A ring square to the left forearm, which runs down, forward and slightly out."""
    return ring(at(x, f, h), Vector((.24, -.32, -1)), Vector((1, 0, .24)), width, depth)


def level(h, x0, x1, f0, f1):
    return ring(at((x0 + x1) / 2, (f0 + f1) / 2, h), -UP, ACROSS, x1 - x0, f1 - f0, 10, .45)


BACK_OF_HAND = ((58, 87), (71, 87), (77.4, 80.5), (77.2, 70), (73.4, 65.8), (68.6, 66.4), (60, 72), (60, 79))
body = [
    # the shoulder is a faceted ball that overlaps the biceps; each ring runs front, outside, back, inside
    arm('upper arm right', 'upperarm_r', SKIN, [[at(*p) for p in r] for r in (
        ((-25, 4.5, 160.5), (-29, 4.8, 159.6), (-31, 1, 160), (-32.6, -10, 160.8), (-31.4, -17.6, 160), (-26, -17, 161), (-17, -12, 164), (-17, -2, 163)),
        ((-26, 11.4, 148), (-37.4, 11.4, 146), (-46.4, 5.5, 146), (-48, -9.5, 146), (-42.4, -21.5, 146), (-30, -25.6, 148), (-16, -12, 149), (-16, 2, 149)),
        ((-28, 12, 137), (-38, 12, 137), (-48.6, 5.4, 137), (-50.3, -8.6, 137), (-45, -21.5, 137), (-32, -27.2, 137), (-18, -14, 136), (-18, 4, 137)),
        ((-28, 11, 129), (-37, 11, 129), (-47.4, 4.6, 129), (-48.8, -8.2, 129), (-43.6, -20.4, 129), (-32, -25.8, 129), (-20, -13, 131), (-20, 3, 132)))]),
    blended('biceps right', 'upperarm_r', 'lowerarm_r', SKIN, [level(139, -44, -28, -20, 8), level(131, -47, -27.5, -24.5, 8.4), ring(at(-43.8, -4.8, 121.4), BAND - UP, ACROSS, 22.5, 26.5), ring(CUFF - BAND * 6, BAND, ACROSS, 23.5, 25.5), ring(CUFF, BAND, ACROSS, 23.5, 25.5),
                                                                ring(CUFF + BAND * 7.4, BAND, ACROSS, 24.6, 27), ring((CUFF + BAND * 7.4).lerp(SLEEVE.lerp(F, .17), .5) + Vector((-1, -1, 1)), BAND + (F - SLEEVE).normalized(), ACROSS, 22, 26), ring(SLEEVE.lerp(F, .17) + UP * .4, F - SLEEVE, ACROSS, 18.6, 23.4), ring(SLEEVE.lerp(F, .25), F - SLEEVE, ACROSS, 17, 21)], (0, 0, .15, .35, .5, .65, .85, 1, 1)),
    tube('wrist right', 'lowerarm_r', SKIN, SLEEVE, F, ((.3, 22, 16), (.82, 20.5, 17)), UP),
    blended('arm band right', 'upperarm_r', 'lowerarm_r', CLOTH, [ring(CUFF + BAND * s, BAND, ACROSS, 27 + g, 29 + g) for s, g in ((-6, -1), (-5.2, 1.6), (0, 2.8), (5.2, 1.6), (6, -1))], (.5,) * 5),
    tube('bracer right', 'lowerarm_r', LEATHER, SLEEVE, F - UP * 1.2, ((.12, 22, 18), (.13, 24.4, 19.5), (.5, 24.4, 19.5), (.77, 22, 19.5), (.78, 18, 17)), UP),
    tube('bracer ring back right', 'lowerarm_r', TRIM, SLEEVE, F - UP * 1.2, ((.12, 24, 20), (.14, 26.6, 21.6), (.25, 26.6, 21.6), (.27, 24.4, 20)), UP),
    tube('bracer ring front right', 'lowerarm_r', TRIM, SLEEVE, F - UP * 1.2, ((.65, 24, 19), (.67, 27, 23), (.78, 26.4, 23), (.8, 23.5, 19)), UP),
    arm('hand right', 'hand_r', SKIN, [ring(F + lean * s + Vector((x, 3.6, 0)), lean, ACROSS, w, d, 8, .5) for s, x, w, d in ((-14.5, .2, 19, 13), (-10.5, -.6, 27, 18.4), (3, -1, 28, 19), (9.5, -.4, 26.6, 18), (14.4, .6, 21.5, 14))]),
    blended('upper arm left', 'clavicle_l', 'upperarm_l', SKIN, [slab(*r, 10) for r in (
        (156, 24, 38, -17, 1), (147, 27, 49, -20, 5), (136, 29, 56, -21, 7), (128, 27.5, 61, -20.5, 6), (120, 31.5, 65.8, -21.5, 5), (113, 37, 69.5, -19, 5), (105, 44, 69, -14, 6))], (.1, .25, .45, .65, .9, 1, 1)),
    arm('arm band left', 'lowerarm_l', CLOTH, [cuff(*r) for r in ((56, -7, 112.2, 30, 26), (56.4, -6.5, 110.5, 33, 29), (58.2, -2, 101.5, 37, 31), (58.5, -1.5, 100, 33, 27))]),
    arm('bracer left', 'lowerarm_l', LEATHER, [cuff(*r) for r in ((59, -1, 100.3, 33, 28), (61, 4, 90.5, 31, 26), (62.5, 7.5, 84, 29, 24))]),
    arm('bracer ring left', 'lowerarm_l', TRIM, [cuff(*r) for r in ((61.7, 4, 90.6, 31, 26), (62, 5, 88.8, 34, 29), (63.5, 8.5, 82.5, 34, 28), (63.8, 9.2, 80.8, 30, 25))]),
    # the back of the hand, a section across the knuckles carried from rear to front, and the palm seen inside the curl
    arm('hand left', 'hand_l', SKIN, [[at(x, f, h) for x, h in line] for f, line in (
        (0, ((65.5, 84), (70, 84), (75.6, 79), (75.6, 70), (72, 67), (69.6, 67.4), (66.4, 68.4), (66, 77))),
        (5, [(min(x, 76.4), h) for x, h in BACK_OF_HAND]), (11, BACK_OF_HAND), (17.4, [(min(x, 76.8), h) for x, h in BACK_OF_HAND]),
        (22.4, ((60, 79.5), (70, 80), (73.6, 77), (73.6, 69), (71, 66.6), (69.4, 67), (60, 72.4), (60, 76.5))))]),
    arm('hand left', 'hand_l', SKIN, [[at(x, f, h) for x, h in ((55, 85), (63, 85), (64, 70), (57, 66), (50.5, 68), (50, 78))] for f in (8, 16.5)]),
]
paint(next(o for o in body if o.name == 'biceps right'), 'forearm right', SKIN, lambda f: min(f.vertices) >= 40)
flank = (F - E).cross(UP).normalized()
flank *= -1 if flank.x > 0 else 1
stud = F.lerp(E, .58) + UP * 2 + flank * 9
body.append(posed(spike('bracer stud right', 'lowerarm_r', STEEL, stud, stud + flank * 4.5, 8, 4), 'lowerarm_r'))
# four fingers that start at the knuckles, as in the detached turnaround; they lie square to the handle and end around it
square = Vector((lean.z, 0, -lean.x))
for i, (s, w, d, size) in enumerate(((10.3, 7.1, 7, .94), (3.5, 7.3, 7.4, 1.05), (-3.4, 7.1, 7.2, 1.04), (-10, 6.5, 6.4, .96))):
    k = F + lean * s + Vector((0, (1.5, 1, 1.2, 2.1)[i], 0))
    body.append(posed(rod(f'finger right {i + 1}', 'hand_r', SKIN, [k + square * x * size + Vector((0, y, 0)) + lean * z for x, y, z in ((-11.6, -1.5, 0), (-9.8, -6.6, 0), (-6, -9.8, 0), (2.2, -9.7, 0), (6.6, -6, -.9), (6.4, .5, -1.4))], lean, w, d, (.82, 1, 1.07, 1, .8, .62)), 'hand_r'))
body.append(posed(rod('thumb right', 'hand_r', SKIN, [F + Vector(p) for p in ((8.6, 7, 4.6), (11.2, 2.4, 9.8), (12.2, -3.6, 11), (12.2, -7.4, 8), (11.3, -8.6, 2), (10.9, -8, -.4))], Vector((.3, 1, 0)), 8, 9.4, (.7, .96, 1.04, 1, .92, .58)), 'hand_r'))
# each finger goes down from the back of the hand, around the knuckle and up into the palm; the outer two show their curl
CURL = ((72, 71), (76.4, 69), (75.8, 64.2), (63, 54.6), (50.5, 60.5), (49.4, 68.5), (54, 73.4), (60, 73))
LAST = ((70, 70.8), (75.3, 69), (74.8, 64.2), (63.2, 55), (53.2, 61.4), (54.2, 69), (58.8, 72.8), (65.6, 70))
FRONT = ((68, 69.6), (72.8, 68.6), (72.2, 65.2), (59.6, 60.4), (54.8, 63), (54, 70), (56.6, 71.8), (60, 72.6))
REAR = ((70, 69), (74, 68), (73.8, 65.2), (62.8, 60), (56.4, 64), (57.2, 69.4), (59.2, 71.4), (64.6, 69.4))
for i, (front, back) in enumerate(((22.6, 17.2), (17.2, 11.4), (11.4, 5.8), (5.8, .2))):
    full = LAST if i == 3 else [(64 + (x - 64) * (.955, 1.01, 1)[i], 67 + (h - 67) * (.955, 1.01, 1)[i]) for x, h in CURL]
    edge = [(64 + (x - 64) * .92, 67 + (h - 67) * .92) for x, h in full]
    rows = [(front, edge if i else FRONT), (front - (1.2 if i else 2.6), full), (back + (1.2 if i < 3 else 2.4), full), (back, edge if i < 3 else REAR)]
    body.append(arm(f'finger left {i + 1}', 'hand_l', SKIN, [[at(x, f, h) for x, h in line] for f, line in rows]))
body.append(posed(rod('thumb left', 'hand_l', SKIN, [at(*p) for p in ((58.5, 14, 83), (52.6, 17, 79.6), (49.2, 18.6, 73.4), (51.6, 18.8, 67.8))], Vector((0, 1, 0)), 9.4, 8.8), 'hand_l'))
for bone in rig.pose.bones:
    bone.matrix_basis = Matrix()
rig.data.pose_position = 'REST'

# --- trunk, head and clothing need no pose


def mirrored(name, bone, color, corners, planes=None, place=at):
    """A piece from one half: corners at x = 0 are shared. planes names the corners of each face; without it the piece is their hull."""
    names = [(k, 1) for k in corners] + [(k, -1) for k, p in corners.items() if p[0]]
    spot = {n: i for i, n in enumerate(names)}
    faces = [[spot.get((k, side), spot[k, 1]) for k in plane.split()] for plane in planes.replace('\n', ' ').split('|') for side in (1, -1)] if planes else None
    faces = list({frozenset(f): f for f in faces}.values()) if faces else None
    return facets(name, bone, color, [place(side * corners[k][0], *corners[k][1:]) for k, side in names], faces), names


# every drawn plane of the trunk: n neck opening, c collar, p chest, u stomach, o flank, s side, b shoulder blade, v spine, l loin, w waist
torso, names = mirrored('torso', 'spine_02', SKIN, dict(
    t0=(0, 0, 158), tb=(0, -19, 161), n0=(0, 18.4, 150), n1=(9, 17.6, 150.3), n2=(15, 9, 152.5),
    c0=(0, 22.8, 141), c1=(9.5, 24.2, 140.8), p0=(0, 24.8, 131.2), p1=(23.3, 8.5, 149.5), p2=(30.4, 9, 138.5), p3=(20, 22, 128.7), p4=(10, 26.8, 130.4),
    u0=(0, 21.4, 124.5), u1=(15.2, 20, 119.2), u2=(12.6, 22.4, 113.2), u3=(0, 23.8, 117.5), u4=(20.5, 17.6, 120.4),
    o1=(25.2, 13.5, 120), s1=(33, -15.86, 152), s2=(30.6, 0, 127), s3=(29.8, -2, 117.5), s4=(31, -12, 127.5),
    b0=(4.2, -22.34, 156.8), b1=(20.4, -11.23, 164.6), b2=(31.7, -15.2, 158.4), b3=(22.4, -26.74, 148.8), b4=(10, -30.54, 147.5), b5=(29.5, -23.17, 138.3), b6=(24.6, -23.62, 129.2), b7=(18.2, -25.21, 125.5), b8=(6.7, -29.72, 132.3),
    v0=(0, -22.08, 155.6), v1=(0, -28.24, 147), v2=(0, -28.17, 130), v3=(0, -18.17, 115), l1=(24.4, -14.35, 120), l2=(14.5, -19.4, 116.8),
    w0=(0, 21.5, 104), w1=(11, 21, 104), w2=(22, 14.5, 104), w3=(26.4, 0, 104), w4=(22.5, -14.38, 104), w5=(11, -20.47, 104), w6=(0, -19.39, 104)),
    """n0 n1 t0|n1 n2 t0|n2 p1 b1 t0|t0 b1 tb|n0 n1 c1 c0|n1 n2 p1 c1|c0 c1 p4 p0|c1 p1 p2 p3 p4|p0 p4 u1 u0|p4 p3 u4 u1|u0 u1 u2 u3|p3 p2 o1 u4|u1 u4 u2|u4 o1 w2 u2|u3 u2 w1 w0|
    u2 w2 w1|p2 s2 s3 o1|o1 s3 w3 w2|p1 b1 b2|p1 b2 s1|p1 s1 p2|p2 s1 b5 s2|s2 b5 s4|s2 s4 s3|s4 b5 b6|s4 b6 l1|s3 s4 l1|s3 l1 w4 w3|tb b0 v0|tb b1 b0|b0 b1 b2 b3 b4|b2 s1 b5 b3|
    b4 b3 b5 b6 b7 b8|v0 b0 b4 v1|v1 b4 b8 v2|v2 b8 b7 l2 v3|b7 b6 l1 l2|l2 l1 w4 w5|v3 l2 w5 w6|w0 w1 w2 w3 w4 w5 w6""")
waist = [i for i, (k, _) in enumerate(names) if k[0] in 'wl' or k in ('u2', 'u3', 's3', 'v3')]
torso.vertex_groups.new(name='spine_01').add(waist, 1, 'REPLACE')
torso.vertex_groups['spine_02'].remove(waist)
hidden = [i for i, (k, _) in enumerate(names) if k[0] == 'w']  # behind the belt, so it stays there
torso.vertex_groups['spine_01'].add(waist, .55, 'REPLACE')
torso.vertex_groups['spine_01'].remove(hidden)
torso.vertex_groups.new(name='pelvis').add(waist, .45, 'REPLACE')
torso.vertex_groups['pelvis'].add(hidden, 1, 'REPLACE')


def collar(*half):
    """A neck ring from its left half, middle of the back to middle of the throat."""
    return [at(*p) for p in half] + [at(-x, f, h) for x, f, h in half[-2:0:-1]]


MID = 1.1  # the drawn jaw sits this far to the left; the crown is nearly centered
# the crease behind the head is where the neck leaves the skull; from there it slopes out into the back
neck = solid('neck', 'neck_01', SKIN, [[p + Vector((MID if i < 2 else 0, 0, 0)) for p in collar(*r)] for i, r in enumerate((
    ((0, -12, 180), (8, -11, 180), (12, -6, 178), (11, 2, 172), (8, 7, 166), (0, 8, 166)),
    ((0, -17.8, 175.6), (10.5, -14.2, 175.8), (17.4, -7, 172), (12.5, 1, 166), (9.5, 8, 159), (0, 9.5, 158)),
    ((0, -22.8, 163.7), (16, -17, 164.4), (21.3, -11, 164.6), (14.5, 1, 160), (11, 11, 153.5), (0, 13, 152.5)),
    ((0, -22.6, 155.4), (8, -18.6, 154), (29.5, -11, 156.4), (23, 3, 154), (14.5, 14.5, 148.5), (0, 16.5, 147.5)),
    ((0, -20, 146), (10, -18, 146), (18, -9, 146), (16, 1, 146), (11, 9, 143), (0, 11, 143))))])

# --- head: every drawn plane by its corners, half of it mirrored. Names: c, b, a, s skull; e, p, g cheek; j, k, m jaw; l, i, t, u lips; r eye; d, q insides
CORNERS = dict(
    c0=(0, 2.6, 202), c1=(0, 13, 201.8), c2=(0, 19.6, 199.4), c3=(0, 24, 195), c4=(0, 25.8, 189.8), c5=(0, 26, 185), c6=(0, 28, 180.8),
    b1=(0, -8, 200.3), b3=(0, -17.2, 191), b4=(0, -18.3, 182.2), b5=(0, -17.8, 175.6), a0=(9.8, 3.9, 199.6), a1=(9.8, 17.8, 195.8), a2=(9.8, 18.4, 190.6),
    ab1=(11.4, -7.6, 198.4), ab3=(11, -13.6, 190), ab4=(10.8, -15.2, 182.4), ab5=(10.5, -14.2, 175.8), s0=(17, 1.7, 191.8), s1=(16.6, 15, 188.8),
    s3=(16.6, -6.5, 192.2), s4=(16.9, -8, 182.6), s5=(17.2, -7, 172), e0=(17.1, 10.6, 183.5), e1=(16.7, 10.4, 178.4), e2=(17.2, -0.8, 181),
    e3=(16.8, 1.1, 168), p1=(15.7, 14.4, 179.3), p2=(16, 18.2, 182.4), g1=(13.2, 21.1, 175.4), g2=(16, 16.1, 158.4), j1=(18.8, 6.3, 168),
    j2=(19.2, 6.8, 159), j3=(16.8, 6.8, 153.6), j4=(11.6, 20, 147.5), k1=(9.2, 25.9, 146.5), k0=(0, 27.4, 146.6), m0=(0, 31.2, 148.4),
    m1=(8.1, 30, 148.2), m2=(13.3, 24.9, 148.6), l0=(0, 34.4, 155.6), l1=(7.9, 33.2, 155), l2=(12, 27.7, 152.6), l3=(15.3, 18.2, 156),
    i0=(0, 31.1, 156.6), i1=(7.2, 30, 156), i2=(10.9, 25.4, 154.2), mc=(13.7, 19.3, 156.6), mb=(12.2, 18.9, 161), ma=(9.9, 20.8, 168),
    u2=(8.5, 24.9, 173), t0=(0, 32.8, 172.7), t1=(4.1, 32, 172.6), u0=(0, 32.5, 171.4), u1=(4.1, 31.7, 171.4), r1=(13.4, 19, 183),
    r2=(12, 21, 180), r3=(7.9, 23.8, 178.2), r4=(4, 26.6, 179.6), r5=(2.6, 26, 184), r6=(12, 16.4, 186), w1=(14.2, 5.3, 168),
    w2=(14.7, 4.8, 159.5), v0=(0, 6.8, 153), v1=(11.6, 6.8, 153), n5=(0, -10.4, 172), n6=(10.5, -8.5, 172), du0=(0, 9, 169.8), du1=(3.4, 9, 169.8),
    du2=(6.8, 9, 171.4), dma=(8.7, 9, 167.2), dmb=(10.3, 9, 161.6), dmc=(11, 9, 158.1), di2=(8.7, 9, 156.2), di1=(5.8, 9, 157.6), di0=(0, 9, 158.1),
    qr1=(12, 16, 182.6), qr2=(11, 17.8, 180.6), qr3=(7.8, 20.6, 179.2), qr4=(4.8, 23, 180.2), qr5=(3.8, 22.6, 183.4), qr6=(11, 13.6, 185))
PLANES = dict(
    skin='''c0 c1 a1 a0|c1 c2 a1|c2 c3 a1|c3 c4 a2 a1|c0 a0 ab1 b1|b1 ab1 ab3 b3|b3 ab3 ab4 b4|b4 ab4 ab5 b5|a0 a1 s1 s0|a1 a2 s1|a0 s0 s3 ab1|
    ab1 s3 ab3|ab3 s3 s4 ab4|ab4 s4 s5 ab5|s0 s1 e0 e2|s0 e2 s4 s3|s4 e2 e3 s5|e0 e1 e2|e1 j1 w1 e3 e2|s1 p2 e0|e0 p2 p1|e0 p1 e1|
    p2 g1 p1|e1 p1 g1 g2 j2 j1|c4 r5 r6 a2|c4 c5 r5|c5 c6 r4 r5|a2 r6 s1|s1 r6 r1 p2|p2 r1 r2 g1|g1 r2 r3|r3 u2 g1|r3 r4 t1 u2|
    r4 c6 t0 t1|t0 u0 u1 t1|t1 u1 u2|g1 u2 ma|g1 ma mb g2|g2 mb mc l3|g2 l3 j2|l3 m2 j2|l3 l2 m2|l2 l1 m1 m2|l1 l0 m0 m1|l3 mc i2 l2|
    l2 i2 i1 l1|l1 i1 i0 l0|j2 m2 j4 j3|m2 m1 k1 j4|m1 m0 k0 k1|k0 v0 v1 k1|k1 v1 j3 j4|j1 j2 w2 w1|j2 j3 w2|j3 v1 w2|e3 w1 n6 s5|
    w1 w2 v1 n6|v1 v0 n5 n6|s5 n6 ab5|ab5 n6 n5 b5''',
    mouth='''u0 u1 du1 du0|u1 u2 du2 du1|u2 ma dma du2|ma mb dmb dma|mb mc dmc dmb|mc i2 di2 dmc|i2 i1 di1 di2|i1 i0 di0 di1|
    du0 du1 du2 dma dmb dmc di2 di1 di0''',
    socket='''r1 r2 qr2 qr1|r2 r3 qr3 qr2|r3 r4 qr4 qr3|r4 r5 qr5 qr4|r5 r6 qr6 qr5|r6 r1 qr1 qr6|qr1 qr2 qr3 qr4 qr5 qr6''')


def on_head(x, f, h):
    return at(MID * min(1, (210 - h) / 30) + x, f, h)


head, names = mirrored('head', 'head', SKIN, CORNERS, '|'.join(PLANES.values()), on_head)
inside = {first: {i for i, (k, _) in enumerate(names) if k[0] == first} for first in 'dq'}
paint(head, 'open mouth', DARK, lambda f: inside['d'] & set(f.vertices))
paint(head, 'eye socket', SOCKET, lambda f: inside['q'] & set(f.vertices))
body += [
    torso, neck, head,
    solid('mouth depth', 'head', DARK, [slab(h, MID - w, MID + w, 12, f, 10, .4) for h, w, f in ((156.6, 10.4, 27), (163, 11, 27), (171.4, 7.6, 27))]),
    mirrored('nose', 'head', NOSE, dict(root=(0, 29.6, 182), top=(2.9, 28.8, 181.4), ridge=(0, 35, 178), front=(0, 34.8, 176.4), tip=(0, 33, 173.4), cheek=(3.3, 31, 178.4), wing=(5.4, 29.2, 177),
        flare=(5, 30.2, 175.5), base=(1.5, 32.4, 174.3), back=(4, 24, 176), deep=(2.4, 24, 181)), place=on_head)[0],
    solid('tongue', 'head', TONGUE, [slab(h, MID - w, MID + w, 14.5, f, 8, .35) for h, w, f in ((155.8, 9.2, 29.5), (159.4, 8.2, 29.0), (161.8, 5.8, 27.6))]),
    solid('belt', 'pelvis', LEATHER, [slab(*r, 14, .45) for r in ((93.6, -30, 30, -24, 23), (95, -31.8, 31.8, -25.6, 24), (108, -31, 31, -25.2, 24), (110, -29, 29, -23.5, 23))]),
    solid('buckle', 'pelvis', BRONZE, [[at(1.1 + sx * w, f, 98.9 + sz * t) for w, t, f in ((12.5, 10.8, 23), (12.5, 10.8, 25.8), (11.8, 10.1, 26.6), (8.2, 6.4, 26.6), (8.2, 6.4, 23))]
                                       for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))], closed=True),
    rod('buckle prong', 'pelvis', BRONZE, [at(-8.5, 26.8, 98.8), at(-3.3, 26, 98.8)], UP, 2.6, 2),
    spike('buckle peg', 'pelvis', BRONZE, at(7.3, 23.4, 98.8), at(7.3, 26, 98.8), 2.6, 6, .8),
    solid('skirt', 'pelvis', LEATHER, [slab(*r, 16, .45) for r in ((96, -30, 30, -24.5, 20), (76.3, -42, 42, -29.7, 21), (72.5, -39.5, 39.5, -27.5, 20.5), (73.5, -35, 35, -24, 17))]),
    *sheet('front cloth', 'pelvis', 2.5, *[[(1.1, 26, 91.5), (edge, 25.1, 91.5), (edge, 24, 72), (1.1, 29, 66)] for edge in (-14.5, 16)],
           *[[(x, 29 - abs(x - 1.1) * .34 - (66 - h) * .09, h) for x, h in half] for half in (
               ((1.1, 66), (16, 72), (16, 54), (12.5, 50.8), (8.5, 55.5), (1.1, 43.6)), ((1.1, 66), (-14.5, 72), (-14.5, 54), (-9.9, 50.8), (-6.3, 55.5), (1.1, 43.6)))]),
    *sheet('rear cloth', 'pelvis', 1, *[panel for edge, c, n in ((-14.5, -10.5, -6.5), (15.2, 11, 7.5)) for panel in (  # over the skirt and its hem, then in between the legs; folded to a V
        [(edge, -24.5, 93.5), (.5, -24.7, 93.5), (.5, -27.9, 75.5), (edge, -27.5, 76.5)], [(edge, -27.5, 76.5), (.5, -27.9, 75.5), (.5, -23.9, 61), (edge, -24.5, 67)],
        [(edge, -24.5, 67), (.5, -23.9, 61), (.5, -20.6, 43.6), (n, -21.6, 57), (c, -21.6, 50.5), (edge, -21.6, 54)])]),
]
skirt = next(o for o in body if o.name == 'skirt')
for v in skirt.data.vertices:  # the flaps make the front hem
    v.co.z += 4 if v.co.y < Y0 - 8 and abs(v.co.x - X0) < 34 and v.co.z < 77 else 0
for hem, under in zip(skirt.data.vertices[16:32], skirt.data.vertices[32:48]):  # flat under the rear cloth, which then hangs without a kink
    if hem.co.y > Y0 + 20:
        hem.co.y = Y0 + (27.2 if abs(hem.co.x - X0) < 20 else 29.8)
        under.co.y = hem.co.y - 2.4
way, off = Vector((-43.5, 0, -27.3)).normalized(), Vector((27.3, 0, -43.5)).normalized()


def strip(t, k):
    """A point of the strap, t along it and k widths to one side, on the surface of the back."""
    p = at(21.9, 0, 140.6) + way * t + off * k
    p.y = torso.ray_cast(Vector((p.x, Y0 + 60, p.z)), Vector((0, -1, 0)))[1].y
    return p


for name, color, span, width, thick in (('back strap', LEATHER, (-6, 48), 9.5, .7), ('strap patch', TRIM, (-4, 12), 12, 1.6)):
    rings = []
    for t in np.linspace(*span, 8 if width < 12 else 4):
        low, high = strip(t, -width / 2), strip(t, width / 2)
        # stiff leather bridges the creases
        y_low, y_high = (max(strip(min(max(t + d, span[0]), span[1]), k * width).y for d in (-5, -2.5, 0, 2.5, 5) for k in ks) + thick for ks in ((-.5, -.25, 0), (0, .25, .5)))
        rings.append([low - Vector((0, 3, 0)), high - Vector((0, 3, 0)), Vector((high.x, y_high, high.z)), Vector((low.x, y_low, low.z))])
    if width < 12:
        rings.append([p + way * 8.5 - Vector((0, 4.5 + 6 * (n < 2), 0)) for n, p in enumerate(rings[-1])])  # a square end at the side of the back
    body.append(solid(name, 'spine_02', color, rings))
knot = strip(8.5, 0)
knot.y = max(v.co.y for v in body[-1].data.vertices) - .8
body.append(spike('strap stud', 'spine_02', STEEL, knot, knot + Vector((0, 2, 0)), 5.5, 6, 2))
for side, sign in (('right', -1), ('left', 1)):
    tag = side[0]

    def both(h, near, far, f0, f1):
        return (h, *sorted((sign * near, sign * far)), f0, f1)

    thigh = solid(f'thigh {side}', f'thigh_{tag}', SKIN, [[Vector(p) - UP * .1 * (abs(p[0] - X0) - 28) for p in slab(*both(*r), 8, .3)] for r in (
        (82, 14, 35, -22, 14), (73, 13.6, 39, -24.6, 15.4), (63, 13.4, 42.6, -27, 16.9), (57.5, 13.8, 43.4, -26.4, 17), (48, 16.6, 39.4, -21, 10.8))])
    shaft_rows = [[Vector(q) + UP * fold * (Y0 - q[1]) for q in slab(*both(*r), 12, .45)] for *r, fold in (  # two soft folds rise toward the front of the ankle
        (36, 16, 47, -25.5, 11.3, 0), (30, 16, 48.4, -25.5, 11.2, .05), (26.5, 16.6, 48.8, -25, 9.2, .1), (23.2, 15.8, 50.6, -25.8, 11.4, .1), (18, 17, 52, -25, 12, 0))]

    def arch(top, bottom, near, far, high, shoulder):
        """A section across the foot; top and bottom say how far forward its crown and its sole are."""
        w, middle = far - near, (top + bottom) / 2
        return [at(sign * x, f, h) for x, f, h in ((near, bottom, 0), (near + .02 * w, middle, shoulder), (near + .13 * w, top, high * .87), (near + .3 * w, top, high), (far - .36 * w, top, high), (far - .15 * w, top, high * .87), (far - .02 * w, middle, shoulder), (far, bottom, 0))]

    foot = solid(f'boot foot {side}', f'foot_{tag}', LEATHER, [arch(*r) for r in (
        (-27.2, -28.7, 25, 50, 15, 9.5), (-24, -24.6, 17.6, 57.4, 19.4, 12.4), (-18, -19, 15.5, 59.8, 22.3, 13.5), (-1, 3, 15.5, 60, 22, 13.8),
        (12, 12.5, 15.8, 59.6, 21.6, 13.4), (21, 21.6, 18.4, 57, 17.6, 11.6), (27.3, 28.9, 25.5, 49.8, 12.6, 9.2))])
    paint(foot, f'boot toe {side}', TRIM, lambda f: min(f.vertices) >= 24)  # the lighter planes over the toes
    body += [
        thigh,
        solid(f'boot {side}', f'calf_{tag}', TRIM, [slab(*both(*r), 12, .5) for r in ((31.5, 13, 48.5, -27, 13), (34, 11.3, 52, -29.4, 15.4), (48, 11.5, 50.5, -28.9, 15), (50.8, 14.5, 47.5, -26.5, 12.5))]),
        solid(f'boot shaft {side}', f'calf_{tag}', LEATHER, shaft_rows),
        foot,
    ]
    def put(x, f, h):
        return at(MID + sign * x, f, h)

    brow = [(10.1, 21, 193), (.7, 30.6, 189), (14.4, 17.4, 186), (11.8, 25.4, 186.6), (2.4, 33.6, 184.4), (.7, 32.2, 184.8), (13.6, 19.2, 183.8), (2.6, 30.4, 181), (.9, 30.4, 182), (11, 13, 188), (11, 13, 185), (1.2, 23, 184)]
    gaze = Vector((sign * .28, -1, 0))
    tilt = Vector((1, 0, sign * .26)).normalized()  # angry downward slant toward the nose bridge
    body += [
        facets(f'brow {side}', 'head', SKIN, [put(*p) for p in brow]),
        solid(f'eye {side}', 'head', EYE, [ring(put(8.1, f, 181.5), gaze, tilt, w, h, 8, 0) for f, w, h in ((18, 5, 4.4), (22.6, 5, 4.4), (22.9, 4.4, 3.8))]),
        solid(f'tusk {side}', 'head', TOOTH, [ring(put(*p), UP, ACROSS, w, w, 7, 0) for p, w in (
            ((10.2, 25.6, 152.5), 5.4), ((11.5, 29, 156.2), 7.2), ((11.9, 29.8, 160.2), 6), ((11.4, 29.3, 163.8), 3.4), ((10.8, 27.0, 166.5), .4))]),
        spike(f'fang {side}', 'head', TOOTH, put(6.5, 27, 173), put(6.3, 28.2, 166.3), 5),
        spike(f'small fang {side}', 'head', TOOTH, put(6, 29.6, 154.8), put(6.1, 31.2, 162), 4.6),
        solid(f'upper teeth {side}', 'head', TOOTH, [[put(x, f, h) for x, f in ((.1 + cut, 27), (4.1 - cut, 27), (4.1 - cut, 30.9 - cut), (.1 + cut, 31.5 - cut))] for h, cut in ((172.2, 0), (169.4, 0), (168.9, .35))]),
        solid(f'lower teeth {side}', 'head', TOOTH, [[put(x, f, h) for x, f in ((.1 + cut, 28.5), (4.1 - cut, 28.5), (4.1 - cut, 33 - cut), (.1 + cut, 33.6 - cut))] for h, cut in ((154.2, 0), (157.6, 0), (158.1, .35))]),
        rod(f'nostril {side}', 'head', DARK, [put(1.6, 32.7, 174.9), put(3.7, 31, 176.2)], UP, 1.2, 1.3),
    ]
    rim, lip = ([at(sign * x - .1, f, h) for x, f, h in line] for line in (  # tip, top, front corner, notch, lobe and back edge; then the inner line of the rim
        ((29.3, -8.6, 188.6), (23.8, 1.2, 187.2), (17.2, 10.6, 184.4), (16.8, 9, 179.8), (16.8, 7.8, 174.6), (17, 7.2, 170.8), (20.4, 1.2, 171.6), (23.7, -2.4, 175.8)),
        ((26.6, -5, 186), (22.4, 1.6, 184.6), (18.6, 7, 181.8), (17.2, 8.2, 179.8), (17.2, 6.8, 175.4), (18.2, 5, 174.6), (20.6, 1.8, 175), (23, -1, 178))))
    lift = (rim[2] - rim[0]).cross(rim[6] - rim[0]).normalized() * -sign
    lift *= 1 if lift.y < 0 else -1
    mid, low = sum(rim, Vector()) / 8, sum(lip, Vector()) / 8
    ear = solid(f'ear {side}', 'head', EAR, [[mid + (p - mid) * k + lift * n for p in rim] for k, n in ((.5, -4), (.96, -1.6), (1, .2), (.96, 1.2))]
                + [[p + lift * .9 for p in lip], [low + (p - low) * .55 - lift * 2 for p in lip]])
    paint(ear, f'ear {side}', EAR_IN, lambda f: min(f.vertices) >= 32)
    body.append(ear)
    for n, outline in enumerate((((25, 94), (14, 94), (14, 75.5), (18.5, 75), (24, 70), (28.2, 75.8), (29.2, 79)), ((30, 94), (26, 94), (28.6, 78), (35, 71.8), (40, 75.5))), 1):
        spots = [at(sign * x + .6, 0, h) for x, h in outline]
        for p in spots:
            hit = skirt.ray_cast(Vector((p.x, Y0 - 60, max(p.z, 79))), Vector((0, 1, 0)))
            p.y = hit[1].y
        body.append(solid(f'skirt panel {side} {n}', 'pelvis', LEATHER, [[p + Vector((0, 1.5, 0)) for p in spots], [p - Vector((0, 2.3 if n == 1 else 1.8, 0)) for p in spots]]))

belt = next(o for o in body if o.name == 'belt')
for side, sign in (('right', -1), ('left', 1)):
    spot = at(.65 + sign * 17.3, 0, 99.8)
    plug = spike('plug', 'pelvis', HOLE, spot - Vector((0, 20, 0)), spot - Vector((0, 40, 0)), 2, 8, 2)
    cut = belt.modifiers.new('hole', 'BOOLEAN')
    cut.operation, cut.solver, cut.object = 'DIFFERENCE', 'EXACT', plug
    with bpy.context.temp_override(object=belt, active_object=belt):
        bpy.ops.object.modifier_apply(modifier='hole')
    bpy.data.objects.remove(plug)
    belt.vertex_groups['pelvis'].add(range(len(belt.data.vertices)), 1, 'REPLACE')  # the cut adds corners without a bone
holes = [at(.65 + x, 0, 99.8) for x in (-17.3, 17.3)]
paint(belt, 'belt', LEATHER, lambda f: True)
for side, spot in zip(('right', 'left'), holes):
    paint(belt, f'belt hole {side}', HOLE, lambda f: f.center.y < Y0 and max((Vector((v.co.x - spot.x, v.co.z - spot.z)).length for v in (belt.data.vertices[i] for i in f.vertices))) < 1.9)

# --- pauldron: a pale rim runs over the top and down to a point in front and behind; a dark dome closes it
EDGE = [at(*p) for p in ((27, -9, 169.5), (24.3, 7, 164.5), (20, 18.5, 145), (41.9, 13.5, 128), (55, 7, 131), (64, -9, 132.5), (55, -22, 131), (41.9, -25, 128), (20, -26, 145), (24.3, -19, 164.5))]
CORE, TOP = at(40, -9, 142), at(57, -9, 158.5)


def dome(p, share, rise=1.):
    """A point between the rim and the top of the dome, kept round."""
    a, b = p - CORE, TOP - CORE
    return CORE + a.lerp(b, share).normalized() * (a.length + (b.length - a.length) * share) * rise


rim = []
for i, p in enumerate(EDGE):
    out = ((p - CORE).normalized() + Vector((0, .16 * (p - CORE).y, 0))).normalized()  # the rim faces forward and back as well as out
    inward = (EDGE[(i + 1) % 10] - EDGE[i - 1]).cross(out).normalized()
    inward *= 1 if inward.dot(TOP - p) > 0 else -1
    rim.append([p - out * 2.5, p + out * .6, p + out * 1.8 + inward * 1, p + out * 1.8 + inward * 6, p + out * .8 + inward * 6.8, p - out * 2.5 + inward * 6.8])
body += [
    solid('pauldron rim', 'clavicle_l', STEEL, rim, closed=True),
    solid('pauldron', 'clavicle_l', IRON, [[CORE + (p - CORE) * .86 for p in EDGE], [dome(p, .06, .93) for p in EDGE], [dome(p, .45, 1.02) for p in EDGE], [dome(p, .82) for p in EDGE]]),
    spike('pauldron spike top', 'clavicle_l', STEEL, at(45.5, -9, 158), at(50, -9, 174.7), 21, 5),
    spike('pauldron spike side', 'clavicle_l', STEEL, at(56, -9, 145), at(69, -9, 151), 20, 5),
]
shell = body[-3]
for name, out in (('front', 1), ('back', -1)):
    big, small = (shell.ray_cast(at(x, out * 60, h), Vector((0, out, 0)))[1] - Vector((0, out * .8, 0)) for x, h in ((46.2, 148.8), (31.5, 147)))
    body += [spike(f'pauldron spike {name}', 'clavicle_l', STEEL, big + Vector((0, out if out > 0 else 0, 0)), big - Vector((0, out * (7.5 if out > 0 else 4.5), -.6)), 14.5, 6),
             spike(f'pauldron stud {name}', 'clavicle_l', STEEL, small + Vector((0, out, 0)), small - Vector((0, out * 2, 0)), 4.8, 5, 1.5)]



def follow(piece, main, other, share):
    """Let part of a piece follow a second bone; share says how much at each corner."""
    groups = [piece.vertex_groups.get(n) or piece.vertex_groups.new(name=n) for n in (main, other)]
    for v in piece.data.vertices:
        part = min(1, max(0, share(v.co)))
        if part:
            groups[0].add([v.index], 1 - part, 'REPLACE')
            groups[1].add([v.index], part, 'REPLACE')


# neighbors share one blend, so they bend together and stay in the same order
named = {o.name: o for o in body}
for side, sign in (('right', -1), ('left', 1)):
    def leg(p):
        return float(np.interp(p.z, (54, 62, 74, 84, 95), (1, .9, .6, .3, 0)))
    follow(named[f'thigh {side}'], 'pelvis', f'thigh_{side[0]}', leg)
    for piece in (o for n, o in named.items() if n.startswith('skirt')):
        follow(piece, 'pelvis', f'thigh_{side[0]}', lambda p: leg(p) * ((p.x - X0) * sign - 4) / 14)
for n, piece in named.items():
    if n.startswith('pauldron'):
        follow(piece, 'clavicle_l', 'upperarm_l', lambda p: .4)
        drawn_as = carry['clavicle_l'].inverted()  # keeps the approved place in the drawn pose
        piece.data.transform((drawn_as * .6 + carry['upperarm_l'].inverted() * .4).inverted() @ drawn_as)
    if 'strap' in n:
        follow(piece, 'spine_02', 'clavicle_l', lambda p: (p.x - X0 - 4) / 22)

rig.data.pose_position = 'POSE'
join(body, 'SK_Battle_Orc_LOD0')
target = Path(sys.argv[sys.argv.index('--') + 1]).resolve() if '--' in sys.argv else HERE / 'Battle_Orc.blend'
assert target != (HERE.parent / 'Battle_Orc.blend') and target.name != 'Original.blend', 'the master in the game and the original stay as they are'
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(target), copy=True)
print('BUILT', target, {k: [round(v.x - X0, 1), round(Y0 - v.y, 1), round(v.z, 1)] for k, v in joint.items()}, 'left fist', [round(M.x, 1), round(Y0 - M.y, 1), round(M.z, 1)])
