"""Build named, closed, flat-colored pieces for a unit. Import from a modeling script that runs in Blender.

    sys.path.insert(0, 'SourceArt/Armies'); from shapes import loft, oval, plate, strap

Every piece is a separate object with its bone as a vertex group, the Color attribute the game uses and its name on each face.
The name is stored as a number that survives joining, so review.py can find the part with {"pieces": ["buckle"]}. Units are cm, Z up, facing -Y.
Run this file on its own to test it: Blender -b --factory-startup --python-exit-code 1 -P SourceArt/Armies/shapes.py
"""
from math import copysign, cos, pi, sin
from zlib import crc32

import bmesh
import bpy
from mathutils import Vector


def piece_id(name):
    """Blender reports internal errors when it joins meshes with text on their faces, so the name is stored as a number."""
    return crc32(name.encode()) >> 1


def oval(center, width, depth, sides=10, square=0.):
    """A level ring. square 0 is an ellipse; .6 is close to a box with cut corners."""
    x, y, z = center
    power = 1 - square
    ring = [(2 * pi * (i + .5) / sides) for i in range(sides)]
    return [(x + width / 2 * copysign(abs(cos(a)) ** power, cos(a)), y + depth / 2 * copysign(abs(sin(a)) ** power, sin(a)), z) for a in ring]


def loft(name, bone, color, rings, metallic=0., closed=False):
    """Skin a list of rings with equal point counts. closed joins the last ring to the first, for belts and bands."""
    count = len(rings[0])
    assert all(len(r) == count for r in rings), 'every ring needs the same number of points'
    mesh = bmesh.new()
    rows = [[mesh.verts.new(p) for p in ring] for ring in rings]
    for a, b in zip(rows, rows[1:] + rows[:1] if closed else rows[1:]):
        for i in range(count):
            mesh.faces.new((a[i], a[(i + 1) % count], b[(i + 1) % count], b[i]))
    if not closed:
        mesh.faces.new(rows[0])
        mesh.faces.new(rows[-1])
    return finish(name, bone, color, mesh, metallic)


def facets(name, bone, color, points, faces=None, metallic=0.):
    """A piece from its own corners, for planes traced one by one. faces lists point numbers; without it the piece is the convex hull."""
    mesh = bmesh.new()
    corners = [mesh.verts.new(p) for p in points]
    if faces:
        for face in faces:
            mesh.faces.new([corners[i] for i in face])
    else:
        hull = bmesh.ops.convex_hull(mesh, input=corners)
        bmesh.ops.delete(mesh, geom=list({v for v in hull['geom_interior'] + hull['geom_unused'] if isinstance(v, bmesh.types.BMVert)}), context='VERTS')
    return finish(name, bone, color, mesh, metallic)


def finish(name, bone, color, mesh, metallic):
    mesh.normal_update()  # without directions, triangulating fills the notches of an outline
    bmesh.ops.triangulate(mesh, faces=mesh.faces[:])
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    if mesh.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(mesh, faces=mesh.faces[:])
    data = bpy.data.meshes.new(name)
    mesh.to_mesh(data)
    mesh.free()
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.vertex_groups.new(name=bone).add(range(len(data.vertices)), 1, 'REPLACE')
    colors = data.color_attributes.new('Color', 'FLOAT_COLOR', 'CORNER')
    for corner in colors.data:
        corner.color_srgb = (*(int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)), metallic)
    for face in data.attributes.new('piece', 'INT', 'FACE').data:
        face.value = piece_id(name)
    return obj


def plate(name, bone, color, outline, normal, thickness, bevel=.8, metallic=0.):
    """A blade, buckle or armor plate from its traced outline. bevel below 1 shrinks both faces toward the middle for a sharp rim."""
    points = [Vector(p) for p in outline]
    middle, side = sum(points, Vector()) / len(points), Vector(normal).normalized() * thickness / 2
    inner = [middle + (p - middle) * bevel for p in points]
    return loft(name, bone, color, [[p - side for p in inner], points, [p + side for p in inner]], metallic)


def strap(name, bone, color, path, width, thickness, onto, closed=False):
    """A strap, belt or trim that lies on another object. Give enough path points to follow its curves."""
    hits = [onto.closest_point_on_mesh(Vector(p)) for p in path]
    spots, normals, rings = [h[1] for h in hits], [h[2] for h in hits], []
    for i, (spot, up) in enumerate(zip(spots, normals)):
        after = spots[(i + 1) % len(spots)] if closed or i + 1 < len(spots) else spot
        before = spots[i - 1] if closed or i else spot
        across = (after - before).cross(up).normalized() * width / 2
        low, high = spot - up * thickness * .3, spot + up * thickness
        rings.append([low - across, low + across, high + across, high - across])
    return loft(name, bone, color, rings, closed=closed)


def adopt(name, bone, color, source, metallic=0.):
    """Turn any modeled object, such as one from the blender-image-to-3d helpers, into a piece. Applies modifiers, closes open ends and removes the source."""
    bpy.context.view_layer.update()
    mesh = bmesh.new()
    mesh.from_mesh(source.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh())
    mesh.transform(source.matrix_world)
    bmesh.ops.remove_doubles(mesh, verts=mesh.verts[:], dist=.001)  # Blender does not join the caps of a tube to its side
    bmesh.ops.holes_fill(mesh, edges=[e for e in mesh.edges if len(e.link_faces) == 1])
    bpy.data.objects.remove(source)
    return finish(name, bone, color, mesh, metallic)


def problems(obj):
    """Open edges, inside-out surfaces and empty triangles."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    found = [text for text, bad in (('open edge', any(len(e.link_faces) != 2 for e in mesh.edges)), ('inside out', mesh.calc_volume(signed=True) <= 0),
                                    ('empty triangle', any(f.calc_area() < 1e-4 for f in mesh.faces))) if bad]
    mesh.free()
    return found


if __name__ == '__main__':
    chest = loft('chest', 'spine_02', '#849414', [oval((0, 0, z), w, d, 12, .3) for z, w, d in ((95, 50, 40), (120, 61, 52), (150, 70, 55), (165, 40, 40))])
    blade = plate('blade', 'axe_r', '#c0b2a6', [(0, 0, 0), (30, 0, 12), (42, 0, 40), (20, 0, 58), (12, 0, 34)], (0, 1, 0), 5, metallic=1)
    band = strap('strap', 'spine_02', '#67351e', [(35 - 7 * i, 40, 158 - 6 * i) for i in range(11)], 7, 1.5, chest)
    belt = strap('belt', 'pelvis', '#502c22', [(40 * cos(a * pi / 8), 40 * sin(a * pi / 8), 105) for a in range(16)], 8, 2, chest, closed=True)
    for piece in (chest, blade, band, belt):
        assert not problems(piece), (piece.name, problems(piece))
        assert {f.value for f in piece.data.attributes['piece'].data} == {piece_id(piece.name)}
        assert piece.vertex_groups and piece.data.color_attributes['Color'].domain == 'CORNER'
    size = blade.dimensions
    assert abs(size.x - 42) < .01 and abs(size.y - 5) < .01 and abs(size.z - 58) < .01, 'a plate keeps its traced outline'
    assert max(v.co.y for v in band.data.vertices) > max(v.co.y for v in chest.data.vertices), 'the strap lies outside the chest'
    gem = facets('gem', 'pelvis', '#c03a26', [(0, 0, 0), (9, 0, 0), (0, 9, 0), (0, 0, 9), (1, 1, 1)])
    assert not problems(gem) and len(gem.data.vertices) == 4, 'a hull drops the points inside it'
    fork = loft('fork', 'pelvis', '#c03a26', [[(x, y, z) for x, z in ((0, 0), (5, 20), (10, 0), (15, 20), (20, 0), (20, 40), (0, 40))] for y in (0, 2)])
    area = sum(f.area for f in fork.data.polygons if abs(f.normal.y) > .9) / 2
    assert abs(area - 600) < .01, 'notches stay open'
    curve = bpy.data.curves.new('horn', 'CURVE')
    curve.dimensions, curve.bevel_depth, curve.bevel_resolution = '3D', 2, 1
    line = curve.splines.new('POLY')
    line.points.add(2)
    for point, (x, y, z, size) in zip(line.points, ((0, 0, 0, 1), (0, 3, 6, .7), (0, 2, 12, .2))):
        point.co, point.radius = (x, y, z, 1), size
    for caps in (False, True):
        curve.use_fill_caps = caps
        source = bpy.data.objects.new('horn source', curve)
        source.location.x = 30
        bpy.context.scene.collection.objects.link(source)
        horn = adopt(f'horn {caps}', 'head', '#d8cfa8', source)
        assert not problems(horn) and min(v.co.x for v in horn.data.vertices) > 27, 'a tube is closed and stays in place'
    print('SHAPES OK')
