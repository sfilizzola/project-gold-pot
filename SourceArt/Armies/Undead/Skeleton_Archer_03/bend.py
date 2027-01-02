"""Stage 3 bend test: four stress poses, checked and rendered from three sides. Poses are not saved.
Blender --background Skeleton_Archer_03.blend --python bend.py"""
import bpy, json, math, os, sys
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from posing import *

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Previews", "raw")
scene = bpy.context.scene


def neutral():
    restring()
    hold_arrow()


def crouch():
    PB["pelvis"].location = DB["pelvis"].matrix_local.to_3x3().inverted() @ Vector((0, 6, -30))
    for bone, angle in (("spine_01", 16), ("spine_02", 14), ("neck_01", -12), ("head", -10)):
        turn(bone, Matrix.Rotation(math.radians(angle), 3, "X").to_quaternion())
    for s, out in (("r", -1), ("l", 1)):
        foot = PB["foot_" + s]
        reach("thigh_" + s, "calf_" + s, rest_head["foot_" + s], (out * .25, -1, 0))
        aim(foot.name, rest_tail[foot.name] - rest_head[foot.name])
    restring()
    hold_arrow()


def overhead():
    for s, out in (("r", -1), ("l", 1)):
        turn("clavicle_" + s, Matrix.Rotation(math.radians(-18 * out), 3, "Y").to_quaternion())
        aim("upperarm_" + s, (out * .45, -.1, .9))
        aim("lowerarm_" + s, (out * .15, -.15, 1))
    restring()
    hold_arrow()


def twist():
    for bone, angle in (("spine_01", 24), ("spine_02", 28), ("neck_01", -16), ("head", -20)):
        turn(bone, Matrix.Rotation(math.radians(angle), 3, "Z").to_quaternion())
    restring()
    hold_arrow()


def draw():
    # stand side on, head towards the target
    for bone, angle in (("spine_01", -35), ("spine_02", -40), ("neck_01", 30), ("head", 45)):
        turn(bone, Matrix.Rotation(math.radians(angle), 3, "Z").to_quaternion())
    update()
    # turn the wrist until the bow stands upright with the string towards the face
    # the grip goes straight ahead of the chin, a little to the draw side, so the string clears the skull
    update()
    anchor = PB["head"].head + Vector((-13, -6, 1))
    goal = Vector((anchor.x, PB["upperarm_l"].head.y - 50, anchor.z - 6))   # the arrow rests above the fist
    wrist = goal.copy()
    for _ in range(4):      # turning the wrist moves the grip, so close in on it
        reach("upperarm_l", "lowerarm_l", wrist, (1, 0, -.4))
        now = bow_frame(carried("bow_l", rest_head["bow_l"]), carried("limb_top", rest_tail["string_top"]),
                    carried("limb_base", rest_tail["string_base"]), carried("bow_l", rest_head["string_top"]))
        want = Matrix((Vector((0, 1, 0)).cross(Vector((0, 0, 1))), Vector((0, 1, 0)), Vector((0, 0, 1)))).transposed()
        turn("hand_l", (want @ now.inverted()).to_quaternion())
        wrist += goal - carried("bow_l", rest_head["bow_l"])
    for s, tilt in (("top", 1), ("base", -1)):      # the limbs give under the pull
        turn("limb_" + s, Matrix.Rotation(math.radians(-9 * tilt), 3, "X").to_quaternion())
    update()
    grip = carried("bow_l", rest_head["bow_l"])
    nock = Vector((grip.x, anchor.y, grip.z + 6))
    reach("upperarm_r", "lowerarm_r", nock + Vector((-3, 9, -1)), (-.6, 1, .25))
    aim("hand_r", nock - PB["hand_r"].head)
    restring(nock)
    stretch("arrow", nock, nock + Vector((0, -1, 0)) * DB["arrow"].length)


scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light, sh.color_type, sh.show_cavity = "STUDIO", "VERTEX", True
scene.view_settings.view_transform = "Standard"
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.resolution_x, scene.render.resolution_y = 700, 900
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type, cam.data.ortho_scale = "ORTHO", 300
cam.data.clip_end = 10000

report = {}
for pose in (neutral, crouch, overhead, twist, draw):
    reset()
    pose()
    shape = posed()
    name = pose.__name__
    low = min(v.z for verts, _, _ in shape.values() for v in verts)
    tips = {s: carried("limb_" + s, rest_tail["string_" + s]) for s in ("top", "base")}
    loose = max((PB["string_" + s].tail - tip).length for s, tip in tips.items())
    gap = (carried("hand_l", rest_head["bow_l"]) - PB["bow_l"].head).length
    report[name] = {
        "lowest_point_cm": round(low, 2), "string_off_limb_tip_cm": round(loose, 2), "bow_off_hand_cm": round(gap, 2),
        "bow_through": crossings(shape, "Bow", {"hand_l", "lowerarm_l"}),
        "string_through": crossings(shape, "String", {"hand_r", "fingers_r", "hand_l", "lowerarm_l"}),
        "arrow_through": crossings(shape, "Arrow", {"hand_r", "fingers_r", "lowerarm_r", "hand_l"}),
    }
    print(name, report[name])
    for view, az in (("a", 20), ("b", 90), ("c", -100)):
        a = math.radians(az)
        target = Vector((0, -10, 118))
        cam.location = target + Vector((math.sin(a), -math.cos(a), .12)) * 900
        cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(OUT, f"{name}_{view}.png")
        bpy.ops.render.render(write_still=True)

json.dump(report, open(os.path.join(HERE, "bend.checks.json"), "w"), indent=2)
for name, r in report.items():
    assert r["lowest_point_cm"] > -1.5 and r["string_off_limb_tip_cm"] < .5 and r["bow_off_hand_cm"] < .1, (name, r)
print("BEND PASS")
