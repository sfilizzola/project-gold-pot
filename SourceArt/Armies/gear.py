"""Blender: build a unit's loose gear into its _Meshy.blend, traced from the front drawing.

Blender -b <unit>_Meshy.blend --factory-startup --python-exit-code 1 -P SourceArt/Armies/gear.py -- <unit folder name>

All numbers are pixels in docs/images/units/meshy/<army>/<unit>/front.png (y down).
shortcut: traced by eye from one unit per design; re-measure if a variant's gear differs.
"""
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

# unit: army, (body left, right, top, bottom) in the drawing, and the most triangles its role allows.
UNITS = {
    "crypt-guard-01": ("undead", (57, 567, 155, 869), 10000),
    "dread-rider-01": ("undead", (202, 665, 122, 900), 28000),
    "necromancer": ("undead", (48, 747, 93, 930), 24000),
    "skeleton-archer-02": ("undead", (49, 679, 78, 944), 10000),
    "warrior-02": ("dwarves", (48, 761, 135, 889), 10000),
    "berserker-03": ("dwarves", (50, 774, 85, 938), 10000),
    "gate-warden-04": ("dwarves", (62, 524, 245, 778), 14000),
}
unit = sys.argv[sys.argv.index("--") + 1]
army, (left, right, top, bottom), budget = UNITS[unit]

body = [o for o in bpy.data.objects if o.type == "MESH"]
corners = [o.matrix_world @ Vector(c) for o in body for c in o.bound_box]
low, high = Vector(map(min, zip(*corners))), Vector(map(max, zip(*corners)))
S = (high.z - low.z) / (bottom - top)  # metres per drawing pixel

root = Path(__file__).resolve().parents[2]
drawing = bpy.data.images.load(str(root / f"docs/images/units/meshy/{army}/{unit}/front.png"))
width, height = drawing.size
pixels = list(drawing.pixels)


def point(x, y, depth=0.0):
    """Drawing pixel to world; depth is pixels toward the back (+Y)."""
    return Vector(((low.x + high.x) / 2 + (x - (left + right) / 2) * S,
                   (low.y + high.y) / 2 + depth * S,
                   low.z + (bottom - y) * S))


def material(name, x, y):
    """Flat material with the drawing's colour around (x, y)."""
    old = bpy.data.materials.get(name)
    if old:
        return old
    samples = [pixels[((height - 1 - j) * width + i) * 4:][:3]
               for i in range(x - 2, x + 3) for j in range(y - 2, y + 3)]
    srgb = [sorted(c)[len(samples) // 2] for c in zip(*samples)]
    linear = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in srgb]
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*linear, 1)
    result.use_nodes = True
    shader = result.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*linear, 1)
    shader.inputs["Roughness"].default_value = 0.8
    return result


def loft(rings, mat):
    """Closed solid through equal-length rings of world points."""
    bm = bmesh.new()
    loops = [[bm.verts.new(p) for p in ring] for ring in rings]
    n = len(loops[0])
    for a, b in zip(loops, loops[1:]):
        for i in range(n):
            bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    bm.faces.new(loops[0])
    bm.faces.new(loops[-1])
    return bm, mat


def sweep(path, mat, sides=6, depth=None):
    """Tube along [(x, y, half width)]; depth is a fixed half depth, else the width."""
    rings = []
    for i, (x, y, half) in enumerate(path):
        a, b = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
        along = Vector((b[0] - a[0], b[1] - a[1])).normalized()
        across = Vector((-along.y, along.x))
        deep = half if depth is None else min(depth, max(half, 1) * 2)
        ring = []
        for k in range(sides):
            turn = Vector((1, 0))
            turn.rotate(__import__("mathutils").Matrix.Rotation(6.283185 * k / sides, 2))
            ring.append(point(x + across.x * half * turn.x, y + across.y * half * turn.x, deep * turn.y))
        rings.append(ring)
    return loft(rings, mat)


def slab(outline, mat, front, back):
    """Flat prism: a pixel polygon from depth `front` to `back`."""
    return loft([[point(x, y, d) for x, y in outline] for d in (front, back)], mat)


def join(name, parts, grip):
    """One object from the parts, origin at the grip."""
    mesh = bpy.data.meshes.new(name)
    merged = bmesh.new()
    origin = point(*grip)
    for bm, mat in parts:
        if mat.name not in mesh.materials:
            mesh.materials.append(mat)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for face in bm.faces:
            face.material_index = mesh.materials.find(mat.name)
        piece = bpy.data.meshes.new("piece")
        bm.to_mesh(piece)
        bm.free()
        merged.from_mesh(piece)
        bpy.data.meshes.remove(piece)
    bmesh.ops.translate(merged, vec=-origin, verts=merged.verts)
    assert all(e.is_manifold for e in merged.edges), f"{name} is not closed"
    merged.to_mesh(mesh)
    merged.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = origin
    bpy.context.scene.collection.objects.link(obj)


def spear_and_shield():
    wood, bone = material("Gear_Wood", 651, 550), material("Gear_Bone", 651, 315)
    steel, teal = material("Gear_Steel", 645, 235), material("Gear_Teal", 815, 400)
    at = lambda rows: [(651, y, w) for y, w in rows]
    join("Spear", [
        sweep(at([(143, 1), (253, 37), (272, 22), (292, 12)]), steel, 4),
        sweep(at([(290, 15), (316, 28), (334, 15), (337, 14), (352, 22), (368, 14)]), bone, 8),
        sweep(at([(366, 14), (768, 14)]), wood, 8),
        sweep(at([(766, 15), (786, 27), (805, 16)]), bone, 8),
        sweep(at([(803, 15), (870, 15), (879, 10)]), wood, 8),
    ], (651, 600))

    outline = [(802, 353), (900, 353), (964, 465), (887, 808), (818, 808), (735, 465)]
    centre = Vector((851, 540))
    inner = [tuple(centre + (Vector(p) - centre) * 0.9) for p in outline]
    parts = [slab(inner, teal, -4, 12)]
    # the rim, one bevelled bar per side
    for a, b in zip(outline, outline[1:] + outline[:1]):
        c, d = (tuple(centre + (Vector(p) - centre) * 0.84) for p in (a, b))
        parts.append(slab([a, b, d, c], bone, -12, 14))
    spine = [(397, 1), (418, 16), (440, 13), (452, 10), (466, 16), (486, 11), (508, 17),
             (528, 10), (545, 11), (562, 16), (585, 9), (612, 11), (642, 1)]
    parts.append(sweep([(851, y, w) for y, w in spine], bone, 4, depth=22))
    for end, mid, y0, y1 in ((768, 798, 495, 462), (780, 806, 548, 515), (791, 814, 598, 567)):
        for side in (1, -1):
            x = lambda v: 851 - side * (851 - v)
            path = [(x(end), y0, 9), (x(mid), y1 + 8, 10), (x(842), y1, 11)]
            parts.append(sweep(path, bone, 4, depth=14))
    # ribs sit proud of the panel
    for bm, _ in parts[7:]:
        bmesh.ops.translate(bm, vec=(0, -8 * S, 0), verts=bm.verts)
    join("Shield", parts, (851, 540))


def sword():
    bone, leather = material("Gear_Bone", 778, 358), material("Gear_Leather", 778, 405)
    steel = material("Gear_Steel", 778, 560)
    at = lambda rows: [(778, y, w) for y, w in rows]
    blade = [(780, 490, 19), (781, 560, 18), (779, 640, 18), (772, 700, 17),
             (761, 750, 15), (743, 795, 11), (716, 835, 0.5)]
    join("Sword", [
        sweep(at([(342, 10), (352, 22), (366, 24), (377, 15)]), bone, 8),
        sweep(at([(376, 18), (389, 14), (405, 15), (421, 18), (440, 14), (469, 17)]), leather, 8),
        slab([(740, 469), (816, 469), (823, 476), (823, 486), (816, 493),
              (740, 493), (734, 486), (734, 476)], steel, -20, 20),
        sweep(blade, steel, 4, depth=9),
    ], (778, 420))


def staff():
    wood, bone = material("Gear_Wood", 905, 600), material("Gear_Bone", 815, 190)
    crystal = material("Gear_Crystal", 892, 180)
    horns = [(840, 146, 1), (819, 163, 8), (807, 187, 12), (820, 216, 14), (853, 238, 15),
             (891, 260, 17), (929, 238, 15), (958, 218, 14), (969, 188, 12), (956, 164, 8), (939, 146, 1)]
    shaft = [(893, 262, 17), (868, 306, 16), (866, 322, 16), (905, 380, 15), (912, 440, 14),
             (888, 500, 15), (915, 550, 14), (893, 605, 15), (920, 655, 14), (896, 705, 14),
             (914, 746, 13), (905, 790, 12), (903, 850, 12), (908, 928, 11)]
    join("Staff", [
        sweep([(891, 101, 1), (891, 174, 39), (891, 190, 37), (891, 240, 1)], crystal, 6, depth=22),
        sweep(horns, bone, 6),
        sweep(shaft, wood, 6),
    ], (905, 560))


def bow_and_arrow():
    wood, grip = material("Gear_BowWood", 830, 430), material("Gear_Leather", 810, 505)
    string, shaft = material("Gear_String", 741, 500), material("Gear_Wood", 943, 600)
    steel, feather = material("Gear_Steel", 938, 830), material("Gear_Feather", 920, 375)
    upper = [(793, 195, 6), (777, 201, 9), (756, 225, 12), (748, 255, 13), (760, 285, 13),
             (790, 330, 15), (820, 390, 18), (829, 430, 21), (820, 460, 19), (810, 482, 18)]
    lower = [(810, 596, 18), (820, 620, 19), (834, 646, 21), (823, 690, 18), (793, 760, 15),
             (765, 815, 13), (750, 846, 13), (755, 875, 12), (774, 899, 9), (797, 910, 6)]
    join("Bow", [
        sweep(upper, wood, 6, depth=18),
        sweep(lower, wood, 6, depth=18),
        sweep([(810, y, w) for y, w in ((480, 19), (492, 22), (512, 19), (532, 22), (548, 19),
                                         (568, 22), (586, 19), (598, 21))], grip, 8),
        sweep([(766, 214, 3), (741, 268, 3), (741, 835, 3), (760, 888, 3)], string, 4),
    ], (810, 540))
    parts = [
        sweep([(943, 335, 2), (943, 348, 7), (943, 814, 7)], shaft, 6),
        sweep([(943, 811, 20), (943, 824, 18), (943, 869, 0.5)], steel, 4),
    ]
    vane = [(910, 343), (938, 364), (938, 426), (924, 418), (911, 380)]
    parts.append(slab(vane, feather, -3, 3))
    parts.append(slab([(1886 - x, y) for x, y in vane], feather, -3, 3))
    # third vane, edge-on in the front view
    parts.append(loft([[point(x, y, d) for y, d in ((346, -8), (364, -27), (424, -7), (424, -5), (364, -5))]
                       for x in (941, 945)], feather))
    join("Arrow", parts, (943, 570))


def dwarf(ox, oy):
    """Points read off a 2x crop of the front drawing whose corner is at (ox, oy)."""
    return lambda x, y, w=None: (ox + x / 2, oy + y / 2) if w is None else (ox + x / 2, oy + y / 2, w / 4)  # w is a full width


def edge(pairs, mat, half):
    """Bevelled cutting edge: [(inner point, outer point)] along the blade."""
    return loft([[point(*i, -half), point(*o, -2), point(*o, 2), point(*i, half)] for i, o in pairs], mat)


def warrior_axe():
    at = dwarf(801, 338)
    wood = material("Gear_Wood", 855, 640)
    iron, steel = material("Gear_Iron", 840, 450), material("Gear_Steel", 958, 450)
    head = [(20, 188), (40, 178), (125, 158), (170, 110), (204, 52), (245, 100), (268, 150), (277, 215),
            (270, 270), (245, 320), (208, 362), (185, 330), (150, 295), (40, 292), (20, 280)]
    bevel = [((204, 52), (213, 17)), ((245, 100), (282, 62)), ((268, 150), (325, 120)),
             ((277, 215), (348, 215)), ((270, 270), (338, 305)), ((245, 320), (292, 382)),
             ((208, 362), (226, 436))]
    join("Axe", [
        slab([at(*p) for p in head], iron, -14, 14),
        edge([(at(*i), at(*o)) for i, o in bevel], steel, 14),
        sweep([at(113, y, w) for y, w in ((270, 86), (950, 86), (975, 60))], wood, 8),
    ], at(113, 800))


def hatchet():
    at = dwarf(820, 453)
    wrap, gold = material("Gear_Leather", 864, 680), material("Gear_Gold", 863, 613)
    iron, steel = material("Gear_Iron", 860, 545), material("Gear_Steel", 960, 545)
    head = [(20, 152), (48, 125), (118, 125), (160, 108), (188, 55), (208, 55), (245, 110), (260, 185),
            (245, 260), (215, 310), (180, 285), (120, 262), (48, 262), (20, 232)]
    bevel = [((188, 55), (230, 17)), ((227, 82), (268, 62)), ((250, 125), (295, 120)),
             ((260, 185), (305, 188)), ((248, 250), (292, 262)), ((215, 310), (248, 340))]
    grip = [(262, 76), (286, 76)]
    for y in range(350, 670, 60):
        grip += [(y, 70), (y + 8, 80), (y + 52, 80)]
    join("Hatchet", [
        slab([at(*p) for p in head], iron, -14, 14),
        edge([(at(*i), at(*o)) for i, o in bevel], steel, 14),
        sweep([at(88, y, w) for y, w in grip + [(672, 80)]], wrap, 8),
        sweep([at(88, y, w) for y, w in ((286, 88), (292, 96), (346, 96), (352, 88))], gold, 8),
        sweep([at(88, y, w) for y, w in ((668, 90), (684, 106), (718, 106), (746, 56))], iron, 8),
    ], at(88, 540))


def axe_and_shield():
    at = dwarf(551, 250)
    wood, gold = material("Gear_Wood", 661, 530), material("Gear_Gold", 811, 570)
    iron, steel = material("Gear_Iron", 615, 325), material("Gear_Steel", 566, 325)
    blue, gem = material("Gear_Blue", 840, 500), material("Gear_Gem", 657, 330)
    leather = material("Gear_Leather", 650, 700)
    parts = []
    for side in (1, -1):  # two mirrored blades around the haft at x = 219
        m = lambda x, y: at(219 + side * (x - 219), y)
        cheek = [(190, 112), (150, 108), (120, 80), (92, 55), (66, 100), (55, 150), (62, 200),
                 (100, 262), (120, 225), (150, 195), (190, 185)]
        bevel = [((92, 55), (130, 18)), ((75, 80), (60, 45)), ((62, 110), (25, 100)),
                 ((55, 150), (17, 160)), ((62, 200), (30, 230)), ((80, 235), (68, 275)),
                 ((100, 262), (121, 299))]
        parts.append(slab([m(*p) for p in cheek], iron, -10, 10))
        parts.append(edge([(m(*i), m(*o)) for i, o in bevel], steel, 10))
    parts += [
        sweep([at(220, y, w) for y, w in ((215, 62), (1035, 62), (1046, 48))], wood, 8),
        sweep([at(219, y, w) for y, w in ((98, 82), (218, 82))], gold, 4, depth=18),
        sweep([at(219, y, w) for y, w in ((48, 2), (96, 62))], gold, 4),
        sweep([at(220, y, w) for y, w in ((916, 70), (928, 86), (968, 86), (978, 70))], gold, 8),
        slab([at(*p) for p in ((160, 155), (219, 98), (277, 155), (219, 212))], gold, -24, 24),
        slab([at(*p) for p in ((185, 155), (219, 122), (253, 155), (219, 190))], gem, -28, 28),
    ]
    join("Axe", parts, at(220, 750))

    outline = [(560, 347), (753, 347), (818, 418), (818, 875), (753, 950), (560, 950), (492, 875), (492, 418)]
    centre = Vector((655, 648))
    inner = [tuple(centre + (Vector(p) - centre) * Vector((0.7, 0.8))) for p in outline]
    face = [at(*(centre + (Vector(p) - centre) * 0.93)) for p in outline]
    parts = [slab(face, blue, -6, 0), slab(face, leather, 0, 8)]
    for i in range(8):
        j = (i + 1) % 8
        parts.append(slab([at(*p) for p in (outline[i], outline[j], inner[j], inner[i])], gold, -14, 14))
    for x, y in ((546, 428), (765, 428), (546, 866), (765, 866)):  # corner studs
        square = lambda r, d: [point(*at(*p), d) for p in ((x - r, y), (x, y - r), (x + r, y), (x, y + r))]
        parts.append(loft([square(34, -12), square(2, -30)], gold))
    rune = [(655, 481), (726, 564), (672, 625), (727, 685), (655, 778), (583, 685), (638, 625), (583, 564)]
    for a, b in ((0, 1), (1, 2), (2, 6), (6, 7), (7, 0), (2, 3), (3, 4), (4, 5), (5, 6)):
        parts.append(sweep([at(*rune[a], 30), at(*rune[b], 30)], gold, 4, depth=8))
        bmesh.ops.translate(parts[-1][0], vec=(0, -10 * S, 0), verts=parts[-1][0].verts)
    for y in (500, 745):  # hand straps on the back
        parts.append(slab([at(*p) for p in ((545, y), (765, y), (765, y + 40), (545, y + 40))], gold, 8, 22))
    join("Shield", parts, at(655, 648))


assert not any(bpy.data.objects.get(n) for n in ("Spear", "Shield", "Sword", "Staff", "Bow", "Arrow", "Axe", "Hatchet")), \
    "gear is already built"
{"crypt-guard-01": spear_and_shield, "dread-rider-01": sword,
 "necromancer": staff, "skeleton-archer-02": bow_and_arrow, "warrior-02": warrior_axe,
 "berserker-03": hatchet, "gate-warden-04": axe_and_shield}[unit]()

bpy.data.images.remove(drawing)
triangles = 0
for obj in bpy.context.scene.objects:
    if obj.type == "MESH":
        obj.data.calc_loop_triangles()
        triangles += len(obj.data.loop_triangles)
assert triangles <= budget, f"{triangles} triangles is over {budget}"
bpy.ops.wm.save_mainfile()
print("TOTAL", unit, triangles)
