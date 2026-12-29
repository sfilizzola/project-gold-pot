"""Measure Woodland Swordsman 01 in Blender's static review pose. Run as documented in README.md."""
import json
from pathlib import Path

import bmesh
import bpy
from mathutils.bvhtree import BVHTree

scene = next(s for s in bpy.data.scenes if s.name.startswith("02 •"))
objects = sorted((o for o in scene.objects if o.type == "MESH"), key=lambda o: o.name)
trees, vertices, triangles, issues = {}, {}, {}, {}
for obj in objects:
    name = obj.name
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    mesh.transform(obj.matrix_world)
    vertices[name] = [v.co.copy() for v in mesh.verts]
    bmesh.ops.triangulate(mesh, faces=list(mesh.faces))
    triangles[name] = len(mesh.faces)
    trees[name] = BVHTree.FromBMesh(mesh)
    color = obj.data.color_attributes.get("Color")
    errors = {
        "nonmanifold_edges": sum(not e.is_manifold for e in mesh.edges),
        "tiny_triangles": sum(f.calc_area() < 1e-7 for f in mesh.faces),
        "loose_vertices": sum(not v.link_faces for v in mesh.verts),
        "missing_corner_colors": color is None or color.domain != "CORNER",
    }
    if any(errors.values()):
        issues[name] = errors
    mesh.free()


def bounds(prefix=""):
    points = [v for name, vs in vertices.items() if name.startswith(prefix) for v in vs]
    return [[round(min(axis), 3), round(max(axis), 3)] for axis in zip(*points)]


def center(prefix):
    return [round((low + high) / 2, 3) for low, high in bounds(prefix)]


def parts(group):
    return {o.name for o in objects if o.users_collection[0].name.startswith(group)}


# Count touching groups of objects. Intersections within layered clothing are expected.
contacts = {name: set() for name in trees}
for i, a in enumerate(objects):
    for b in objects[:i]:
        if trees[a.name].overlap(trees[b.name]):
            contacts[a.name].add(b.name)
            contacts[b.name].add(a.name)
connected = set()
pending = ["Face"]
while pending:
    current = pending.pop()
    connected.add(current)
    pending.extend(contacts[current] - connected)
weapon = parts("12 ")
held = sorted({x for n in weapon for x in contacts[n] if x not in weapon})
report = {
    "draft": "01", "units": "cm", "scale": round(scene.unit_settings.scale_length, 4),
    "blender": bpy.app.version_string, "parts": len(objects), "triangles": sum(triangles.values()),
    "by_layer": {c.name: sum(triangles.get(o.name, 0) for o in c.objects)
                 for c in bpy.data.collections if any(o.name in triangles for o in c.objects)},
    "bounds_cm": bounds(), "measurements_cm": {
        "eyes": center("Pupil")[2], "chin": bounds("Face")[2][0],
        "head_mesh_top": bounds("Face")[2][1], "crest": bounds("High crest")[2][1],
        "shoulder_span": round(bounds("Outer leaf")[0][1] - bounds("Outer leaf")[0][0], 3),
        "belt": center("Belt")[2], "knees": center("Knee shield")[2],
        "right_palm": center("Palm"), "blade_floor_clearance": bounds("Blade")[2][0],
        "blade_bounds": bounds("Blade"), "sole_height": bounds("Stacked sole")[2][0]},
    "weapon_contacts": held, "disconnected": sorted(set(trees) - connected), "mesh_issues": issues,
    "review_cameras": {m.name: m.frame for m in scene.timeline_markers if m.camera},
    "packed_reference": any(image.packed_file for image in bpy.data.images),
}
print(json.dumps(report, ensure_ascii=False))
Path(bpy.data.filepath).with_suffix(".checks.json").write_text(json.dumps(report, indent=2, ensure_ascii=False)+"\n")
assert not issues and not report["disconnected"]
assert report["bounds_cm"][2][0] == 0 and report["scale"] == .01
assert report["measurements_cm"]["blade_floor_clearance"] > 0
assert report["triangles"] <= 10000 and report["packed_reference"]
assert len(report["review_cameras"]) == 10
assert set(held) == {"Palm", "Gripping thumb", "Grasp", "Grasp.001", "Grasp.002", "Grasp.003"}
