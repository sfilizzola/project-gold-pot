"""Stage 2b finished model on the approved rough shape. Every number is a pixel read off ref/turn_front.png and ref/turn_side.png.
Run from the repo root: Blender --background --python <this file>"""
import bmesh, bpy, math, os
import numpy as np
from mathutils import Vector

K = 175 / 734                  # cm per drawing pixel: skull top row 20, soles row 754
GROUND, FRONT_AXIS, SIDE_AXIS = 754, 176.5, 150
EDGE, SNAP = .4, 6
SPACING = 10                  # drawing pixels between cross-sections; keeps the triangle budget
HERE = os.path.dirname(os.path.abspath(__file__))


def P(fx, sx, y):
    return Vector(((fx - FRONT_AXIS) * K, -(sx - SIDE_AXIS) * K, (GROUND - y) * K))


COLORS = {  # sRGB pigment, metallic
    "bone": ((228, 204, 170), 0), "shade": ((92, 66, 46), 0), "dark": ((58, 34, 22), 0),
    "teal": ((55, 86, 92), 0), "teal2": ((42, 66, 72), 0), "leather": ((122, 74, 46), 0),
    "leather2": ((92, 54, 34), 0), "wood": ((88, 68, 56), 0), "metal": ((158, 156, 154), 1),
    "eye": ((92, 214, 158), 0), "glint": ((186, 250, 214), 0), "fletch": ((226, 213, 184), 0),
}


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
        steps = max(1, round(max((q - p).length for p, q in zip(a, b)) / (SPACING * K)))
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
        smooth = [np.median(moves[max(0, i-1):i+2], axis=0) for i in range(len(moves))]
        for ring, (us, lo, hi), (dl, dh) in zip(dense, spans, smooth):
            if hi - lo > .5 and hi + dh - lo - dl > 1:
                for v, u in zip(ring, us):
                    v[axis] = sign * (lo + dl + (u - lo) * (hi + dh - lo - dl) / (hi - lo) - origin) * K
    return dense


def make(name, verts, faces, color):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.validate()
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    rgb, metal = COLORS[color]
    layer = me.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
    for d in layer.data:
        d.color_srgb = (rgb[0] / 255, rgb[1] / 255, rgb[2] / 255, metal)
    me.materials.append(MATERIAL)
    ob = bpy.data.objects.new(name, me)
    bpy.data.collections["LOD0"].objects.link(ob)
    return ob


def mesh(name, rings, color, fit=True):
    if fit:
        rings = snap(rings)
    n = len(rings[0])
    verts = [v for r in rings for v in r]
    faces = [(i*n+j, i*n+(j+1) % n, (i+1)*n+(j+1) % n, (i+1)*n+j) for i in range(len(rings)-1) for j in range(n)]
    faces += [tuple(range(n))[::-1], tuple(range((len(rings)-1)*n, len(rings)*n))]
    return make(name, verts, faces, color)


def loft(name, rows, color="bone", fit=True):
    """rows of (y, front x0, front x1, side x0, side x1): an octagon per row, exact in both views."""
    rings = []
    for y, a, b, c, d in rows:
        x0, x1 = P(a-EDGE, 0, y).x, P(b+EDGE, 0, y).x
        y0, y1 = P(0, d+EDGE, y).y, P(0, c-EDGE, y).y
        z = (GROUND - y) * K
        cx, cy = (x1-x0) * .25, (y1-y0) * .25
        rings.append([Vector(p + (z,)) for p in ((x0+cx, y0), (x1-cx, y0), (x1, y0+cy), (x1, y1-cy),
                                                 (x1-cx, y1), (x0+cx, y1), (x0, y1-cy), (x0, y0+cy))])
    return mesh(name, rings, color, fit)


def tube(name, pts, sides=8, color="bone", fit=True):
    """pts of (front x, side x, y, radius px): round section along a 3D path."""
    c = [P(a, b, y) for a, b, y, r in pts]
    rings = []
    for i, (p, q) in enumerate(zip(c, pts)):
        t = (c[min(i+1, len(c)-1)] - c[max(i-1, 0)]).normalized()
        u = t.orthogonal().normalized() if abs(t.y) > .9 else (Vector((0, 1, 0)).cross(t)).normalized()
        v = t.cross(u)
        rings.append([p + (u * math.cos(k) + v * math.sin(k)) * (q[3] + EDGE) * K
                      for k in (2*math.pi*j/sides for j in range(sides))])
    return mesh(name, rings, color, fit)


def on(target, fx, y, lift, view="front"):
    """Point `lift` cm outside `target` under drawing pixel (fx, y). For "top", y is a side-view column."""
    x = (fx - FRONT_AXIS) * K
    if view == "top":
        origin, ray = Vector((x, -(y - SIDE_AXIS) * K, 500)), Vector((0, 0, -1))
    else:
        d = 1 if view == "front" else -1
        origin, ray = Vector((x, -500 * d, (GROUND - y) * K)), Vector((0, d, 0))
    hit, at, _, _ = target.ray_cast(origin, ray)
    assert hit, (target.name, fx, y, view)
    return at - ray * lift


def decal(name, target, outline, color, lift=.5, view="front"):
    """Closed thin plate that follows the surface; outline in drawing pixels."""
    n = len(outline)
    pts = list(outline) + [(sum(p[0] for p in outline) / n, sum(p[1] for p in outline) / n)]
    verts = [on(target, a, b, h, view) for h in (lift, -.3) for a, b in pts]
    m = n + 1
    faces = []
    for i in range(n):
        j = (i + 1) % n
        faces += [(i, j, n), (m+j, m+i, m+n), (i, m+i, m+j, j)]
    return make(name, verts, faces, color)


def line(name, target, pts, r, color="dark", view="front"):
    """Raised strip along the surface: crack, brow, tooth gaps."""
    c = [on(target, a, b, r * .4, view) for a, b in pts]
    rings = []
    for i, p in enumerate(c):
        t = (c[min(i+1, len(c)-1)] - c[max(i-1, 0)]).normalized()
        u = t.orthogonal().normalized()
        v = t.cross(u)
        rings.append([p + (u * math.cos(k) + v * math.sin(k)) * r for k in (0, 2.09, 4.19)])
    return mesh(name, rings, color, False)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.collection.children.link(bpy.data.collections.new("LOD0"))
MATERIAL = bpy.data.materials.new("M_Skeleton")
MATERIAL.use_nodes = True
nodes, links = MATERIAL.node_tree.nodes, MATERIAL.node_tree.links
attr = nodes.new("ShaderNodeAttribute"); attr.attribute_name = "Color"
links.new(attr.outputs["Color"], nodes["Principled BSDF"].inputs["Base Color"])
links.new(attr.outputs["Alpha"], nodes["Principled BSDF"].inputs["Metallic"])
MASKS = drawn("front"), drawn("side")
units = bpy.context.scene.unit_settings
units.system, units.scale_length = "METRIC", 0.01

skull = loft("Skull", [(20,165,183,143,170),(30,143,205,119,192),(45,133,216,106,205),(60,130,219,101,210),
    (75,130,219,101,213),(90,131,219,105,213),(100,133,217,113,211),(106,139,209,150,211)])
jaw = loft("Jaw", [(100,142,209,156,205),(115,143,208,157,212),(126,147,204,163,209),(137,160,193,182,207),(141,166,186,192,204)])
tube("Neck", [(175,148,95,15),(176,145,160,15)], color="shade")

for s, xs in (("R", (142, 152, 168, 170, 160, 147)), ("L", (208, 198, 182, 180, 190, 203))):
    decal(f"Socket_{s}", skull, list(zip(xs, (80, 82, 88, 96, 99, 94))), "dark", .9)
    decal(f"Eye_{s}", skull, list(zip((xs[0]+(5 if s == "R" else -5), xs[1], xs[2]-(1 if s == "R" else -1), xs[4]),
                                      (86, 87, 93, 97))), "eye", 1.3)
    decal(f"Glint_{s}", skull, [(xs[1]-2, 89), (xs[1]+3, 90), (xs[1]+2, 93), (xs[1]-3, 92)], "glint", 1.6)
decal("Brow_R", skull, [(134,68),(152,71),(173,83),(171,89),(152,81),(137,77)], "bone", 1.7)
decal("Brow_L", skull, [(216,68),(198,71),(177,83),(179,89),(198,81),(213,77)], "bone", 1.7)
decal("Nose", jaw, [(177,101),(184,115),(179,116),(176,111),(172,116),(168,114)], "dark")
line("Mouth", jaw, [(157,119),(167,123),(177,124),(187,123),(196,119)], .38)
for i, x in enumerate((163, 170, 185, 191)):
    line(f"Tooth_{i}", jaw, [(x,119),(x,124),(x,130)], .25, "shade")
decal("Missing_tooth", jaw, [(176,117),(184,117),(183,132),(177,132)], "dark", .55)
line("Crack", skull, [(151,30),(146,37),(150,52),(146,60),(146,68),(141,74),(141,80)], .6)
line("Crack_fork", skull, [(147,44),(155,43),(161,40)], .45)
line("Crack_fork2", skull, [(154,44),(157,49),(159,54)], .4)
line("Crack_top", skull, [(151,158),(147,150),(149,135),(146,122)], .6, view="top")
# rear-drawing column -> front column, mirrored about each drawing's axis
line("Crack_back", skull, [(176.5-(bx-243), y) for bx, y in ((274,46),(262,50),(248,56),(236,64),(222,65),(211,71),(203,78))], .6, view="back")
line("Crack_back_fork", skull, [(176.5-(bx-243), y) for bx, y in ((222,65),(226,73),(229,80))], .4, view="back")

loft("Scarf", [(124,142,205,104,135),(134,125,222,102,168),(148,118,231,100,195),(160,102,247,99,212),
    (172,103,244,100,208),(185,117,231,100,212),(200,138,214,101,218),(205,154,200,165,218),(215,174,186,198,213)], "teal")
scarf = bpy.data.objects["Scarf"]
for i, crease in enumerate((((138,147),(156,160),(176,171),(196,160),(214,147)),
                            ((120,165),(145,185),(176,204),(207,185),(230,165)))):
    line(f"Fold_{i}", scarf, [(x, y-6) for x, y in crease], 1.4, "teal")
    line(f"Crease_{i}", scarf, crease, .7, "teal2")
loft("Yoke", [(190,130,222,118,188),(200,114,240,114,200),(214,120,234,118,196)])
for i, (y, xr, xl, front) in enumerate(((224,116,236,213),(243,113,239,214),(261,115,237,206),(277,128,232,194))):
    for s, edge_x, mid in (("R", xr + 7, 170), ("L", xl - 7, 184)):
        tube(f"Rib_{s}{i}", [(176,126,y-14,5),((176+edge_x)/2,128,y-8,6),(edge_x,160,y,9.25),
             ((edge_x*2+mid)/3,front-12,y-3,9),(mid,front,y-13,7)], 6, fit=False)
tube("Sternum", [(177,212,196,8),(177,214,232,9),(177,206,252,5)], 6, fit=False)
tube("Chest_spine", [(178,126,180,11),(178,124,230,12),(179,140,265,14),(179,172,285,15)], 6, fit=False)
vertebrae = [(179,176,265,13),(179,182,272,18),(179,182,286,18),(179,181,291,12),(179,181,297,17),(179,180,309,17),
             (179,179,314,12),(179,179,320,17),(179,179,334,18),(179,179,345,15)]
SPACING = 40          # keep the notches between vertebrae sharp
tube("Spine", vertebrae, 8, fit=False)
SPACING = 10
loft("Pelvis_R", [(308,128,142,150,180),(320,121,150,148,205),(335,125,160,148,215),(345,130,180,150,218),(360,138,181,150,218),(375,150,182,162,204)])
loft("Pelvis_L", [(308,218,232,150,180),(320,209,238,148,205),(335,198,237,148,215),(345,178,235,150,218),(360,177,230,150,218),(375,176,215,162,204)])
loft("Cloth", [(280,124,222,115,160),(305,124,222,110,155),(340,138,218,103,150),(380,143,213,100,140),(422,143,213,97,132),
    (428,163,207,99,130),(450,170,198,108,127),(470,177,193,110,122),(489,185,187,114,116)], "teal2")
loft("Cloth_tip_R", [(420,143,165,100,130),(438,146,158,98,125),(452,150,153,110,115)], "teal2")
loft("Cloth_tip_L", [(415,198,214,110,130),(440,208,212,115,120)], "teal2")

tube("Shoulders", [(100,143,190,10),(176,140,185,10),(250,152,190,10)])
tube("UpperArm_R", [(100,145,178,9),(99,143,194,19),(94,140,218,13),(70,124,270,14),(66,124,284,23),(58,127,306,19)])
bracer_r = tube("Bracer_R", [(61,128,303,19),(55,129,314,27),(46,132,345,26),(35,140,385,24),(29,142,398,22),(30,142,410,14)], color="leather")
loft("Hand_R", [(394,13,50,122,160),(410,12,58,122,162),(420,13,62,123,170),(440,12,62,122,169),(455,20,60,135,168),(470,36,58,145,165)])
for i, (y, x0, x1) in enumerate(((420,34,71),(435,28,73),(449,30,71),(462,37,63))):
    tube(f"Finger_R{i}", [(x0-8,158,y-6,7.5),(x0+6,174,y,8),(x1-14,175,y+2,7.5),(x1-6,162,y+3,6)], 6, fit=False)
tube("UpperArm_L", [(247,152,178,9),(251,158,196,18),(258,182,230,13),(275,212,274,14),(282,228,292,21),(292,238,300,18)])
bracer_l = tube("Bracer_L", [(287,245,299,19),(293,253,298,23),(315,295,296,20),(345,338,296,19)], color="leather")
loft("Hand_L", [(259,325,355,328,362),(270,323,372,322,370),(285,325,374,322,372),(300,330,372,322,370),(315,338,370,335,370),(321,345,366,345,368)])
for i, y in enumerate((273,288,302,314)):
    tube(f"Finger_L{i}", [(338,372,y,6),(362,378,y,6.5),(381-2*(i == 3),368,y,6),(374,352,y,5)], 6, fit=False)
tube("Thumb_L", [(340,345,272,8),(330,362,262,7),(343,372,258,5)], 6, fit=False)

for side, thigh, knee, shin, ankle, sh, sm, sk, sk2, sa in (
        ("R", ((124,362,19),(125,395,14.5),(121,440,16),(119,475,20),(118,500,29),(118,515,23),(117,522,18)), 113, 1, 100, 170,166,162,150,144),
        ("L", ((233,351,14),(231,362,23),(228,395,16),(232,440,16),(235,475,20),(237,500,29),(237,515,23),(238,522,18)), 241, -1, 251, 184,182,176,163,147)):
    side_x = (sh,) * (len(thigh) - 5) + (sm, sk, sk, sk, sk)
    tube(f"Thigh_{side}", [(fx, sx, y, r) for (fx, y, r), sx in zip(thigh, side_x)])
    m = (knee + ankle) / 2
    tube(f"Shin_{side}", [(knee,sk2,522,20),(knee,sk2,532,28),(knee-shin,sk2,547,29),(m+shin,(sk2+sa)/2,578,19),
        (m-2*shin,sa,620,18),(m-4*shin,sa,650,20),(ankle,sa,676,29),(ankle,sa,688,25),(ankle,sa,697,19)])
loft("Foot_R", [(692,82,118,122,170),(702,75,125,115,185),(712,68,127,112,198),(722,62,129,108,210),(732,58,131,105,215),(742,58,130,108,214),(752,60,126,116,212)])
loft("Foot_L", [(692,232,268,122,170),(702,228,278,115,185),(712,224,287,112,198),(722,221,292,108,210),(732,220,294,105,215),(742,221,294,108,214),(752,229,290,116,212)])
for s, toes in (("R", ((52,724,8,225),(76,721,11,238),(101,720,11.5,245),(124,721,10.5,241))),
                ("L", ((245,721,12,241),(272,720,11.5,245),(292,721,10,238),(309,724,8,225)))):
    for i, (x, y, r, tip) in enumerate(toes):
        tube(f"Toe_{s}{i}", [(x+(4 if s == "R" else -4),196,y+6,r*.9),(x,218,y+9,r),(x-(3 if s == "R" else -3),tip,754-r*.8,r*.8)], 6, fit=False)

SPACING = 16          # the bow rows are already close together
loft("Bow", [(12,318,330,325,337),(20,308,332,315,340),(30,298,322,305,326),(45,290,312,298,318),(60,289,313,297,320),
    (75,292,321,300,326),(100,308,335,314,341),(120,320,346,327,354),(140,331,362,337,367),(160,338,371,345,374),
    (195,341,380,346,381),(222,332,367,337,369),(240,338,369,340,369),(340,338,369,340,369),(355,336,371,336,370),
    (375,343,387,346,384),(400,344,382,343,381),(420,340,377,340,377),(440,332,368,332,368),(470,318,347,319,348),
    (500,302,328,303,330),(520,294,319,297,320),(545,294,320,298,323),(560,300,340,305,343)], "wood")
loft("BowTip", [(560,300,340,305,343),(570,308,340,315,338),(576,312,336,324,336),(583,320,330,327,335)], "wood")
tube("BowString", [(292,299,62,2.4),(293,292,180,2.4),(294,286,280,2.4),(295.5,290,400,2.4),(298,299,518,2.4)], 4, "leather2")
SPACING = 10
loft("Quiver", [(130,94,119,78,94),(145,50,121,45,98),(160,40,116,32,102),(190,58,108,40,112),(230,72,108,52,122),
    (280,89,118,68,130),(320,102,130,82,138),(355,115,142,97,142),(375,127,143,110,136)], "leather")
for i, (tf, ts, ty, bf, bs) in enumerate(((20,18,72,57,52),(45,33,60,68,62),(73,47,56,80,72),(93,60,58,90,80))):
    at = lambda t: (tf+(bf-tf)*t, ts+(bs-ts)*t, ty+(145-ty)*t)
    tube(f"QuiverShaft_{i}", [at(0)+(2,), at(1)+(3.5,)], 6, "leather2")
tube("Fletch_0", [(16,18,82,5),(24,22,97,15),(38,34,116,14),(47,42,130,4)], 4, "fletch")
tube("Fletch_1", [(40,34,64,5),(47,42,88,13),(62,54,112,8)], 4, "fletch")
tube("Fletch_2", [(64,50,60,5),(71,56,84,13),(78,64,108,6)], 4, "fletch")
tube("Fletch_3", [(93,66,60,5),(92,70,84,12),(88,72,112,5)], 4, "fletch")
tube("Strap", [(224,196,188,8),(205,215,222,9),(176,217,246,9),(148,208,264,9),(124,168,280,8)], 4, "leather", fit=False)
tube("Strap_back", [(224,196,188,7),(204,121,214,6),(176,116,246,6),(146,121,270,6),(124,168,280,7)], 4, "leather", fit=False)
tube("Arrow", [(57,172,365,4),(48,165,470,6),(48,164,592,6)], 6, "leather2")
tube("ArrowHead", [(48,164,587,8),(48,164,594,16),(48,164,632,.5)], 4, "metal")
tube("ArrowFletch", [(70,170,366,4),(69,170,388,14),(57,167,420,4)], 4, "fletch")


def band(name, pts, y, h, color="leather2", grow=2.0, sides=8):
    """Rim around a tapered part: pts are the part's (front x, side x, y, radius)."""
    ys = [p[2] for p in pts]
    at = lambda v, i: float(np.interp(v, ys, [p[i] for p in pts]))
    tube(name, [(at(v, 0), at(v, 1), v, at(v, 3) + grow) for v in (y, y + h)], sides, color, fit=False)


R = [(61,128,303,19),(55,129,314,27),(46,132,345,26),(35,140,385,24),(29,142,398,22)]
band("Rim_R0", R, 311, 14); band("Rim_R1", R, 382, 14)
for x, y in ((33,318),(59,320),(79,328),(24,378),(46,380),(22,392)):
    p = on(bracer_r, x, y, .4) if x != 79 else on(bracer_r, 70, y, .4)
    make(f"Stud_{x}_{y}", [p + Vector(v) for v in ((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1))],
         [(a, b, c) for a in (0, 1) for b in (2, 3) for c in (4, 5)], "metal")
for i, x in enumerate((297, 326)):
    at = lambda u: (x+u, 253+(x+u-293)*(295-253)/22 if x < 315 else 295+(x+u-315)*43/30, 298, 27 if x < 315 else 23)
    tube(f"Rim_L{i}", [at(-4), at(4)], 8, "leather2", fit=False)
    for y in (285, 308):
        p = on(bracer_l, x, y, .5)
        make(f"Stud_L{i}_{y}", [p + Vector(v) for v in ((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1))],
             [(a, b, c) for a in (0, 1) for b in (2, 3) for c in (4, 5)], "metal")
for name, y0, y1 in (("Grip_wrap", 240, 262), ("Grip_wrap_low", 318, 340)):
    # same octagon as the bow, a pixel proud of it
    loft(name, [(y, 336.5, 370.5, 338.5, 370.5) for y in (y0, y1)], "leather", fit=False)
for i, (x, sx, y, r) in enumerate(((80,71,140,36),(91,85,222,27),(122,123,362,19))):
    tube(f"Quiver_band_{i}", [(x,sx,y,r),(x+4,sx+5,y+11,r)], 8, "leather2", fit=False)


def join(name, parts):
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    o = bpy.context.object
    o.name = o.data.name = name
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free()


everything = list(bpy.data.collections["LOD0"].objects)
groups = {"String_LOD0": ("BowString",), "Bow_LOD0": ("Bow", "Grip_"), "Arrow_LOD0": ("Arrow",)}
taken = []
for name, prefixes in groups.items():
    parts = [o for o in everything if o not in taken and o.name.startswith(prefixes)]
    taken += parts
    join(name, parts)
join("SK_Skeleton_Archer_03_LOD0", [o for o in bpy.data.collections["LOD0"].objects if o.name not in groups])

bad = [o.name for o in bpy.data.objects if any(p.area < 1e-6 for p in o.data.polygons)]
tris = {o.name: len(o.data.polygons) for o in bpy.data.objects}
top = max(v.co.z for v in bpy.data.objects["SK_Skeleton_Archer_03_LOD0"].data.vertices if v.co.x > -12 and v.co.x < 12)
print("PARTS", tris, "TRIS", sum(tris.values()), "TOP", round(top, 1), "DEGENERATE", bad)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Skeleton_Archer_03.blend"), compress=True)
