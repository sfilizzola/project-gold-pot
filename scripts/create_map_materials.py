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

# Vertex colour: R meadow, G dry grass, B dirt, A forest floor. The earth texture's brightness frays the edge of
# the dirt, only where the weights are mixed, so roads and beds stay wholly dirt and meadow stays wholly grass.
GROUND_CODE = (PROJECT_CODE + layer_code("G", "GrassColorTex", "GrassNormalTex", "GrassRoughTex", "Weights.b < 1")
               + layer_code("E", "EarthColorTex", "EarthNormalTex", "EarthRoughTex", "Weights.b > 0")
               + macro_code("GrassColorTex") + """
float B = saturate(Weights.b + (EV - 1) * Weights.b * (1 - Weights.b) * 2);
float3 Grass = (MeadowColor * Weights.r + DryColor * Weights.g) / max(Weights.r + Weights.g, 0.001);
OutNormal = normalize(lerp(GN, EN, B));
OutRough = saturate(RoughBase + lerp(GR, ER, B) * RoughStrength);
float3 Base = lerp(Grass * lerp(1, GV, VarStrength), DirtColor * lerp(1, EV, VarStrength), B) * lerp(1, M, MacroStrength);
return saturate(Base * lerp(float3(1, 1, 1), float3(0.58, 0.64, 0.50), ForestMask));
""")

MAX_REVEAL_SPOTS = 16
FOREST_INSTANCES = {
    "Needles": ("Foliage", {"Scale": 150.0}),
    "Tips": ("Foliage", {"Scale": 150.0}),
    "Timber": ("Bark", {"Scale": 100.0}),
}

FOREST_SPOTS_INIT = ", ".join(f"RevealSpot{i}" for i in range(MAX_REVEAL_SPOTS))
FOREST_CODE = (PROJECT_CODE + layer_code("S", "ColorTex", "NormalTex", "RoughTex", "true") + macro_code("ColorTex") + f"""
OutNormal = normalize(SN);
OutRough = saturate(RoughBase + SR * RoughStrength);
float Mask = 1.0;
if (length(P - CamPos) < 100.0)
{{
    Mask = 0.0;
}}
else [branch] if (SpotCount > 0.5)
{{
    float3 Spots[{MAX_REVEAL_SPOTS}] = {{ {FOREST_SPOTS_INIT} }};
    float MaxOpen = 0.0;
    int Count = min((int)(SpotCount + 0.5), {MAX_REVEAL_SPOTS});
    for (int i = 0; i < Count; ++i)
    {{
        float3 Spot = Spots[i];
        float3 V = Spot - CamPos;
        float V2 = max(dot(V, V), 1.0);
        float t = saturate(dot(P - CamPos, V) / V2);
        float ConeR = lerp(80.0, RevealRadius, t);
        float ConeD = length(P - (CamPos + V * t));
        float ConeOpen = t > 0.04 ? (1.0 - smoothstep(ConeR * 0.45, ConeR, ConeD)) : 0.0;
        float HaloOpen = 1.0 - smoothstep(RevealRadius * 0.45, RevealRadius * 0.85, length(P - Spot));
        MaxOpen = max(MaxOpen, max(ConeOpen, HaloOpen));
    }}
    if (MaxOpen > 0.01)
    {{
        static const float Bayer[16] = {{
            0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
           12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
            3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
           15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0
        }};
        int2 Pix = int2(floor(Parameters.SvPosition.xy)) & 3;
        float Threshold = Bayer[Pix.y * 4 + Pix.x] + (0.5 / 16.0);
        Mask = (1.0 - MaxOpen * 0.94) > Threshold ? 1.0 : 0.0;
    }}
}}
OutMask = Mask;
return saturate(Tint * Shade * lerp(1, SV, VarStrength) * lerp(1, M, MacroStrength));
""")


# Water. Vertex colour R is the depth (MapShapes::WaterDepthColour): 0.5 at the waterline, 100 cm over the range.
# Ripples are drifting value noise, worked out here because no texture of ours has waves in it. Colour goes from a
# pale shallow to a dark middle, with foam on the bank.
WATER_CODE = """
float Depth = (Weights.r - 0.5) * 100;

// Slope of smooth value noise at p: the derivative of the noise, so no height needs sampling twice.
struct FWave
{
    float Hash(float2 p) { p = frac(p * float2(0.1031, 0.1137)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
    float2 Slope(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        float2 u = f * f * (3 - 2 * f), du = 6 * f * (1 - f);
        float a = Hash(i), b = Hash(i + float2(1, 0)), c = Hash(i + float2(0, 1)), d = Hash(i + float2(1, 1));
        return du * float2(lerp(b - a, d - c, u.y), lerp(c - a, d - b, u.x));
    }
} Wave;
// Longer across than along, so the crests read as lines of ripple.
float2 A = Wave.Slope(P.xy * float2(1.0 / 190, 1.0 / 90) + Time * float2(0.22, 0.45));
float2 B = Wave.Slope(P.xy * float2(1.0 / 120, 1.0 / 55) - Time * float2(0.31, 0.38));
float2 C = Wave.Slope(P.xy / 420 + Time * float2(0.12, -0.09));
float2 Ripple = (A + B * 0.7 + C) * 0.4;

float3 Shallow = lerp(Color, float3(0.22, 0.36, 0.22), 0.55);
float3 Deep = Color * float3(0.12, 0.28, 0.5);
float3 Water = lerp(Shallow, Deep, smoothstep(2, 30, Depth + Ripple.x * 5));
// Light and dark bands where the ripples lean, so the surface reads from high above too.
float Lean = dot(Ripple, float2(0.6, 0.8));
Water *= 1 + Lean * 0.3;
Water += smoothstep(0.45, 0.95, Lean) * float3(0.07, 0.14, 0.17);

// A foam edge at the bank and a second line that laps in and out.
float Wobble = Ripple.y * 4;
float Edge = 1 - smoothstep(3, 7, Depth + Wobble);
float Lap = 9 + 3 * sin(Time * 1.3 + (P.x + P.y) / 260);
float Line = (1 - smoothstep(0.5, 2.5, abs(Depth + Wobble - Lap))) * 0.45;
float Foam = saturate(Edge + Line);

OutNormal = normalize(float3(-Ripple * 0.3 * (1 - Foam), 1));
OutRough = lerp(0.12, 0.8, Foam);
return saturate(lerp(Water, float3(0.62, 0.72, 0.72), Foam));
"""


# Mist over the water, from the same vertex colours. Soft patches that drift and change shape; gone at the waterline.
MIST_CODE = """
float2 Q = P.xy / 700 + Time * float2(0.02, 0.013);
Q += 0.6 * sin(Q.yx * 1.7 + Time * 0.05);
float Patches = sin(Q.x * 1.9) * sin(Q.y * 2.3) + 0.5 * sin(Q.x * 4.1 + 1.3) * sin(Q.y * 3.7 + 0.7);
float Depth = (Weights.r - 0.5) * 100;
OutOpacity = 0.25 * smoothstep(-1.2, 0.9, Patches) * smoothstep(0, 15, Depth);
return float3(0.62, 0.70, 0.76);
"""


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
    return library.load_asset(f"{ROOT}/T_{set_name}_{suffix}")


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
    vcol = node(material, unreal.MaterialExpressionVertexColor)
    inputs = [("P", node(material, unreal.MaterialExpressionWorldPosition), ""),
              ("N", node(material, unreal.MaterialExpressionVertexNormalWS), ""),
              ("Weights", vcol, ""),
              ("ForestMask", vcol, "A")]
    inputs += [(name, vector(material, name), "") for name in ("MeadowColor", "DryColor", "DirtColor")]
    for set_name in ("Grass", "Earth"):
        inputs += [(f"{set_name}{suffix}Tex", texture_parameter(material, f"{set_name}{suffix}Tex", set_name, suffix), "")
                   for suffix in IMPORT]
    inputs += [(name, scalar(material, name), "") for name in SCALARS]
    finish(material, custom(material, GROUND_CODE, inputs,
                            [("OutNormal", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                             ("OutRough", unreal.CustomMaterialOutputType.CMOT_FLOAT1)]))
    return material


def forest_material():
    material = fresh_material("M_MapForest")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("opacity_mask_clip_value", 0.5)
    material.set_editor_property("two_sided", True)
    inputs = [("P", node(material, unreal.MaterialExpressionWorldPosition), ""),
              ("N", node(material, unreal.MaterialExpressionVertexNormalWS), ""),
              ("Tint", vector(material, "Color"), ""),
              ("Shade", node(material, unreal.MaterialExpressionVertexColor), ""),
              ("CamPos", node(material, unreal.MaterialExpressionCameraPositionWS), ""),
              ("SpotCount", node(material, unreal.MaterialExpressionScalarParameter, parameter_name="SpotCount", default_value=0.0), ""),
              ("RevealRadius", node(material, unreal.MaterialExpressionScalarParameter, parameter_name="RevealRadius", default_value=300.0), ""),
              ("ColorTex", texture_parameter(material, "ColorTex", "Foliage", "Color"), ""),
              ("NormalTex", texture_parameter(material, "NormalTex", "Foliage", "Normal"), ""),
              ("RoughTex", texture_parameter(material, "RoughTex", "Foliage", "Rough"), "")]
    inputs += [(name, scalar(material, name), "") for name in SCALARS]
    for i in range(MAX_REVEAL_SPOTS):
        inputs.append((f"RevealSpot{i}", node(material, unreal.MaterialExpressionVectorParameter,
                                              parameter_name=f"RevealSpot{i}",
                                              default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)), ""))
    result = custom(material, FOREST_CODE, inputs,
                    [("OutNormal", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                     ("OutRough", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                     ("OutMask", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
    # Keep ground shadows solid while looking through the canopy.
    shadow_switch = node(material, unreal.MaterialExpressionShadowReplace)
    opaque = node(material, unreal.MaterialExpressionConstant, r=1.0)
    if not editing.connect_material_expressions(result, "OutMask", shadow_switch, "Default"):
        raise RuntimeError("cannot connect forest mask to shadow switch")
    if not editing.connect_material_expressions(opaque, "", shadow_switch, "Shadow"):
        raise RuntimeError("cannot connect opaque shadow to shadow switch")
    if not editing.connect_material_property(shadow_switch, "", unreal.MaterialProperty.MP_OPACITY_MASK):
        raise RuntimeError("cannot connect opacity mask")
    finish(material, result)
    return material


def water_material():
    material = fresh_material("M_MapWater")
    inputs = [("P", node(material, unreal.MaterialExpressionWorldPosition), ""),
              ("Time", node(material, unreal.MaterialExpressionTime), ""),
              ("Color", vector(material, "Color"), ""),
              ("Weights", node(material, unreal.MaterialExpressionVertexColor), "")]
    finish(material, custom(material, WATER_CODE, inputs,
                            [("OutNormal", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                             ("OutRough", unreal.CustomMaterialOutputType.CMOT_FLOAT1)]))
    return material


def mist_material():
    material = fresh_material("M_MapMist")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    inputs = [("P", node(material, unreal.MaterialExpressionWorldPosition), ""),
              ("Time", node(material, unreal.MaterialExpressionTime), ""),
              ("Weights", node(material, unreal.MaterialExpressionVertexColor), "")]
    result = custom(material, MIST_CODE, inputs, [("OutOpacity", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
    # Thins out where a figure or the bank stands in it, instead of cutting it with a line.
    fade = node(material, unreal.MaterialExpressionDepthFade, fade_distance_default=30.0)
    if not editing.connect_material_expressions(result, "OutOpacity", fade, "Opacity"):
        raise RuntimeError("cannot connect the mist's fade")
    for source, output, target in ((result, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                                   (fade, "", unreal.MaterialProperty.MP_OPACITY)):
        if not editing.connect_material_property(source, output, target):
            raise RuntimeError(f"cannot connect {target}")
    library.save_loaded_asset(material, only_if_is_dirty=False)


def instance(name, parent):
    path = f"{ROOT}/{name}"
    if library.does_asset_exist(path):
        made = library.load_asset(path)
    else:
        made = assets.create_asset(name, ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    editing.set_material_instance_parent(made, parent)
    editing.clear_all_material_instance_parameters(made)
    return made


def surface_instances(parent, table=INSTANCES, prefix="MI_Map_"):
    for colour, (set_name, values) in table.items():
        made = instance(f"{prefix}{colour}", parent)
        for suffix in IMPORT:
            editing.set_material_instance_texture_parameter_value(made, f"{suffix}Tex", texture(set_name, suffix))
        for key, value in values.items():
            editing.set_material_instance_scalar_parameter_value(made, key, value)
        editing.update_material_instance(made)
        library.save_loaded_asset(made, only_if_is_dirty=False)
        print(f"instance {prefix}{colour}: {set_name}")


import_textures()
surface_instances(surface_material())
surface_instances(forest_material(), FOREST_INSTANCES, "MI_MapForest_")
# The water's palette entry has a material of its own.
library.save_loaded_asset(instance("MI_Map_Pool", water_material()), only_if_is_dirty=False)
library.save_loaded_asset(instance("MI_Map_Ground", ground_material()), only_if_is_dirty=False)
mist_material()
print("map materials built")
