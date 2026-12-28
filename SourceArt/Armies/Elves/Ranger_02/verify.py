"""Measure Ranger 02 in Blender's static review pose. Run as documented in README.md."""
import json
from pathlib import Path

import bmesh
import bpy
from mathutils.bvhtree import BVHTree

scene, = [s for s in bpy.data.scenes if 'Silhouette' in s.name or 'DRAFT 01' in s.name]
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
pending = ["Face • cheeks and jaw"]
while pending:
    current = pending.pop()
    connected.add(current)
    pending.extend(contacts[current] - connected)

held = parts("10 ") | parts("11 ")
unexpected = {
    name: sorted(contacts[name] - held) for name in sorted(held)
    if any(not other.startswith(("Palm", "Finger", "Thumb"))
           for other in contacts[name] - held)
}
string = "Bowstring"
stave = "Recurve • yew"
# Check contact near both ends of the string in addition to the overlap test.
distances = [trees[stave].find_nearest(p)[3] for p in vertices[string]]
ends = [round(min(d for p, d in zip(vertices[string], distances) if abs(p.z - z) < 1), 3)
        for z in bounds(string)[2]]
groups = sorted({o.users_collection[0].name for o in objects})
report = {
    "stage": scene.name,
    "blender": bpy.app.version_string,
    "cm_per_unit": round(100 * scene.unit_settings.scale_length, 5),
    "bounds_cm_xyz": bounds(),
    "landmarks_cm": {
        "face_top_z": bounds("Face •")[2][1],
        "eyes_z": center("Iris • rim")[2],
        "chin_z": bounds("Face •")[2][0],
        "shoulder_span_under_mantle": round(bounds("Fitted bodice")[0][1] - bounds("Fitted bodice")[0][0], 3),
        "mantle_span": round(bounds("Mantle")[0][1] - bounds("Mantle")[0][0], 3),
        "belt_z": center("Belt")[2],
        "knees_z": center("Knee seam")[2],
        "bow_grip_xyz": center("Leather grip"),
        "arrow_at_palm_xyz": center("Arrow shaft")[:2] + [center("Palm")[2]],
    },
    "meshes": len(objects),
    "triangles_including_gear": sum(triangles.values()),
    "triangles_by_collection": {g: sum(triangles[n] for n in parts(g)) for g in groups},
    "materials": sorted({o.active_material.name for o in objects}),
    "mesh_issues": issues,
    "disconnected_objects": sorted(trees.keys() - connected),
    "bowstring_contacts": sorted(contacts[string]),
    "bowstring_end_surface_distances_cm": ends,
    "unexpected_held_gear_contacts": unexpected,
    "bow_hand": sorted(set().union(*(contacts[n] for n in parts("10 "))) - held),
    "arrow_hand": sorted(contacts["Arrow shaft"] - held),
    "packed_reference": bool(bpy.data.images["Ranger 02 • Approved drawing"].packed_file),
    "cameras": {m.camera.name: m.frame for m in scene.timeline_markers if m.camera},
    "armatures": sum(o.type == "ARMATURE" for o in scene.objects),
}
path = Path(bpy.data.filepath).with_suffix(".checks.json")
path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n")
print(path.read_text())
assert not issues and not unexpected and not report["disconnected_objects"]
assert report["bounds_cm_xyz"][2][0] == 0 and report["cm_per_unit"] == 1
assert contacts[string] == {stave} and max(ends) < 3
assert "Palm" in report["arrow_hand"] and "Palm.001" in report["bow_hand"]
assert report["packed_reference"] and len(report["cameras"]) == 10
assert "Palm" in contacts["Wrist"] and "Palm.001" in contacts["Wrist.001"]
