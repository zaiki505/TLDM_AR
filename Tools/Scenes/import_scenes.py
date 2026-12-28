"""Imports the scenes in the source folder beside this script into /Game/Scenes and builds their materials.
Safe to run again after build_scenes.py has made new files.

UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<full path to this file>"
    -EnablePlugins=PythonScriptPlugin -unattended -nosplash
"""
import json
import os
import unreal

FOLDER = "/Game/Scenes"
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "source")
SCENES = ["Harbour", "FlightDeck", "Airstrip"]

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty


def must(ok, what):
    if not ok:
        raise RuntimeError("TLDM scenes: " + what)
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


def import_texture(name, color):
    texture = run_import(name + ".png", name)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    texture.set_editor_property("srgb", color)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    texture.set_editor_property("never_stream", True)  # sharp from the first frame, like the vehicles
    save(name)


class Graph:
    """A material made from nodes. Unlit: the light is already in the pictures."""
    def __init__(self, name, two_sided=False):
        self.name = name
        path = FOLDER + "/" + name
        if assets.does_asset_exist(path):
            self.m = assets.load_asset(path)
            lib.delete_all_material_expressions(self.m)
        else:
            self.m = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        must(self.m, "could not create " + path)
        self.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        self.m.set_editor_property("two_sided", two_sided)

    def node(self, kind, x, y, **props):
        n = lib.create_material_expression(self.m, kind, x, y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n

    def link(self, a, out, b, pin):
        must(lib.connect_material_expressions(a, out, b, pin), self.name + ": link to " + pin)

    def custom(self, filename, inputs, x, y):
        entries = []
        for pin in inputs:
            entry = unreal.CustomInput()
            entry.set_editor_property("input_name", pin)
            entries.append(entry)
        with open(os.path.join(HERE, filename), encoding="utf-8") as f:
            code = f.read()
        n = self.node(unreal.MaterialExpressionCustom, x, y, inputs=entries, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                      code=code, description=filename)
        for pin, (source, out) in inputs.items():
            self.link(source, out, n, pin)
        return n

    def texture(self, parameter, name, color, y, coordinates=None):
        S = unreal.MaterialSamplerType
        n = self.node(unreal.MaterialExpressionTextureSampleParameter2D, -1100, y, parameter_name=parameter, texture=load(name),
                      sampler_type=S.SAMPLERTYPE_COLOR if color else S.SAMPLERTYPE_LINEAR_COLOR)
        if coordinates:
            self.link(coordinates, "", n, "UVs")
        return n

    def scalar(self, name, value, y):
        return self.node(unreal.MaterialExpressionScalarParameter, -700, y, parameter_name=name, default_value=value)

    def finish(self, source, out=""):
        tone = self.custom("SceneTone.hlsl", {"Base": (source, out), "Gain": (self.scalar("Gain", 1.0, 900), "")}, -200, 0)
        must(lib.connect_material_property(tone, "", P.MP_EMISSIVE_COLOR), self.name + ": output")
        lib.recompile_material(self.m)
        save(self.name)
        return self.m


def build_masters():
    first = "T_Harbour_Props_D"
    plain = Graph("M_TldmScene")
    plain.finish(plain.texture("Base", first, True, 0), "RGB")

    plants = Graph("M_TldmScenePlants", True)
    plants.finish(plants.texture("Base", "T_ScenePlants_D", True, 0), "RGB")

    land = Graph("M_TldmSceneLand")
    uv = land.node(unreal.MaterialExpressionTextureCoordinate, -1400, 300, coordinate_index=1)
    colour = land.node(unreal.MaterialExpressionVertexColor, -1100, 600)
    land.finish(land.custom("SceneLand.hlsl", {
        "Base": (land.texture("Base", "T_Harbour_Ground_D", True, 0), "RGB"),
        "Detail": (land.texture("Detail", "T_SceneDetail", False, 300, uv), "RGB"),
        "Weight": (colour, ""), "Amount": (land.scalar("Amount", 1.7, 700), "")}, -500, 0))

    sea = Graph("M_TldmSceneSea")
    waves = []
    for i, (tiling, sx, sy) in enumerate(((1.0, .010, .006), (2.63, -.013, .017))):
        uv = sea.node(unreal.MaterialExpressionTextureCoordinate, -1700, i * 300, u_tiling=tiling, v_tiling=tiling)
        pan = sea.node(unreal.MaterialExpressionPanner, -1400, i * 300, speed_x=sx, speed_y=sy)
        sea.link(uv, "", pan, "Coordinate")
        waves.append(sea.texture("Waves" + "AB"[i], "T_SceneWaves", False, i * 300, pan))
    sea.finish(sea.custom("SceneSea.hlsl", {
        "A": (waves[0], "RGB"), "B": (waves[1], "RGB"), "V": (sea.node(unreal.MaterialExpressionCameraVectorWS, -1100, 600), ""),
        "Weight": (sea.node(unreal.MaterialExpressionVertexColor, -1100, 750), "")}, -500, 0))


def instance(name, master, texture):
    path = FOLDER + "/" + name
    one = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    must(one, "could not create " + path)
    lib.set_material_instance_parent(one, load(master))
    lib.set_material_instance_texture_parameter_value(one, "Base", load(texture))
    lib.update_material_instance(one)
    save(name)
    return one


def import_mesh(info, material):
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                       ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH), ("automated_import_should_detect_type", False)):
        ui.set_editor_property(key, value)
    data = ui.static_mesh_import_data
    for key, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                       ("build_nanite", False), ("remove_degenerates", False), ("convert_scene", True), ("convert_scene_unit", True), ("force_front_x_axis", False),
                       ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE),
                       ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        data.set_editor_property(key, value)
    name = info["mesh"]
    mesh = run_import(name + ".fbx", name, ui)
    editor = must(unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem), "no static mesh editor")
    settings = editor.get_lod_build_settings(mesh, 0)
    settings.set_editor_property("use_full_precision_u_vs", True)  # the detail picture repeats many times over a large mesh
    editor.set_lod_build_settings(mesh, 0, settings)
    for slot in range(len(mesh.static_materials)):
        mesh.set_material(slot, material)
    save(name)
    box = mesh.get_bounding_box()  # Y changes sign between Blender and Unreal
    want = [info["min"][0], -info["max"][1], info["min"][2], info["max"][0], -info["min"][1], info["max"][2]]
    got = [box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z]
    must(all(abs(a - b) < 1.5 for a, b in zip(want, got)), "{} has the wrong size or direction: {} instead of {}".format(name, got, want))
    unreal.log("TLDM scenes: {} ok, {} triangles".format(name, mesh.get_num_triangles(0)))


def read(name):
    with open(os.path.join(SOURCE, name + ".json"), encoding="utf-8") as f:
        return json.load(f)


unreal.load_module("StaticMeshEditor")
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game"], True)
for file, colour in (("T_SceneSky_D", True), ("T_ScenePlants_D", True), ("T_SceneDetail", False), ("T_SceneWaves", False)):
    import_texture(file, colour)
for scene in SCENES:
    for part in read(scene):
        if part in ("Ground", "Far", "Props", "Super"):
            import_texture("T_{}_{}_D".format(scene, part), True)
build_masters()
import_mesh(read("Shared")["Sky"], instance("MI_SceneSky", "M_TldmScene", "T_SceneSky_D"))
for scene in SCENES:
    for part, info in read(scene).items():
        if part == "scale":
            continue
        if part == "Trees":
            material = load("M_TldmScenePlants")
        elif part == "Sea":
            material = load("M_TldmSceneSea")
        else:
            material = instance("MI_{}_{}".format(scene, part), "M_TldmSceneLand" if part in ("Ground", "Far") else "M_TldmScene", "T_{}_{}_D".format(scene, part))
        import_mesh(info, material)
unreal.log("TLDM scenes: all done")
