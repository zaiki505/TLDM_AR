"""Imports the vehicles in the source folder beside this script into /Game/Models and builds their materials.
Safe to run again after build_vehicles.py has made new files.

UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<full path to this file>"
    -EnablePlugins=PythonScriptPlugin -unattended -nosplash
"""
import json
import os
import unreal

FOLDER = "/Game/Models"
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "source")
VEHICLES = ["PatrolVessel", "Wasp", "TwinPioneer"]

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def must(ok, what):
    if not ok:
        raise RuntimeError("TLDM vehicles: " + what)
    return ok


def load(name):
    return must(assets.load_asset(FOLDER + "/" + name), "missing asset " + name)


def save(name):
    must(assets.save_asset(FOLDER + "/" + name, only_if_is_dirty=False), "could not save " + name)


def run_import(filename, name, options=None):
    path = os.path.join(SOURCE, filename)
    must(os.path.isfile(path), "missing file " + path)
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", FOLDER), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return load(name)


def import_textures(vehicle):
    C = unreal.TextureCompressionSettings
    for key, compression, srgb in (("D", C.TC_DEFAULT, True), ("M", C.TC_MASKS, False), ("N", C.TC_NORMALMAP, False)):
        name = "T_{}_{}".format(vehicle, key)
        texture = run_import(name + ".png", name)
        texture.set_editor_property("compression_settings", compression)
        texture.set_editor_property("srgb", srgb)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if key == "N" else unreal.TextureGroup.TEXTUREGROUP_WORLD)
        # The turntable on the exhibit page is a scene capture, which does not ask for sharper textures. Streamed ones
        # stay at 64 pixels there, and the red of the hull bleeds over the deck and windows.
        texture.set_editor_property("never_stream", True)
        if key == "N":
            texture.set_editor_property("flip_green_channel", False)  # already baked the DirectX way
        save(name)


def code(filename):
    with open(os.path.join(HERE, filename), encoding="utf-8") as f:
        return f.read()


def build_master():
    """One material for every vehicle. Each vehicle has an instance with its own textures."""
    name = "M_TldmVehicle"
    path = FOLDER + "/" + name
    if assets.does_asset_exist(path):
        material = assets.load_asset(path)
        lib.delete_all_material_expressions(material)
    else:
        material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    must(material, "could not create " + path)

    def node(kind, x, y, **props):
        n = lib.create_material_expression(material, kind, x, y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n

    def link(a, out, b, pin):
        must(lib.connect_material_expressions(a, out, b, pin), "link to " + pin)

    def custom(filename, names, kind, x, y):
        inputs = []
        for n in names:
            entry = unreal.CustomInput()
            entry.set_editor_property("input_name", n)
            inputs.append(entry)
        return node(unreal.MaterialExpressionCustom, x, y, inputs=inputs, output_type=kind, code=code(filename), description=filename)

    first = VEHICLES[0]
    S = unreal.MaterialSamplerType
    tex = {}
    for i, (key, sampler) in enumerate((("D", S.SAMPLERTYPE_COLOR), ("M", S.SAMPLERTYPE_MASKS), ("N", S.SAMPLERTYPE_NORMAL))):
        tex[key] = node(unreal.MaterialExpressionTextureSampleParameter2D, -1300, i * 300, parameter_name=key,
                        texture=load("T_{}_{}".format(first, key)), sampler_type=sampler)

    primary = node(unreal.MaterialExpressionVectorParameter, -1300, 900, parameter_name="SkinPrimary", default_value=unreal.LinearColor(.55, .58, .61, 1))
    secondary = node(unreal.MaterialExpressionVectorParameter, -1300, 1100, parameter_name="SkinSecondary", default_value=unreal.LinearColor(.02, .04, .18, 1))
    camo = node(unreal.MaterialExpressionScalarParameter, -1300, 1300, parameter_name="SkinCamouflage", default_value=0.0)
    metallic = node(unreal.MaterialExpressionScalarParameter, -1300, 1400, parameter_name="SkinMetallic", default_value=0.0)
    strength = node(unreal.MaterialExpressionScalarParameter, -1300, 1500, parameter_name="FillLight", default_value=1.0)

    def rgba(sample, y):
        join = node(unreal.MaterialExpressionAppendVector, -1000, y)
        link(sample, "RGB", join, "A")
        link(sample, "A", join, "B")
        return join

    base = custom("VehicleBase.hlsl", ["D", "M", "Primary", "Secondary", "Camo"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -650, 0)
    for source, pin in ((rgba(tex["D"], 0), "D"), (rgba(tex["M"], 300), "M"), (primary, "Primary"), (secondary, "Secondary"), (camo, "Camo")):
        link(source, "", base, pin)

    # metal parts keep their own value, painted areas take the skin's
    painted = node(unreal.MaterialExpressionAdd, -950, 500)
    link(tex["M"], "B", painted, "A")
    link(tex["M"], "A", painted, "B")
    shiny = node(unreal.MaterialExpressionMultiply, -800, 500)
    link(painted, "", shiny, "A")
    link(metallic, "", shiny, "B")
    metal = node(unreal.MaterialExpressionMax, -650, 450)
    link(tex["M"], "G", metal, "A")
    link(shiny, "", metal, "B")

    fill = custom("VehicleFill.hlsl", ["Base", "Rough", "Metal", "N", "V", "Strength"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -300, 700)
    normal = node(unreal.MaterialExpressionPixelNormalWS, -600, 800)
    view = node(unreal.MaterialExpressionCameraVectorWS, -600, 900)
    for source, out, pin in ((base, "", "Base"), (tex["M"], "R", "Rough"), (metal, "", "Metal"), (normal, "", "N"), (view, "", "V"), (strength, "", "Strength")):
        link(source, out, fill, pin)

    P = unreal.MaterialProperty
    for source, out, prop in ((base, "", P.MP_BASE_COLOR), (tex["M"], "R", P.MP_ROUGHNESS), (metal, "", P.MP_METALLIC),
                              (tex["N"], "RGB", P.MP_NORMAL), (fill, "", P.MP_EMISSIVE_COLOR)):
        must(lib.connect_material_property(source, out, prop), "output " + str(prop))
    lib.recompile_material(material)
    save(name)
    return material


def build_instance(vehicle, master):
    name = "MI_" + vehicle
    path = FOLDER + "/" + name
    instance = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    must(instance, "could not create " + path)
    lib.set_material_instance_parent(instance, master)
    for key in "DMN":
        lib.set_material_instance_texture_parameter_value(instance, key, load("T_{}_{}".format(vehicle, key)))
    lib.update_material_instance(instance)
    save(name)
    return instance


def import_meshes(vehicle, instance):
    with open(os.path.join(SOURCE, vehicle + ".json"), encoding="utf-8") as f:
        parts = json.load(f)
    editor = must(unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem), "no static mesh editor")
    for part, info in parts.items():
        ui = unreal.FbxImportUI()
        for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                           ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH), ("automated_import_should_detect_type", False)):
            ui.set_editor_property(key, value)
        data = ui.static_mesh_import_data
        for key, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                           ("build_nanite", False), ("remove_degenerates", False), ("convert_scene", True), ("convert_scene_unit", True), ("force_front_x_axis", False),
                           ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
            data.set_editor_property(key, value)
        name = info["mesh"]
        mesh = run_import(name + ".fbx", name, ui)
        for slot in range(len(mesh.static_materials)):
            mesh.set_material(slot, instance)

        # Lighter versions for when the model is small on the screen. Moving parts are light already.
        if part == "Body":
            options = unreal.StaticMeshReductionOptions()
            options.set_editor_property("auto_compute_lod_screen_size", False)
            levels = []
            for share, size in ((1.0, 1.0), (0.5, 0.35), (0.2, 0.15)):
                level = unreal.StaticMeshReductionSettings()
                level.set_editor_property("percent_triangles", share)
                level.set_editor_property("screen_size", size)
                levels.append(level)
            options.set_editor_property("reduction_settings", levels)
            must(editor.set_lods(mesh, options) == len(levels), "detail levels of " + name)
        save(name)

        # The app relies on size and orientation. Y changes sign between Blender and Unreal.
        box = mesh.get_bounding_box()
        want = [info["min"][0], -info["max"][1], info["min"][2], info["max"][0], -info["min"][1], info["max"][2]]
        got = [box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z]
        must(all(abs(a - b) < 1.5 for a, b in zip(want, got)), "{} has the wrong size or direction: {} instead of {}".format(name, got, want))
        unreal.log("TLDM vehicles: {} ok, {} triangles, {} detail levels".format(name, mesh.get_num_triangles(0), editor.get_lod_count(mesh)))


# A command-line run has not loaded the module that makes the detail levels, or scanned the content folders.
unreal.load_module("StaticMeshEditor")
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game"], True)
for v in VEHICLES:
    import_textures(v)
parent = build_master()
for v in VEHICLES:
    import_meshes(v, build_instance(v, parent))
unreal.log("TLDM vehicles: all done")
