"""Builds the UI materials in /Game/UI/Materials from the .hlsl files beside this script.
Safe to run again after editing the HLSL.

UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<full path to this file>"
    -EnablePlugins=PythonScriptPlugin -unattended -nosplash
"""
import os
import unreal

FOLDER = "/Game/UI/Materials"
BUFFER = "/Engine/EngineResources/SlatePost0_RT"

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary


def must(ok, what):
    if not ok:
        raise RuntimeError("TLDM UI material: " + what)


def build(name, source, params):
    """params: vector parameters and their defaults. Tex is the Slate buffer."""
    path = FOLDER + "/" + name
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), source), encoding="utf-8") as f:
        code = f.read()

    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    must(material, "could not create " + path)
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    custom = lib.create_material_expression(material, unreal.MaterialExpressionCustom, -400, 0)
    inputs = []
    for n in ["UV", "Tex"] + list(params):
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", n)
        inputs.append(entry)
    custom.set_editor_property("inputs", inputs)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property("description", name)
    custom.set_editor_property("code", code)

    uv = lib.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, -200)
    must(lib.connect_material_expressions(uv, "", custom, "UV"), "UV")

    tex = lib.create_material_expression(material, unreal.MaterialExpressionTextureObject, -900, -50)
    texture_path, sampler = BUFFER, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    texture = unreal.load_object(None, texture_path + "." + texture_path.rsplit("/", 1)[1])
    must(texture, "missing " + texture_path)
    tex.set_editor_property("texture", texture)
    tex.set_editor_property("sampler_type", sampler)
    must(lib.connect_material_expressions(tex, "", custom, "Tex"), "Tex")

    for row, (n, value) in enumerate(params.items()):
        param = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -1100, 150 + row * 220)
        param.set_editor_property("parameter_name", n)
        param.set_editor_property("default_value", unreal.LinearColor(*value))
        # The default pin carries RGB only, so add alpha back.
        join = lib.create_material_expression(material, unreal.MaterialExpressionAppendVector, -700, 150 + row * 220)
        must(lib.connect_material_expressions(param, "", join, "A"), n + " rgb")
        must(lib.connect_material_expressions(param, "A", join, "B"), n + " alpha")
        must(lib.connect_material_expressions(join, "", custom, n), n)

    for prop, on in ((unreal.MaterialProperty.MP_EMISSIVE_COLOR, "rgb"), (unreal.MaterialProperty.MP_OPACITY, "a")):
        mask = lib.create_material_expression(material, unreal.MaterialExpressionComponentMask, -100, 0 if on == "rgb" else 150)
        for channel in "rgba":
            mask.set_editor_property(channel, channel in on)
        must(lib.connect_material_expressions(custom, "", mask, ""), "mask " + on)
        must(lib.connect_material_property(mask, "", prop), "output " + on)

    lib.recompile_material(material)
    must(assets.save_asset(path, only_if_is_dirty=False), "could not save " + path)
    unreal.log("TLDM UI material saved: " + path)


def build_backdrop(name):
    """Unlit colour for the wall behind the preview model. Lights would shade it."""
    path = FOLDER + "/" + name
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    must(material, "could not create " + path)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    must(lib.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR), "backdrop colour")
    lib.recompile_material(material)
    must(assets.save_asset(path, only_if_is_dirty=False), "could not save " + path)
    unreal.log("TLDM UI material saved: " + path)


SKY = """
// The picture as it should look on screen, turned round through the filmic curve the renderer puts on it
// (Narkowicz' fit of ACES). Gain.x is the brightness measured on the finished picture.
// Seen is the picture in screen values. The renderer crushes dark colours more than the fit does, so those are lifted first.
float3 Seen = pow(max(Texture2DSample(Tex, TexSampler, UV).rgb, 0.0), 1.0 / 2.2);
Seen += float3(0.111, 0.118, 0.127) * exp(-Seen * Seen / 0.09);
float3 Y = min(pow(Seen, 2.2), 0.98);
float3 A = 2.43 * Y - 2.51;
float3 B = 0.59 * Y - 0.03;
float3 C = 0.14 * Y;
return (-B - sqrt(max(B * B - 4.0 * A * C, 0.0))) / (2.0 * A) * Gain;
"""


def build_sky(name):
    """Unlit picture for the wall behind the preview model, fixed to the frame. Lights would shade it."""
    path = FOLDER + "/" + name
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    must(material, "could not create " + path)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    custom = lib.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    inputs = []
    for n in ("UV", "Tex", "Gain"):
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", n)
        inputs.append(entry)
    custom.set_editor_property("inputs", inputs)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", name)
    custom.set_editor_property("code", SKY)

    screen = lib.create_material_expression(material, unreal.MaterialExpressionScreenPosition, -700, -200)
    must(lib.connect_material_expressions(screen, "ViewportUV", custom, "UV"), "sky UV")
    tex = lib.create_material_expression(material, unreal.MaterialExpressionTextureObjectParameter, -700, 0)
    tex.set_editor_property("parameter_name", "Picture")
    tex.set_editor_property("texture", unreal.load_object(None, "/Engine/EngineResources/DefaultTexture.DefaultTexture"))
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    must(lib.connect_material_expressions(tex, "", custom, "Tex"), "sky picture")
    gain = lib.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -700, 200)
    gain.set_editor_property("parameter_name", "Gain")
    gain.set_editor_property("default_value", 0.72)
    must(lib.connect_material_expressions(gain, "", custom, "Gain"), "sky gain")
    must(lib.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR), "sky output")
    lib.recompile_material(material)
    must(assets.save_asset(path, only_if_is_dirty=False), "could not save " + path)
    unreal.log("TLDM UI material saved: " + path)


def build_shadow(name):
    """Soft dark ellipse on the table under a vehicle in the camera view. The plane's edge is clear."""
    path = FOLDER + "/" + name
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if material:
        lib.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    must(material, "could not create " + path)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    color = lib.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -400, -200)
    color.set_editor_property("constant", unreal.LinearColor(0.004, 0.006, 0.01, 1))
    must(lib.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR), "shadow colour")
    uv = lib.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -700, 100)
    custom = lib.create_material_expression(material, unreal.MaterialExpressionCustom, -400, 100)
    entry = unreal.CustomInput()
    entry.set_editor_property("input_name", "UV")
    custom.set_editor_property("inputs", [entry])
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property("description", name)
    custom.set_editor_property("code", "float R = saturate(1.0 - length(UV - 0.5) * 2.0); return 0.6 * R * R * (3.0 - 2.0 * R);")
    must(lib.connect_material_expressions(uv, "", custom, "UV"), "shadow UV")
    must(lib.connect_material_property(custom, "", unreal.MaterialProperty.MP_OPACITY), "shadow opacity")
    lib.recompile_material(material)
    must(assets.save_asset(path, only_if_is_dirty=False), "could not save " + path)
    unreal.log("TLDM UI material saved: " + path)


# A command-line run has not scanned the content folders yet.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)

NONE = (0, 0, 0, 0)
build("M_TldmGlass", "TldmGlass.hlsl", {
    "Quad": (1000, 252, 1, 0),
    "Shape": (0, 0, 440, 66),
    "Look": (66, 2.13, 0, 0),
    "Tint": NONE,
    "Lens": NONE,
    "LensMore": NONE,
    "LensTint": NONE,
    "State": NONE,
    "Drop": NONE,
    "Blob0": NONE,
    "Blob1": NONE,
    "Blob2": NONE,
    "Blob3": NONE,
    "Blob4": NONE,
    "Blob5": NONE,
    "Flat": NONE,
})
build("M_TldmEdge", "TldmEdge.hlsl", {"Edge": (1, 64, 1, 1), "Flat": (0.95, 0.93, 0.89, 1)})
build_backdrop("M_TldmBackdrop")
build_sky("M_TldmSky")
build_shadow("M_TldmShadow")
