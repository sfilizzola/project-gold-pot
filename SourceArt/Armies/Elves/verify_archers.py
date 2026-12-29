"""Verify the Elven archer motion scene in Blender 5.3. See Archery.md."""
import json
from math import degrees
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

path = Path(bpy.data.filepath)
scene, = [s for s in bpy.data.scenes if any(o.type == "ARMATURE" for o in s.objects)]
bpy.context.window.scene = scene
deps = bpy.context.evaluated_depsgraph_get()
rig, = [o for o in scene.objects if o.type == "ARMATURE"]
objects = {o.name.rsplit("_", 1)[-1]: o for o in scene.objects if o.type == "MESH"}
faces = {}
counts = {}
errors = []
body = objects["Body"]
parts = json.loads(body["parts"])
piece = np.array([parts[p.value] for p in body.data.attributes["Piece"].data])
foot = {side: [v.index for v in body.data.vertices if any(
    body.vertex_groups[g.group].name == "foot_" + side for g in v.groups)]
    for side in "rl"}


def points(obj):
    mesh = obj.evaluated_get(deps).data
    coords = np.empty(3 * len(mesh.vertices), "f")
    mesh.vertices.foreach_get("co", coords)
    return coords.reshape(-1, 3)


def tree(name):
    return BVHTree.FromPolygons(coords[name].tolist(), faces[name].tolist(), all_triangles=True)


def check(test, why):
    if not test:
        errors.append(why)


for key, obj in objects.items():
    mesh = obj.data
    counts[key] = len(mesh.loop_triangles)
    check(obj.find_armature() == rig, key + " binding")
    check(mesh.color_attributes["Color"].domain == "CORNER", key + " colors")
    check(all(0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 1e-5
              for v in mesh.vertices), key + " weights")
    faces[key] = np.array([p.vertices[:] for p in mesh.polygons])
    bm = bmesh.new()
    bm.from_mesh(mesh)
    check(all(e.is_manifold for e in bm.edges), key + " manifold")
    check(all(f.calc_area() > 1e-7 for f in bm.faces), key + " triangle area")
    bm.free()

actions = {a.name.split("_")[-1]: a for a in bpy.data.actions if a.name.startswith("A_" + path.stem + "_")}
check(set(actions) == set("Idle Walk Run Guard Shoot Hit Death Draw Aim Release".split()), "actions")
loop_error = {}
for move in ("Idle", "Walk", "Run", "Guard", "Shoot", "Aim"):
    curves = actions[move].layers[0].strips[0].channelbags[0].fcurves
    loop_error[move] = max(abs(c.keyframe_points[0].co.y - c.keyframe_points[-1].co.y) for c in curves)
    check(loop_error[move] < .001, move + " seam")
# Draw ends at the beginning of Aim. Releasing at that pose must not pop.
def keys(move, frame):
    curves = actions[move].layers[0].strips[0].channelbags[0].fcurves
    return {(c.data_path, c.array_index): c.evaluate(frame) for c in curves}


def compare(a, start, b, end):
    left, right = keys(a, start), keys(b, end)
    check(left.keys() == right.keys() and max(abs(left[k]-right[k]) for k in left) < .001,
          a + " to " + b)


compare("Idle", 1, "Draw", 1)
compare("Draw", 51, "Aim", 1)
compare("Aim", 31, "Release", 1)
compare("Release", 30, "Idle", 1)
markers = {m.name: m.frame for m in scene.timeline_markers}
releases = sorted(v for key, v in markers.items() if key.startswith("Release"))
check(releases == [302, 381] and actions["Shoot"].pose_markers["Release"].frame == 58, "release cues")
low = {}
gait_cycles = {"Walk": (61, 32), "Run": (125, 20)}
feet = {side: {} for side in foot}
flexion = {side: {} for side in foot}
arrow = {}
samples = {}
for frame in range(1, scene.frame_end + 1):
    scene.frame_set(frame)
    coords = {key: points(obj) for key, obj in objects.items()}
    for key, xyz in coords.items():
        low[key] = min(low.get(key, 1e6), float(xyz[:, 2].min()))
    gait = any(start < frame <= start + length for start, length in gait_cycles.values())
    if gait:
        for side, indices in foot.items():
            feet[side][frame] = coords["Body"][indices]
            hip, knee, ankle = (rig.pose.bones[name + "_" + side].head
                                for name in ("thigh", "calf", "foot"))
            flexion[side][frame] = degrees((knee - hip).angle(ankle - knee))
    body_tree = tree("Body")
    bow = tree("Bow")
    string = tree("String")

    def hits(item):
        return {piece[faces["Body"][a, 0]] for a, _ in body_tree.overlap(item)}

    grip = hits(bow)
    string_hits = hits(string)
    check("Palm.001" in grip, f"bow grip {frame}")
    if gait:
        check(not string_hits, f"string during stride {frame}")
        check(all(p.startswith(("Palm.001", "Finger • curl", "Curled finger", "Thumb.001", "joint"))
                  for p in grip), f"bow during stride {frame}")
    ends = {objects["String"].vertex_groups[objects["String"].data.vertices[
        int(faces["String"][i, 0])].groups[0].group].name for i, _ in string.overlap(bow)}
    check(ends == {"string_top", "string_base"}, f"string ends {frame}")
    check(not any(p.startswith(("Wrist", "Bracer", "Vambrace", "Sleeve", "Hood", "Visage", "Face"))
                  for p in string_hits), f"string clearance {frame}")
    if frame in (1, 257, 321, 336, 400):
        check("Quiver" in hits(tree("Arrow")), f"quiver seat {frame}")
    for release in releases:
        offset = frame - release
        if not -57 <= offset <= 21:
            continue
        if -45 <= offset <= 1:
            shaft = tree("Arrow")
            touches = hits(shaft)
            check(("Palm" in touches) == (offset < 0), f"arrow grip {frame}")
            check(not any(p.startswith(("Wrist", "Bracer", "Vambrace", "Sleeve", "Hood", "Visage",
                                        "Face", "Ear", "Trouser", "Breeches")) for p in touches),
                  f"shaft clearance {frame}")
            if -22 <= offset < 0:
                check(bool(string.overlap(shaft)), f"nock {frame}")
            if offset >= 0:
                check(not touches and not bow.overlap(shaft) and not string.overlap(shaft),
                      f"flight clearance {frame}")
        if offset in (6, 7):
            check(np.ptp(coords["Arrow"], axis=0).max() < .02, f"hidden reset {frame}")
        if 0 <= offset <= 3:
            arrow[frame] = rig.pose.bones["arrow"].head.copy()
        if offset in (-45, -22, -1, 0, 7, 19):
            samples[frame] = [round(v, 3) for v in rig.pose.bones["arrow"].head]

check(min(low.values()) > -.01, "floor")
gaits = {}
for move, (start, duration) in gait_cycles.items():
    # The boundary can belong to the previous NLA action. Wrap within one full repeat.
    cycle = list(range(start + 1, start + duration + 1))
    fps = scene.render.fps
    speed = (130 if move == "Walk" else 300) * (1.066 if path.stem == "High_Archer" else 1)
    support = {f: sum(int(data[f][:, 2].min() < .01) for data in feet.values()) for f in cycle}
    flight = [f for f in cycle if support[f] == 0]
    double = [f for f in cycle if support[f] == 2]
    check(bool(flight) == (move == "Run") and bool(double) == (move == "Walk"), move + " support")
    stats = {"both_feet_up_timeline": flight, "double_support_timeline": double,
             "steps_per_minute": 120 * fps / duration}
    for side, data in feet.items():
        contact = [f for f in cycle if data[f][:, 2].min() < .01]
        speeds, drift = [], []
        for i, f in enumerate(cycle):
            prev = cycle[i - 1]
            if prev not in contact or f not in contact:
                continue
            # The ankle moves around the heel and toe. Compare only shared contact points.
            a, b = data[prev], data[f]
            planted = (a[:, 2] < .01) & (b[:, 2] < .01)
            check(planted.any(), f"{move} lost pivot {side} {f}")
            delta = b[planted, :2] - a[planted, :2]
            speeds.extend(delta[:, 1] * fps)
            drift.extend(np.linalg.norm(delta - [0, speed / fps], axis=1))
        check(len(contact) == (20 if move == "Walk" else 9), move + " stance " + side)
        check(bool(drift) and max(drift) < .001, move + " plant " + side)
        bend = [flexion[side][f] for f in cycle]
        stats[side] = {"planted_timeline": contact, "cm_per_s": round(float(np.median(speeds)), 3),
                       "max_plant_drift_cm_per_frame": round(float(max(drift, default=0)), 6),
                       "knee_flexion_deg": [round(min(bend), 1), round(max(bend), 1)]}
    gaits[move] = stats
for release in releases:
    check(abs(30 * (arrow[release].y - arrow[release+1].y) - 3800) < .1, "arrow speed")
    check(abs(900 * (arrow[release].z - 2*arrow[release+1].z + arrow[release+2].z) + 981) < .2,
          "arrow gravity")

report = {
    "unit": path.stem, "blender": bpy.app.version_string, "scene": scene.name,
    "frames_checked": scene.frame_end, "fps": scene.render.fps, "bones": len(rig.data.bones),
    "actions": {m: int(a.frame_range[1]) for m, a in actions.items()},
    "markers": markers, "release_frames": releases, "sample_nock_positions_cm": samples,
    "triangles": counts, "total_triangles": sum(counts.values()), "gaits": gaits,
    "minimum_z_cm": {n: round(z, 4) for n, z in low.items()},
    "loop_endpoint_max_channel_difference": loop_error, "errors": errors,
}
path.with_suffix(".motion.json").write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n")
print(path.stem, gaits, low, len(errors), errors[:10])
assert not errors, "See motion report"

