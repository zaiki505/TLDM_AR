"""Builds /Game/UI/Materials/M_TldmGlass from TldmGlass.hlsl. Safe to run again after editing the HLSL.

UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<full path to this file>"
    -EnablePlugins=PythonScriptPlugin -unattended -nosplash
"""
import os
import unreal

FOLDER, NAME = "/Game/UI/Materials", "M_TldmGlass"
PATH = FOLDER + "/" + NAME
BUFFER = "/Engine/EngineResources/SlatePost0_RT"

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary


def must(ok, what):
    if not ok:
        raise RuntimeError("TLDM glass material: " + what)


with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "TldmGlass.hlsl"), encoding="utf-8") as f:
    code = f.read()

# A command-line run has not scanned the content folders yet.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)
material = assets.load_asset(PATH) if assets.does_asset_exist(PATH) else None
if material:
    lib.delete_all_material_expressions(material)
else:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
must(material, "could not create the asset")
material.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

names = ["UV", "Tex", "Quad", "Shape", "Look", "Tint", "Lens", "LensTint", "State", "Drop", "Flat"]
custom = lib.create_material_expression(material, unreal.MaterialExpressionCustom, -400, 0)
inputs = []
for n in names:
    entry = unreal.CustomInput()
    entry.set_editor_property("input_name", n)
    inputs.append(entry)
custom.set_editor_property("inputs", inputs)
custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
custom.set_editor_property("description", "TldmGlass")
custom.set_editor_property("code", code)

uv = lib.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, -200)
must(lib.connect_material_expressions(uv, "", custom, "UV"), "UV")

texture = unreal.load_object(None, BUFFER + "." + BUFFER.rsplit("/", 1)[1])
must(texture, "missing " + BUFFER)
tex = lib.create_material_expression(material, unreal.MaterialExpressionTextureObject, -900, -50)
tex.set_editor_property("texture", texture)
tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
must(lib.connect_material_expressions(tex, "", custom, "Tex"), "Tex")

defaults = {
    "Quad": unreal.LinearColor(1000, 252, 1, 0),
    "Shape": unreal.LinearColor(0, 0, 440, 66),
    "Look": unreal.LinearColor(66, 2.13, 0, 0),
    "Tint": unreal.LinearColor(0, 0, 0, 0),
    "Lens": unreal.LinearColor(0, 0, 0, 0),
    "LensTint": unreal.LinearColor(0, 0, 0, 0),
    "State": unreal.LinearColor(0, 0, 0, 0),
    "Drop": unreal.LinearColor(0, 0, 0, 0),
    "Flat": unreal.LinearColor(0, 0, 0, 0),
}
for row, (n, value) in enumerate(defaults.items()):
    param = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -1100, 150 + row * 220)
    param.set_editor_property("parameter_name", n)
    param.set_editor_property("default_value", value)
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
must(assets.save_asset(PATH, only_if_is_dirty=False), "could not save")
unreal.log("TLDM glass material saved: " + PATH)
