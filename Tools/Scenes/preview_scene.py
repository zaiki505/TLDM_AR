"""Pictures of a finished scene with its vehicle, as the app frames it, without Unreal.

    python3 preview_scene.py <scene> <folder with the built files> <picture.png> <turns> [scale] [pull back in cm] [vehicle.blend] [vehicle D texture]
turns: comma separated degrees.
"""
import importlib, json, math, os, sys
import bpy
import numpy as np
from mathutils import Matrix, Vector
import scene_lib as S
from build_scenes import NAMES, light

name, d, target, turns = sys.argv[1:5]
scale = float(sys.argv[5]) if len(sys.argv) > 5 else 1.0
pull = float(sys.argv[6]) if len(sys.argv) > 6 else 0.0
mod, tag = importlib.import_module(name), NAMES[name]
YAW, EYE, AIM, VS = {"harbour": (150, (-195, -55, 82), 34, .0222), "flight_deck": (0, (-192, -54, 84), 36, .07), "airstrip": (150, (-220, -70, 100), 40, .039)}[name]
S.lib.reset()
light(0)
bpy.data.objects.remove(bpy.data.objects["Sun"])
sc = bpy.context.scene
info = {**json.load(open(f"{d}/{tag}.json")), **json.load(open(f"{d}/Shared.json"))}
table = bpy.data.objects.new("table", None)
sc.collection.objects.link(table)


def nodes(mat):
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()
    return t


def tex(t, f, uv, data=False):
    n = t.nodes.new("ShaderNodeTexImage")
    n.image = bpy.data.images.load(f"{d}/{f}", check_existing=True)
    n.image.colorspace_settings.name = "Non-Color" if data else "sRGB"
    u = t.nodes.new("ShaderNodeUVMap")
    u.uv_map = uv
    t.links.new(u.outputs[0], n.inputs[0])
    return n


for key, part in info.items():
    if not isinstance(part, dict):
        continue
    bpy.ops.import_scene.fbx(filepath=f"{d}/{part['mesh']}.fbx")
    ob = bpy.context.selected_objects[0]
    ob.parent = table
    mat = bpy.data.materials.new(key)
    t = nodes(mat)
    out = t.nodes.new("ShaderNodeOutputMaterial")
    if key == "Sea":
        b = t.nodes.new("ShaderNodeBsdfPrincipled")
        b.inputs["Base Color"].default_value = (*S.lin("1E5F7E"), 1)
        b.inputs["Roughness"].default_value = .12
        b.inputs["IOR"].default_value = 1.33
        w = tex(t, "T_SceneWaves.png", "UVMap", True)
        bump = t.nodes.new("ShaderNodeBump")
        bump.inputs["Distance"].default_value = .02
        t.links.new(w.outputs[0], bump.inputs["Height"])
        t.links.new(bump.outputs[0], b.inputs["Normal"])
        t.links.new(b.outputs[0], out.inputs[0])
    else:
        f = "T_SceneSky_D.png" if key == "Sky" else "T_ScenePlants_D.png" if key == "Trees" else f"T_{tag}_{key}_D.png"
        c = tex(t, f, "UVMap").outputs[0]
        if key in ("Ground", "Far"):
            dt = tex(t, "T_SceneDetail.png", "Detail", True)
            vc = t.nodes.new("ShaderNodeVertexColor")
            vc.layer_name = ob.data.color_attributes[0].name
            dot = t.nodes.new("ShaderNodeVectorMath"); dot.operation = "DOT_PRODUCT"
            mid = t.nodes.new("ShaderNodeVectorMath"); mid.operation = "SUBTRACT"; mid.inputs[1].default_value = (.5, .5, .5)
            t.links.new(dt.outputs[0], mid.inputs[0]); t.links.new(mid.outputs[0], dot.inputs[0]); t.links.new(vc.outputs[0], dot.inputs[1])
            k = t.nodes.new("ShaderNodeMath"); k.operation = "MULTIPLY_ADD"; k.inputs[1].default_value, k.inputs[2].default_value = 1.7, 1.0
            t.links.new(dot.outputs["Value"], k.inputs[0])
            m = t.nodes.new("ShaderNodeVectorMath"); m.operation = "SCALE"
            t.links.new(c, m.inputs[0]); t.links.new(k.outputs[0], m.inputs["Scale"])
            c = m.outputs[0]
        e = t.nodes.new("ShaderNodeEmission")
        t.links.new(c, e.inputs[0])
        t.links.new(e.outputs[0], out.inputs[0])
    ob.data.materials.clear()
    ob.data.materials.append(mat)
    ob.visible_diffuse = ob.visible_shadow = False

if len(sys.argv) > 7:
    with bpy.data.libraries.load(sys.argv[7]) as (a, b):
        b.objects = a.objects
    mat = bpy.data.materials.new("vehicle")
    t = nodes(mat)
    out, p = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeBsdfPrincipled")
    p.inputs["Roughness"].default_value = .5
    p.inputs["Base Color"].default_value = (.27, .31, .36, 1)
    t.links.new(p.outputs[0], out.inputs[0])
    if len(sys.argv) > 8:
        skin = t.nodes.new("ShaderNodeTexImage")
        skin.image = bpy.data.images.load(sys.argv[8])
        skin.image.alpha_mode = "CHANNEL_PACKED"  # its alpha is the camouflage pattern
        t.links.new(skin.outputs[0], p.inputs["Base Color"])
    offset = {"harbour": 4.4, "flight_deck": 0, "airstrip": .1}[name] / 100
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../Models/source", {"harbour": "PatrolVessel", "flight_deck": "Wasp", "airstrip": "TwinPioneer"}[name] + ".json")) as f:
        parts = {v["mesh"]: v["pivot"] for v in json.load(f).values()}
    for ob in b.objects:
        if ob and ob.type == "MESH":
            sc.collection.objects.link(ob)
            px, py, pz = parts.get(ob.name, (0, 0, 0))
            spin = Matrix.Rotation(math.radians(YAW and 0), 4, "Z")
            tilt = Matrix.Rotation(math.radians(-11.4 if name == "airstrip" else 0), 4, "Y")
            ob.parent = table
            ob.matrix_parent_inverse = Matrix.Identity(4)
            turn = Matrix.Rotation(math.radians(-150 if name == "flight_deck" else 0), 4, "Z")
            ob.matrix_basis = turn @ Matrix.Translation((0, 0, offset)) @ tilt @ Matrix.Scale(VS, 4)
            ob.data.materials.clear()
            ob.data.materials.append(mat)
    lamp = bpy.data.lights.new("key", "SUN")
    lamp.energy = 2.6
    lo = bpy.data.objects.new("key", lamp)
    lo.rotation_euler = (-Vector((math.cos(.87) * math.cos(-.61), math.cos(.87) * math.sin(-.61), -.766))).to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(lo)

cam = bpy.data.cameras.new("cam")
cam.sensor_fit, cam.angle, cam.clip_end = "VERTICAL", 2 * math.atan(.326), 1000
co = bpy.data.objects.new("cam", cam)
sc.collection.objects.link(co)
eye, aim = Vector((EYE[0], -EYE[1], EYE[2])) / 100, Vector((0, 0, AIM / 100))
co.location = eye + (eye - aim).normalized() * pull / 100
co.rotation_euler = (eye - aim).to_track_quat("Z", "Y").to_euler()
sc.camera = co
table.scale = [scale] * 3
sc.render.engine = "CYCLES"
sc.cycles.samples = 48
sc.cycles.use_denoising = False
W, H = (540, 1170)
sc.render.resolution_x, sc.render.resolution_y = W, H
sc.view_settings.view_transform = "Standard"
sc.render.image_settings.file_format = "PNG"
shots = []
SHOT = os.path.abspath(target) + ".shot.png"
for turn in turns.split(","):
    table.rotation_euler = (0, 0, -math.radians(YAW + float(turn)))
    if "Super" in bpy.data.objects:
        pass
    for o in bpy.data.objects:
        if o.name.endswith("_Super"):
            face = math.cos(math.radians(-float(turn)) - math.atan2(eye.y, eye.x))
            q = min(1, max(0, (face + .1) / .5))
            o.scale = (o.scale[0], o.scale[1], o.scale[0] * max(.001, 1 - q * q * (3 - 2 * q)))
    sc.render.filepath = SHOT
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(SHOT)
    a = np.empty(W * H * 4, np.float32)
    im.pixels.foreach_get(a)
    shots.append(a.reshape(H, W, 4).copy())
    bpy.data.images.remove(im)
a = np.concatenate(shots, 1)
im = bpy.data.images.new("sheet", a.shape[1], a.shape[0])
im.pixels.foreach_set(a.ravel())
im.filepath_raw, im.file_format = os.path.abspath(target), "PNG"
im.save()
