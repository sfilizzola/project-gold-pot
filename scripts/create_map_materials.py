"""Builds the surface textures, material and instances of the generated map in /Game/MapSurfaces.

Run: scripts/ue py scripts/create_map_materials.py
This script is the source of truth: it rebuilds the material graph and the instance values on every run, so change
them here. The palette colours are not here: AGeneratedMap sets "Color" from MapColourValue.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "MapTextures")
ROOT = "/Game/MapSurfaces"

assets = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
editing = unreal.MaterialEditingLibrary

# Map suffix -> (compression, sRGB).
IMPORT = {
    "Color": (unreal.TextureCompressionSettings.TC_DEFAULT, True),
    "Normal": (unreal.TextureCompressionSettings.TC_NORMALMAP, False),
    "Rough": (unreal.TextureCompressionSettings.TC_MASKS, False),
}

# Shared scalar parameters and their defaults.
SCALARS = {"Scale": 300.0, "NormalStrength": 1.0, "VarStrength": 0.5, "MacroScale": 1700.0,
           "MacroStrength": 0.25, "RoughBase": 0.9, "RoughStrength": 0.3}

# EMapColour name -> (texture set, values that differ from SCALARS).
INSTANCES = {
    "Meadow": ("Grass", {}),
    "DryGrass": ("Grass", {}),
    "Dirt": ("Earth", {}),
    "Stone": ("Stone", {"Scale": 250.0}),
    "Shadow": ("Stone", {"Scale": 250.0}),
    "Needles": ("Foliage", {"Scale": 150.0}),
    "Tips": ("Foliage", {"Scale": 150.0}),
    "Timber": ("Bark", {"Scale": 100.0}),
    # Still water: only a faint ripple.
    "Pool": ("Water", {"Scale": 600.0, "NormalStrength": 0.25, "VarStrength": 0.0, "MacroStrength": 0.0,
                       "RoughBase": 0.5, "RoughStrength": 0.0}),
}

# Textures are projected from world position along the three axes; the meshes have no UVs. Colour is the palette
# colour, made lighter or darker by the texture's brightness around its own mean (its smallest mip).
PROJECT_CODE = """
float3 W = max(pow(abs(N), 4) - 0.02, 0); W /= dot(W, 1);
float3 DX = ddx(P), DY = ddy(P);
float3 L = float3(0.299, 0.587, 0.114);
"""


def layer_code(p, colour, normal, rough, weight):
    """HLSL giving p+V (brightness), p+R (roughness above the mean) and p+N (world normal) of one texture set.
    Only the axes that show on a face are read, and nothing at all where weight is 0."""
    axes = "".join(f"""
    [branch] if (W.{axis} > 0)
    {{
        float2 UV = P.{plane} / Scale, GX = DX.{plane} / Scale, GY = DY.{plane} / Scale;
        {p}V += W.{axis} * dot(Texture2DSampleGrad({colour}, {colour}Sampler, UV, GX, GY).rgb, L) / {p}Mean;
        {p}R += W.{axis} * (Texture2DSampleGrad({rough}, {rough}Sampler, UV, GX, GY).r - {p}MeanRough);
        float3 T = UnpackNormalMap(Texture2DSampleGrad({normal}, {normal}Sampler, UV, GX, GY)).xyz;
        T.xy *= NormalStrength;
        {p}N += W.{axis} * float3(T.xy + N.{plane}, abs(T.z) * N.{axis}).{back};
    }}""" for axis, plane, back in (("x", "yz", "zxy"), ("y", "xz", "xzy"), ("z", "xy", "xyz")))
    return f"""
float {p}V = 1, {p}R = 0;
float3 {p}N = N;
[branch] if ({weight})
{{
    float {p}Mean = max(dot({colour}.SampleLevel({colour}Sampler, float2(0.5, 0.5), 16).rgb, L), 0.001);
    float {p}MeanRough = {rough}.SampleLevel({rough}Sampler, float2(0.5, 0.5), 16).r;
    {p}V = 0;
    {p}N = 0;{axes}
}}
"""


def macro_code(colour):
    return f"""
float M = 1;
[branch] if (MacroStrength > 0)
{{
    M = dot(Texture2DSample({colour}, {colour}Sampler, P.xy / MacroScale).rgb, L)
        / max(dot({colour}.SampleLevel({colour}Sampler, float2(0.5, 0.5), 16).rgb, L), 0.001);
}}
"""


SURFACE_CODE = (PROJECT_CODE + layer_code("S", "ColorTex", "NormalTex", "RoughTex", "true") + macro_code("ColorTex") + """
OutNormal = normalize(SN);
OutRough = saturate(RoughBase + SR * RoughStrength);
return saturate(Tint * Shade * lerp(1, SV, VarStrength) * lerp(1, M, MacroStrength));
""")

# Vertex colour: R meadow, G dry grass, B dirt. The earth texture's brightness frays the edge of the dirt, only
# where the weights are mixed, so roads and beds stay wholly dirt and meadow stays wholly grass.
GROUND_CODE = (PROJECT_CODE + layer_code("G", "GrassColorTex", "GrassNormalTex", "GrassRoughTex", "Weights.b < 1")
               + layer_code("E", "EarthColorTex", "EarthNormalTex", "EarthRoughTex", "Weights.b > 0")
               + macro_code("GrassColorTex") + """
float B = saturate(Weights.b + (EV - 1) * Weights.b * (1 - Weights.b) * 2);
float3 Grass = (MeadowColor * Weights.r + DryColor * Weights.g) / max(Weights.r + Weights.g, 0.001);
OutNormal = normalize(lerp(GN, EN, B));
OutRough = saturate(RoughBase + lerp(GR, ER, B) * RoughStrength);
return saturate(lerp(Grass * lerp(1, GV, VarStrength), DirtColor * lerp(1, EV, VarStrength), B) * lerp(1, M, MacroStrength));
""")


def import_textures():
    for name in sorted(os.listdir(SOURCE)):
        stem, ext = os.path.splitext(name)
        if ext.lower() != ".jpg":
            continue
        path = f"{ROOT}/{stem}"
        # Imported again every time, so that a changed source file reaches the asset.
        task = unreal.AssetImportTask()
        task.filename = os.path.join(SOURCE, name)
        task.destination_path = ROOT
        task.automated = True
        task.replace_existing = True
        task.save = False
        assets.import_asset_tasks([task])
        texture = library.load_asset(path)
        if not texture:
            raise RuntimeError(f"import failed: {name}")
        compression, srgb = IMPORT[stem.rsplit("_", 1)[1]]
        texture.set_editor_property("srgb", srgb)
        texture.set_editor_property("compression_settings", compression)
        library.save_asset(path, only_if_is_dirty=False)


def texture(set_name, suffix):
    # A set without this map (water has a normal only) borrows the grass one; its strengths zero it out.
    path = f"{ROOT}/T_{set_name}_{suffix}"
    return library.load_asset(path if library.does_asset_exist(path) else f"{ROOT}/T_Grass_{suffix}")


def fresh_material(name):
    path = f"{ROOT}/{name}"
    if library.does_asset_exist(path):
        material = library.load_asset(path)
        editing.delete_all_material_expressions(material)
        return material
    return assets.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())


def node(material, kind, **properties):
    expression = editing.create_material_expression(material, kind, -600, 0)
    for key, value in properties.items():
        expression.set_editor_property(key, value)
    return expression


def custom(material, code, inputs, outputs):
    """A Custom node: inputs is [(name, expression, output name)], outputs [(name, type)] beside the main float3."""
    expression = node(material, unreal.MaterialExpressionCustom, code=code,
                      output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    for name, _, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    expression.set_editor_property("inputs", pins)
    extra = []
    for name, kind in outputs:
        out = unreal.CustomOutput()
        out.set_editor_property("output_name", name)
        out.set_editor_property("output_type", kind)
        extra.append(out)
    expression.set_editor_property("additional_outputs", extra)
    for name, source, output in inputs:
        if not editing.connect_material_expressions(source, output, expression, name):
            raise RuntimeError(f"cannot connect {name}")
    return expression


def texture_parameter(material, parameter, set_name, suffix):
    sampler = {"Color": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
               "Normal": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
               "Rough": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}[suffix]
    return node(material, unreal.MaterialExpressionTextureObjectParameter, parameter_name=parameter,
                texture=texture(set_name, suffix), sampler_type=sampler)


def scalar(material, name):
    return node(material, unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])


def vector(material, name):
    return node(material, unreal.MaterialExpressionVectorParameter, parameter_name=name,
                default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1.0))


def finish(material, result):
    # The shader gives a world normal.
    material.set_editor_property("tangent_space_normal", False)
    for output, target in (("", unreal.MaterialProperty.MP_BASE_COLOR), ("OutNormal", unreal.MaterialProperty.MP_NORMAL),
                           ("OutRough", unreal.MaterialProperty.MP_ROUGHNESS)):
        if not editing.connect_material_property(result, output, target):
            raise RuntimeError(f"cannot connect output {output or 'colour'}")
    # No recompile_material: the headless editor has no renderer. The game compiles it when it loads it.
    library.save_loaded_asset(material, only_if_is_dirty=False)


def surface_material():
    material = fresh_material("M_MapSurface")
    inputs = [("P", node(material, unreal.MaterialExpressionWorldPosition), ""),
              ("N", node(material, unreal.MaterialExpressionVertexNormalWS), ""),
              ("Tint", vector(material, "Color"), ""),
              # Each object's own brightness.
              ("Shade", node(material, unreal.MaterialExpressionVertexColor), ""),
              ("ColorTex", texture_parameter(material, "ColorTex", "Grass", "Color"), ""),
              ("NormalTex", texture_parameter(material, "NormalTex", "Grass", "Normal"), ""),
              ("RoughTex", texture_parameter(material, "RoughTex", "Grass", "Rough"), "")]
    inputs += [(name, scalar(material, name), "") for name in SCALARS]
    finish(material, custom(material, SURFACE_CODE, inputs,
                            [("OutNormal", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                             ("OutRough", unreal.CustomMaterialOutputType.CMOT_FLOAT1)]))
    return material


def ground_material():
    material = fresh_material("M_MapGround")
    inputs = [("P", node(material, unreal.MaterialExpressionWorldPosition), ""),
              ("N", node(material, unreal.MaterialExpressionVertexNormalWS), ""),
              ("Weights", node(material, unreal.MaterialExpressionVertexColor), "")]
    inputs += [(name, vector(material, name), "") for name in ("MeadowColor", "DryColor", "DirtColor")]
    for set_name in ("Grass", "Earth"):
        inputs += [(f"{set_name}{suffix}Tex", texture_parameter(material, f"{set_name}{suffix}Tex", set_name, suffix), "")
                   for suffix in IMPORT]
    inputs += [(name, scalar(material, name), "") for name in SCALARS]
    finish(material, custom(material, GROUND_CODE, inputs,
                            [("OutNormal", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                             ("OutRough", unreal.CustomMaterialOutputType.CMOT_FLOAT1)]))
    return material


def instance(name, parent):
    path = f"{ROOT}/{name}"
    if library.does_asset_exist(path):
        made = library.load_asset(path)
    else:
        made = assets.create_asset(name, ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    editing.set_material_instance_parent(made, parent)
    editing.clear_all_material_instance_parameters(made)
    return made


def surface_instances(parent):
    for colour, (set_name, values) in INSTANCES.items():
        made = instance(f"MI_Map_{colour}", parent)
        for suffix in IMPORT:
            editing.set_material_instance_texture_parameter_value(made, f"{suffix}Tex", texture(set_name, suffix))
        for key, value in values.items():
            editing.set_material_instance_scalar_parameter_value(made, key, value)
        editing.update_material_instance(made)
        library.save_loaded_asset(made, only_if_is_dirty=False)
        print(f"instance {colour}: {set_name}")


import_textures()
surface_instances(surface_material())
library.save_loaded_asset(instance("MI_Map_Ground", ground_material()), only_if_is_dirty=False)
print("map materials built")
