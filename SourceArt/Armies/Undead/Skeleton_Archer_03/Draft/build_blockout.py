"""Stage 2a rough shape. Every number is a pixel read off ref/turn_front.png and ref/turn_side.png.
Run from the repo root: Blender --background --python <this file>"""
import bpy, math, os
import numpy as np
from mathutils import Vector

K = 175 / 734                  # cm per drawing pixel: skull top row 20, soles row 754
GROUND, FRONT_AXIS, SIDE_AXIS = 754, 176.5, 150
EDGE, SNAP = .4, 6
HERE = os.path.dirname(os.path.abspath(__file__))


def P(fx, sx, y):
    return Vector(((fx - FRONT_AXIS) * K, -(sx - SIDE_AXIS) * K, (GROUND - y) * K))


def drawn(view):
    """Filled pixels of a reference view, without the pale contact shadow under the soles."""
    img = bpy.data.images.load(os.path.join(HERE, "..", "ref", f"turn_{view}.png"))
    w, h = img.size
    a = np.array(img.pixels[:], np.float32).reshape(h, w, 4)[::-1, :, :3] * 255
    bpy.data.images.remove(img)
    d = np.abs(a - 255).sum(2)
    m = d > 40
    m[728:] = (((a.max(2) - a.min(2)) > 18) & (d > 60))[728:] | (d > 220)[728:]
    return m


def edge(row, u, left):
    """Nearest drawn outline within SNAP px of column u, or u itself if there is none."""
    found = [i for i in range(max(1, int(u) - SNAP), min(len(row), int(u) + SNAP + 1))
             if row[i] != row[i-1] and bool(row[i]) == left]
    return min(found, key=lambda i: abs(i - u)) if found else u


def snap(rings):
    """Fit each cross-section's width (front drawing) and depth (side drawing) to the drawn outline."""
    dense = [rings[0]]
    for a, b in zip(rings, rings[1:]):
        steps = max(1, round(max((q - p).length for p, q in zip(a, b)) / (6 * K)))
        dense += [[p.lerp(q, i / steps) for p, q in zip(a, b)] for i in range(1, steps + 1)]
    for axis, sign, origin, mask in ((0, 1, FRONT_AXIS, MASKS[0]), (1, -1, SIDE_AXIS, MASKS[1])):
        spans, moves = [], []
        for ring in dense:
            row = min(763, max(0, int(GROUND - sum(v.z for v in ring) / len(ring) / K)))
            us = [origin + sign * v[axis] / K for v in ring]
            lo, hi = min(us), max(us)
            spans.append((us, lo, hi))
            moves.append((edge(mask[row], lo, True) - lo, edge(mask[row], hi, False) - hi))
        # median over neighbouring sections, so one noisy row does not ridge the surface
        smooth = [np.median(moves[max(0, i-3):i+4], axis=0) for i in range(len(moves))]
        for ring, (us, lo, hi), (dl, dh) in zip(dense, spans, smooth):
            if hi - lo > .5 and hi + dh - lo - dl > 1:
                for v, u in zip(ring, us):
                    v[axis] = sign * (lo + dl + (u - lo) * (hi + dh - lo - dl) / (hi - lo) - origin) * K
    return dense


def mesh(name, rings):
    rings = snap(rings)
    n = len(rings[0])
    verts = [v for r in rings for v in r]
    faces = [(i*n+j, i*n+(j+1) % n, (i+1)*n+(j+1) % n, (i+1)*n+j) for i in range(len(rings)-1) for j in range(n)]
    faces += [tuple(range(n))[::-1], tuple(range((len(rings)-1)*n, len(rings)*n))]
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.validate()
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.data.collections["LOW"].objects.link(ob)
    return ob


def loft(name, rows):
    """rows of (y, front x0, front x1, side x0, side x1): an octagon per row, exact in both views."""
    rings = []
    for y, a, b, c, d in rows:
        x0, x1 = P(a-EDGE, 0, y).x, P(b+EDGE, 0, y).x
        y0, y1 = P(0, d+EDGE, y).y, P(0, c-EDGE, y).y
        z = (GROUND - y) * K
        cx, cy = (x1-x0) * .25, (y1-y0) * .25
        rings.append([Vector(p + (z,)) for p in ((x0+cx, y0), (x1-cx, y0), (x1, y0+cy), (x1, y1-cy),
                                                 (x1-cx, y1), (x0+cx, y1), (x0, y1-cy), (x0, y0+cy))])
    return mesh(name, rings)


def tube(name, pts, sides=8):
    """pts of (front x, side x, y, radius px): round section along a 3D path."""
    c = [P(a, b, y) for a, b, y, r in pts]
    rings = []
    for i, (p, q) in enumerate(zip(c, pts)):
        t = (c[min(i+1, len(c)-1)] - c[max(i-1, 0)]).normalized()
        u = t.orthogonal().normalized() if abs(t.y) > .9 else (Vector((0, 1, 0)).cross(t)).normalized()
        v = t.cross(u)
        rings.append([p + (u * math.cos(k) + v * math.sin(k)) * (q[3] + EDGE) * K
                      for k in (2*math.pi*j/sides for j in range(sides))])
    return mesh(name, rings)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.collection.children.link(bpy.data.collections.new("LOW"))
MASKS = drawn("front"), drawn("side")
units = bpy.context.scene.unit_settings
units.system, units.scale_length = "METRIC", 0.01

loft("Skull", [(20,165,183,143,170),(30,143,205,119,192),(45,133,216,106,205),(60,130,219,101,210),
    (75,130,219,101,213),(90,131,219,105,213),(100,133,217,113,211),(106,139,209,150,211)])
loft("Jaw", [(100,142,209,156,205),(115,143,208,157,212),(126,147,204,163,209),(137,160,193,182,207),(141,166,186,192,204)])
tube("Neck", [(175,148,95,15),(176,145,160,15)])
loft("Scarf", [(124,142,205,104,135),(134,125,222,102,168),(148,118,231,100,195),(160,102,247,99,212),
    (172,103,244,100,208),(185,117,231,100,212),(200,138,214,101,218),(205,154,200,165,218),(215,174,186,198,213)])
loft("Ribcage", [(190,130,222,118,188),(205,115,234,112,205),(220,107,240,114,217),(240,108,240,118,219),
    (255,113,233,125,210),(262,118,228,130,200)])
loft("Rib_R", [(258,118,165,140,190),(270,118,155,140,185),(282,123,145,145,175),(302,128,142,150,170)])
loft("Rib_L", [(258,190,233,140,190),(272,200,232,140,185),(284,208,228,145,175)])
tube("Spine", [(179,165,250,16),(179,182,285,18),(179,179,345,18)])
loft("Pelvis_R", [(308,128,142,150,180),(320,121,150,148,205),(335,125,160,148,215),(345,130,180,150,218),(360,138,181,150,218),(375,150,182,162,204)])
loft("Pelvis_L", [(308,218,232,150,180),(320,209,238,148,205),(335,198,237,148,215),(345,178,235,150,218),(360,177,230,150,218),(375,176,215,162,204)])
loft("Cloth", [(280,135,222,115,160),(340,138,218,103,150),(380,143,213,100,140),(422,143,213,97,132),
    (428,163,207,99,130),(450,170,198,108,127),(470,177,193,110,122),(489,185,187,114,116)])
loft("Cloth_tip_R", [(420,143,165,100,130),(438,146,158,98,125),(452,150,153,110,115)])
loft("Cloth_tip_L", [(415,198,214,110,130),(440,208,212,115,120)])

tube("Shoulders", [(100,143,190,10),(176,140,185,10),(250,152,190,10)])
tube("UpperArm_R", [(100,145,178,9),(99,143,194,19),(94,140,218,13),(70,124,270,14),(66,124,284,23),(58,127,306,19)])
tube("Bracer_R", [(61,128,303,19),(55,129,314,27),(46,132,345,26),(35,140,385,24),(29,142,398,22),(30,142,410,14)])
loft("Hand_R", [(394,13,50,122,160),(410,12,58,122,162),(420,13,72,123,182),(440,12,74,122,180),(455,20,70,135,178),(470,36,62,145,170)])
tube("UpperArm_L", [(247,152,178,9),(251,158,196,18),(258,182,230,13),(275,212,274,14),(282,228,292,21),(292,238,300,18)])
tube("Bracer_L", [(287,245,300,20),(293,253,299,26),(315,295,297,22),(345,338,296,20)])
loft("Hand_L", [(259,325,355,328,362),(270,323,385,322,380),(285,325,388,322,384),(300,330,385,322,381),(315,338,380,335,379),(321,345,370,345,373)])

for side, thigh, knee, shin, ankle, sh, sm, sk, sk2, sa in (
        ("R", ((123,362,20),(124,395,16),(121,440,16),(119,475,20),(118,500,29),(118,515,23),(117,522,18)), 113, 1, 100, 170,166,162,150,144),
        ("L", ((231,362,23),(228,395,16),(232,440,16),(235,475,20),(237,500,29),(237,515,23),(238,522,18)), 241, -1, 251, 184,182,176,163,147)):
    side_x = (sh, sh, sm, sk, sk, sk, sk)
    tube(f"Thigh_{side}", [(fx, sx, y, r) for (fx, y, r), sx in zip(thigh, side_x)])
    m = (knee + ankle) / 2
    tube(f"Shin_{side}", [(knee,sk2,522,20),(knee,sk2,532,28),(knee-shin,sk2,547,29),(m+shin,(sk2+sa)/2,578,19),
        (m-2*shin,sa,620,18),(m-4*shin,sa,650,20),(ankle,sa,676,29),(ankle,sa,688,25),(ankle,sa,697,19)])
loft("Foot_R", [(692,82,118,122,170),(702,75,125,115,185),(712,68,127,112,202),(722,58,129,108,225),(732,45,131,105,240),(742,41,130,108,251),(752,42,126,116,250)])
loft("Foot_L", [(692,232,268,122,170),(702,228,278,115,185),(712,224,287,112,202),(722,221,300,108,225),(732,220,310,105,240),(742,221,314,108,251),(752,229,311,116,250)])

loft("Bow", [(12,318,330,325,337),(20,308,332,315,340),(30,298,322,305,326),(45,290,312,298,318),(60,289,313,297,320),
    (75,292,321,300,326),(100,308,335,314,341),(120,320,346,327,354),(140,331,362,337,367),(160,338,371,345,374),
    (195,341,380,346,381),(222,332,367,337,369),(240,338,369,340,369),(340,338,369,340,369),(355,336,371,336,370),
    (375,343,387,346,384),(400,344,382,343,381),(420,340,377,340,377),(440,332,368,332,368),(470,318,347,319,348),
    (500,302,328,303,330),(520,294,319,297,320),(545,294,320,298,323),(560,300,340,305,343)])
loft("BowTip", [(560,300,340,305,343),(570,308,340,315,338),(576,312,336,324,336),(583,320,330,327,335)])
tube("BowString", [(292,299,62,2.4),(293,292,180,2.4),(294,286,280,2.4),(295.5,290,400,2.4),(298,299,518,2.4)], 4)
loft("Quiver", [(130,94,119,78,94),(145,50,121,45,98),(160,40,116,32,102),(190,58,108,40,112),(230,72,108,52,122),
    (280,89,118,68,130),(320,102,130,82,138),(355,115,142,97,142),(375,127,143,110,136)])
for i, (tf, ts, ty, bf, bs) in enumerate(((20,18,72,57,52),(45,33,60,68,62),(73,47,56,80,72),(93,60,58,90,80))):
    at = lambda t: (tf+(bf-tf)*t, ts+(bs-ts)*t, ty+(145-ty)*t)
    tube(f"QuiverShaft_{i}", [at(0)+(2,), at(1)+(3.5,)], 6)
tube("Fletch_0", [(16,18,82,5),(24,22,97,15),(38,34,116,14),(47,42,130,4)], 4)
tube("Fletch_1", [(40,34,64,5),(47,42,88,13),(62,54,112,8)], 4)
tube("Fletch_2", [(64,50,60,5),(71,56,84,13),(78,64,108,6)], 4)
tube("Fletch_3", [(93,66,60,5),(92,70,84,12),(88,72,112,5)], 4)
tube("Strap", [(222,198,188,8),(207,212,228,9),(165,190,248,8),(128,150,278,8)], 4)
tube("Arrow", [(57,172,365,4),(48,165,470,6),(48,164,592,6)], 6)
tube("ArrowHead", [(48,164,587,8),(48,164,594,16),(48,164,632,.5)], 4)
tube("ArrowFletch", [(70,170,366,4),(69,170,388,14),(57,167,420,4)], 4)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Skeleton_Archer_03.blend"), compress=True)
print("PARTS", len(bpy.data.objects), "TRIS", sum(len(p.vertices)-2 for o in bpy.data.objects for p in o.data.polygons))
