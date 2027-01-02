"""Skeleton and weights. build_model.py calls skin() on the loose parts, then attach() on the joined meshes.
Bone names follow the Elf archers (SourceArt/Armies/Elves), less their cloak."""
import bpy

NAME = "SK_Skeleton_Archer_03"
# bone: parent, head, tail as (front x, side x, row) in drawing pixels
BONES = {
    "root": (None, None, None),
    "pelvis": ("root", (177, 165, 340), (178, 170, 310)),
    "spine_01": ("pelvis", (178, 170, 310), (178, 150, 262)),
    "spine_02": ("spine_01", (178, 150, 262), (176, 140, 180)),
    "neck_01": ("spine_02", (176, 145, 178), (176, 150, 145)),
    "head": ("neck_01", (176, 150, 145), (176, 150, 30)),
    "clavicle_r": ("spine_02", (170, 150, 190), (100, 145, 180)),
    "upperarm_r": ("clavicle_r", (100, 145, 180), (63, 126, 298)),
    "lowerarm_r": ("upperarm_r", (63, 126, 298), (30, 142, 402)),
    "hand_r": ("lowerarm_r", (30, 142, 402), (32, 150, 440)),
    "fingers_r": ("hand_r", (32, 165, 432), (62, 175, 448)),
    "thumb_r": ("hand_r", (45, 160, 410), (60, 175, 418)),
    "clavicle_l": ("spine_02", (182, 150, 190), (247, 152, 180)),
    "upperarm_l": ("clavicle_l", (247, 152, 180), (282, 228, 293)),
    "lowerarm_l": ("upperarm_l", (282, 228, 293), (345, 338, 295)),
    "hand_l": ("lowerarm_l", (345, 338, 295), (358, 368, 295)),
    "bow_l": ("hand_l", (354, 354, 295), (354, 354, 255)),
    "limb_top": ("bow_l", (353, 353, 240), (320, 330, 20)),
    "string_top": ("bow_l", (295.5, 290, 296), (292, 299, 62)),
    "limb_base": ("bow_l", (353, 353, 340), (325, 330, 575)),
    "string_base": ("bow_l", (295.5, 290, 296), (298, 299, 518)),
    "tabard": ("pelvis", (177, 115, 340), (177, 112, 480)),
    "thigh_r": ("pelvis", (123, 170, 362), (116, 157, 518)),
    "calf_r": ("thigh_r", (116, 157, 518), (100, 144, 690)),
    "foot_r": ("calf_r", (100, 144, 690), (90, 225, 740)),
    "thigh_l": ("pelvis", (231, 184, 362), (238, 167, 518)),
    "calf_l": ("thigh_l", (238, 167, 518), (251, 147, 690)),
    "foot_l": ("calf_l", (251, 147, 690), (270, 225, 740)),
    "arrow": ("root", (71, 172, 362), (48, 164, 590)),
    "point": ("arrow", (48, 164, 590), (48, 164, 632)),
}
# part name prefix -> the one bone it follows; the first match wins
RIGID = (
    ("ArrowHead", "point"), ("Arrow", "arrow"),
    ("Finger_R", "fingers_r"), ("Finger_L", "hand_l"), ("Thumb_L", "hand_l"), ("Hand_R", "hand_r"), ("Hand_L", "hand_l"),
    ("Bracer_R", "lowerarm_r"), ("Rim_R", "lowerarm_r"), ("Stud_L", "lowerarm_l"), ("Stud_", "lowerarm_r"),
    ("Bracer_L", "lowerarm_l"), ("Rim_L", "lowerarm_l"),
    ("UpperArm_R", "upperarm_r"), ("UpperArm_L", "upperarm_l"),
    ("Thigh_R", "thigh_r"), ("Thigh_L", "thigh_l"), ("Shin_R", "calf_r"), ("Shin_L", "calf_l"),
    ("Foot_R", "foot_r"), ("Foot_L", "foot_l"), ("Toe_R", "foot_r"), ("Toe_L", "foot_l"),
    ("Pelvis", "pelvis"), ("Neck", "neck_01"),
    ("Skull", "head"), ("Jaw", "head"), ("Eye", "head"), ("Glint", "head"), ("Brow", "head"), ("Cheek", "head"),
    ("Nose", "head"), ("Mouth", "head"), ("Tooth", "head"), ("Missing", "head"), ("Crack", "head"),
    ("Yoke", "spine_02"), ("Rib_", "spine_02"), ("Sternum", "spine_02"), ("Strap", "spine_02"),
    ("Scarf", "spine_02"), ("Wrap", "spine_02"), ("Quiver", "spine_02"), ("Fletch", "spine_02"),
)


def ramp(value, low, high):
    return min(1, max(0, (value - low) / (high - low)))


def weights(name, co, height):
    """{bone: weight} for a vertex of part `name`; `height(row)` turns a drawing row into z."""
    def blend(a, b, row_a, row_b):
        t = ramp(co.z, height(row_a), height(row_b))
        return {a: 1 - t, b: t}
    if name == "BowString":
        return {"string_top" if co.z > height(296) else "string_base": 1}
    if name.startswith(("Bow", "Grip")):
        if co.z > height(262):
            return blend("bow_l", "limb_top", 262, 220)
        return blend("bow_l", "limb_base", 318, 360)
    if name in ("Spine", "Chest_spine"):
        if co.z > height(285):
            return blend("spine_01", "spine_02", 285, 245)
        return blend("pelvis", "spine_01", 340, 300)
    if name.startswith("Cloth"):
        if co.z > height(340):
            return blend("pelvis", "spine_01", 340, 290)
        return blend("pelvis", "tabard", 340, 400)
    if name == "Shoulders":
        t = ramp(abs(co.x), 0, 8)
        return {"spine_02": 1 - t, "clavicle_l" if co.x > 0 else "clavicle_r": t}
    for prefix, bone in RIGID:
        if name.startswith(prefix):
            return {bone: 1}
    raise ValueError("no bone for part " + name)


def skin(parts, P):
    height = lambda row: P(0, 0, row).z
    for o in parts:
        groups = {}
        for v in o.data.vertices:
            for bone, w in weights(o.name, v.co, height).items():
                if w > 0:
                    if bone not in groups:
                        groups[bone] = o.vertex_groups.get(bone) or o.vertex_groups.new(name=bone)
                    groups[bone].add([v.index], w, "REPLACE")


def attach(meshes, P):
    data = bpy.data.armatures.new(NAME)
    rig = bpy.data.objects.new(NAME, data)
    collection = bpy.data.collections.new("RIG")
    bpy.context.scene.collection.children.link(collection)
    collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, head, tail) in BONES.items():
        b = data.edit_bones.new(name)
        b.head, b.tail = (P(*head), P(*tail)) if head else ((0, 0, 0), (0, 8, 0))
        if parent:
            b.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    for o in meshes:
        o.parent = rig
        o.modifiers.new("Armature", "ARMATURE").object = rig
        for v in o.data.vertices:
            assert 0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 1e-4, (o.name, v.index)
        assert all(g.name in data.bones for g in o.vertex_groups), o.name
