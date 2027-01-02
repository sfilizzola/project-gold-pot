"""Find the parts of the fused Meshy figure: grow a region from seed points and make creases and color changes expensive to cross."""
import heapq

import bpy
import numpy as np
from mathutils import Matrix

HEIGHT = 221  # cm, from the height register

# Seed points in cm in the scene, facing -Y. Left is +X. The nearest face starts the part.
SEEDS = {
    'helmet': [(0, 33, 212), (0, 14, 200), (0, 52, 200), (-15, 33, 200), (15, 33, 200), (-14, 40, 190), (14, 40, 190), (0, 52, 191)],
    'head': [(-7, 14, 190), (7, 14, 190), (0, 8, 187)],
    'beard': [(0, 4, 172), (-10, 8, 181), (10, 8, 181), (0, 50, 180), (0, 0, 165)],
    'torso': [(0, 12, 155), (0, 54, 160), (-20, 35, 148), (20, 35, 148), (0, 54, 170)],
    'belt': [(0, 54, 138), (0, 6, 138), (-24, 32, 138), (24, 32, 138)],
    'skirt': [(0, 58, 125), (-30, 35, 124), (30, 35, 124), (-20, 10, 122), (20, 10, 122)],
    'pauldron_r': [(-33, 33, 176), (-38, 15, 166), (-36, 50, 166)],
    'pauldron_l': [(33, 33, 176), (38, 15, 166), (36, 50, 166)],
    'arm_r': [(-38, 36, 150)],
    'arm_l': [(38, 28, 150)],
    'hand_r': [(-70, 25, 146)],
    'hand_l': [(70, -4, 146)],
    'leg_r': [(-38, 14, 115), (-44, 8, 102), (-52, 4, 84), (-50, -8, 84), (-50, 20, 82)],
    'leg_l': [(38, 14, 115), (44, 8, 102), (52, 4, 84), (50, -8, 84), (50, 20, 82)],
    'boar': [(0, -60, 90), (0, -30, 125), (0, 20, 30), (-25, -10, 60), (25, -10, 60), (0, 80, 80), (-30, -30, 90), (30, -30, 90)],
    'cloth': [(-45, 45, 80), (45, 45, 80), (0, 62, 109), (-50, 0, 62), (50, 0, 62), (-50, 40, 45), (50, 40, 45)],
    'strap': [(0, -12, 112), (-36, -18, 90), (36, -18, 90)],
}
RIDER = ['helmet', 'head', 'beard', 'torso', 'belt', 'skirt', 'pauldron_r', 'pauldron_l', 'arm_r', 'arm_l', 'hand_r', 'hand_l', 'leg_r', 'leg_l']


def face_colors(mesh):
    """Linear color of the texture at each face center."""
    image = next(n.image for n in mesh.materials[0].node_tree.nodes if n.type == 'TEX_IMAGE' and any(l.to_socket.name == 'Base Color' for l in n.outputs['Color'].links))
    w, h = image.size
    px = np.empty(w * h * 4, np.float32)
    image.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)[..., :3]
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.data.foreach_get('uv', uv)
    uv = uv.reshape(-1, 3, 2).mean(1) % 1
    return px[(uv[:, 1] * h).astype(int) % h, (uv[:, 0] * w).astype(int) % w]


def source():
    """The Meshy figure in cm with its soles on the floor, and the loose hammer as its own object."""
    body = bpy.data.objects['Mesh_0']
    points = np.array([v.co for v in body.data.vertices])
    scale = HEIGHT / np.ptp(points[:, 2])
    body.data.transform(Matrix.Diagonal((scale, scale, scale, 1)))
    body.data.transform(Matrix.Translation((0, 0, -points[:, 2].min() * scale)))
    return body


def parts(mesh, skip=()):
    """Name of the part each face belongs to."""
    centers = np.array([p.center for p in mesh.polygons])
    normals = np.array([p.normal for p in mesh.polygons])
    colors = np.sqrt(face_colors(mesh))
    edges = {}
    for p in mesh.polygons:
        for k in p.edge_keys:
            edges.setdefault(k, []).append(p.index)
    near = [[] for _ in mesh.polygons]
    for a, b in (f for f in edges.values() if len(f) == 2):
        step = centers[b] - centers[a]
        far = np.linalg.norm(step)
        fold = max(0, (normals[a] - normals[b]) @ step / (far + 1e-9))  # above 0 in a valley
        cost = far * .3 + 40 * fold + 60 * np.abs(colors[a] - colors[b]).sum()
        near[a].append((b, cost))
        near[b].append((a, cost))
    owner, best, queue = [None] * len(centers), np.full(len(centers), 1e9), []
    usable = np.ones(len(centers), bool)
    usable[list(skip)] = False
    for name, spots in SEEDS.items():
        for spot in spots:
            away = np.linalg.norm(centers - spot, axis=1)
            away[~usable] = 1e9
            first = int(away.argmin())
            heapq.heappush(queue, (0., first, name))
    # Below the shoulders only the saddle cloth is blue.
    blue = (colors[:, 2] > colors[:, 0] * 2) & (colors[:, 2] > .22) & (centers[:, 2] < 120) & usable
    for face in np.flatnonzero(blue):
        heapq.heappush(queue, (0., int(face), 'cloth'))
    while queue:
        cost, face, name = heapq.heappop(queue)
        if owner[face]:
            continue
        owner[face], best[face] = name, cost
        for other, step in near[face]:
            if not owner[other]:
                heapq.heappush(queue, (cost + step, other, name))
    return owner


def island(mesh, start):
    """Vertices connected to one vertex."""
    near = [[] for _ in mesh.vertices]
    for e in mesh.edges:
        a, b = e.vertices
        near[a].append(b)
        near[b].append(a)
    found, todo = {start}, [start]
    while todo:
        for v in near[todo.pop()]:
            if v not in found:
                found.add(v)
                todo.append(v)
    return found
