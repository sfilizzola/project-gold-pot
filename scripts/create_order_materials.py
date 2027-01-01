"""Rebuild the order marks with scripts/ue py scripts/create_order_materials.py."""
import unreal as u

edit = u.MaterialEditingLibrary
folder = "/Game/UI/Materials"


def build(name, flag):
    path = folder + "/" + name
    if u.EditorAssetLibrary.does_asset_exist(path):
        material = u.load_asset(path)
        edit.delete_all_material_expressions(material)
    else:
        material = u.AssetToolsHelpers.get_asset_tools().create_asset(
            name, folder, u.Material, u.MaterialFactoryNew())
    material.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("disable_depth_test", flag)

    def node(kind, x, y, **props):
        expr = edit.create_material_expression(material, getattr(u, "MaterialExpression" + kind), x, y)
        for key, value in props.items():
            expr.set_editor_property(key, value)
        return expr

    def wire(src, dest, pin, output=""):
        if not edit.connect_material_expressions(src, output, dest, pin):
            raise RuntimeError("Cannot connect " + pin)

    vertex = node("VertexColor", -500, -100)
    if not edit.connect_material_property(vertex, "", u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Missing emissive")
    opacity, channel = vertex, "A"
    if flag:
        delta = node("Subtract", -1020, 250)
        wire(node("SceneDepth", -1280, 200), delta, "A")
        wire(node("PixelDepth", -1280, 400), delta, "B")
        scaled = node("Multiply", -820, 250, const_b=0.1)
        wire(delta, scaled, "A")
        amount = node("Saturate", -620, 250)
        wire(scaled, amount, "")
        visible = node("LinearInterpolate", -420, 250, const_a=0.35, const_b=1.0)
        wire(amount, visible, "Alpha")
        opacity, channel = node("Multiply", -200, 80), ""
        wire(vertex, opacity, "A", "A")
        wire(visible, opacity, "B")
    if not edit.connect_material_property(opacity, channel, u.MaterialProperty.MP_OPACITY):
        raise RuntimeError("Missing opacity")
    if not u.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError(path)
    u.log("saved " + path)


build("M_OrderLine", False)
build("M_OrderFlag", True)
