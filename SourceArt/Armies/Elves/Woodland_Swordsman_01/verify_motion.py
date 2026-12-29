"""Audit the saved NLA review and all four skinned levels in background Blender."""
import json
from pathlib import Path
from collections import Counter

import bmesh
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

path = Path(bpy.data.filepath)
scene = bpy.context.scene
arm = next(o for o in scene.objects if o.type == "ARMATURE")
errors = []
track = arm.animation_data.nla_tracks[0]
report = dict(fps=scene.render.fps, frames=scene.frame_end, bones=len(arm.data.bones),
              markers={m.name: m.frame for m in scene.timeline_markers}, actions={}, levels={})


def check(ok, message):
    if not ok:
        errors.append(message)


def setup(obj):
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    check(all(e.is_manifold and e.is_contiguous for e in bm.edges), obj.name + " edges")
    check(all(v.link_faces for v in bm.verts), obj.name + " loose")
    check(all(len(f.verts) == 3 and f.calc_area() > 1e-7 for f in bm.faces), obj.name + " area")
    bm.free()
    check(mesh.color_attributes["Color"].domain == "CORNER", obj.name + " colors")
    check(obj.find_armature() == arm, obj.name + " skeleton")
    check(all(0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups)-1) < 1e-5
              for v in mesh.vertices), obj.name + " weights")
    names = json.loads(obj["parts"])
    labels = np.array([names[p.value] for p in mesh.attributes["Piece"].data])
    faces = [list(f.vertices) for f in mesh.polygons]
    check(len(set(tuple(sorted(f)) for f in faces)) == len(faces), obj.name + " duplicate")
    return labels, faces


def points(obj):
    mesh = obj.evaluated_get(deps).data
    data = np.empty(len(mesh.vertices)*3, "f")
    mesh.vertices.foreach_get("co", data)
    return data.reshape(-1, 3)


def tree(vertices, faces):
    return BVHTree.FromPolygons(vertices.tolist(), faces, all_triangles=True)


check(len(track.strips) == 7 and scene.render.fps == 30 and scene.frame_end == 410, "timeline")
check(arm.data.bones["sword_r"].parent.name == "hand_r", "weapon parent")
for strip in track.strips:
    action = strip.action
    curves = action.layers[0].strips[0].channelbags[0].fcurves
    if action.name.endswith("_Attack"):
        check(action.pose_markers["Strike"].frame == 22, "attack marker")
        check([report["markers"]["Strike " + str(i)] for i in [1, 2]] == [266, 309], "strike repeats")
    change = max(abs(c.keyframe_points[-1].co.y-c.keyframe_points[0].co.y) for c in curves)
    report["actions"][action.name] = dict(range=list(action.frame_range), repeats=strip.repeat,
                                         max_endpoint_channel_delta=round(change, 6))
    if strip.frame_start < 352:
        check(change < .0001, action.name + " seam")

gait_cycles = {"Walk": (61, 32), "Run": (125, 20)}
for level, limit in enumerate([10000, 3000, 1400, 600]):
    coll = bpy.data.collections[f"LOD{level}"]
    coll.hide_viewport = False
    deps = bpy.context.evaluated_depsgraph_get()
    body, sword = sorted(coll.objects, key=lambda o: o.name)
    labels, bf = setup(body)
    weapon, sf = setup(sword)
    # Limit each contact query to the vertices of that shell.
    def shell(name):
        faces = np.array([face for face in bf if labels[face[0]] == name])
        indices, inverse = np.unique(faces, return_inverse=True)
        local = inverse.reshape(-1, 3).tolist()
        return lambda vertices: tree(vertices[indices], local)

    palm = shell("Palm")
    wrist = shell("Wrist_r")
    cuff = shell("Wrist cuff" if level < 3 else "Armguard")
    bracer = shell("Armguard")
    attached = 0
    angles = []
    feet = {"l": {}, "r": {}}
    soles = {side: np.array([v.index for v in body.data.vertices if labels[v.index].startswith("Stacked sole")
                             and any(body.vertex_groups[g.group].name == "foot_"+side for g in v.groups)], int)
             for side in feet}
    hits = Counter()
    low = []
    drift = []
    root = []
    silhouettes = []
    for frame in range(1, scene.frame_end+1):
        scene.frame_set(frame)
        a, b = points(body), points(sword)
        for side in feet:
            feet[side][frame] = a[soles[side]]
        low.append([a[:, 2].min(), b[:, 2].min(), b[weapon == "Blade", 2].min()])
        joint = wrist(a)
        if joint.overlap(palm(a)) and (joint.overlap(cuff(a)) or joint.overlap(bracer(a))):
            attached += 1
        pairs = tree(a, bf).overlap(tree(b, sf))
        contact = {(labels[bf[i][0]], weapon[sf[j][0]]) for i, j in pairs}
        hits.update(set(p for p, q in contact))
        if not level:
            check(len([p for p, q in contact if p.startswith("Grasp")]) >= 4
                  and any(p == "Gripping thumb" for p, q in contact), f"fingers {frame}")
        check(any(p == "Palm" for p, q in contact), f"{level} grip {frame}")
        check(all((p.startswith("Grasp") or p in ("Palm", "Gripping thumb"))
                  and q.split(".")[0] in ("Leather grip", "Grip wrap", "Gold collar", "Pommel") for p, q in contact), f"{level} collision {frame}")
        pose = arm.pose.bones
        grip = np.array(pose["hand_r"].head)
        forearm = grip - np.array(pose["lowerarm_r"].head)
        blade = b[weapon == "Blade"]
        direction = blade[np.linalg.norm(blade - grip, axis=1).argmax()] - grip
        cosine = np.dot(forearm, direction) / (np.linalg.norm(forearm) * np.linalg.norm(direction))
        angles.append(float(np.degrees(np.arccos(np.clip(cosine, -1, 1)))))
        root.append(pose["root"].head.length)
        silhouettes.append(np.r_[a.min(axis=0), a.max(axis=0)])
        drift.append((pose["hand_r"].head-pose["sword_r"].head).length)
        if frame == 266:
            tip = b[weapon == "Blade"]
            strike = tip[tip[:, 1].argmin()].tolist()
    if level == 0:
        baseline = np.array(silhouettes)
    bound_change = np.abs(np.array(silhouettes) - baseline).max(axis=0)
    check(attached == scene.frame_end, coll.name + " wrist attachment")

    check(max(root) < .001, coll.name + " root")
    check(np.min(low) > -.001, coll.name + " ground")
    check(len(bf)+len(sf) <= limit, coll.name + " budget")
    check(max(drift) < .001, coll.name + " pivot")
    print(coll.name, hits, np.min(low, axis=0), len(errors), errors[-3:], flush=True)

    gaits = {}
    for move, (start, duration) in gait_cycles.items():
        # The boundary can belong to the previous NLA action. Wrap within one full repeat.
        cycle = list(range(start + 1, start + duration + 1))
        fps = scene.render.fps
        speed = (130 if move == "Walk" else 300) * 1.03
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
            stats[side] = {"planted_timeline": contact, "cm_per_s": round(float(np.median(speeds)), 3),
                           "max_plant_drift_cm_per_frame": round(float(max(drift, default=0)), 6),
                           "support_frames": len(contact)}
        gaits[move] = stats
    report["levels"][coll.name] = dict(body=len(bf), sword=len(sf), total=len(bf)+len(sf),
        floor_cm=dict(zip(["body", "sword", "blade"], np.min(low, axis=0).tolist())),
        max_body_bounds_change_cm=bound_change.tolist(), root_offset_cm=max(root),
        bind_height_cm=max(v.co.z for v in body.data.vertices),
        wrist_attached_frames=attached, forearm_to_blade_degrees=[min(angles), max(angles)],
        strike_tip_cm=strike, contact_frames=dict(sorted(hits.items())), pivot_drift_cm=max(drift), gaits=gaits)
    coll.hide_viewport = level != 0
print(len(errors), errors[:10])
report["errors"] = errors
path.with_suffix(".motion.json").write_text(json.dumps(report, indent=2)+"\n")
assert not errors
