"""Builds the virtual scenes: shapes, baked light, textures and FBX files.

    python3 build_scenes.py <scene> <output folder> [texture size] [samples]     (needs: pip install bpy)

scene: shared, harbour, flight_deck or airstrip. Run shared first: it makes the plants, the sky, the water and the
fine surface detail that all three scenes use. Then run import_scenes.py in Unreal.

Layers of a scene, each one mesh with one texture, so a scene costs about six draw calls:
  Ground  flat land near the vehicle       Far    hills, forest and islands      Trees  plants, shared texture
  Props   buildings and everything on them Super  what folds down when it stands between the camera and the vehicle
  Sea     water, drawn by its own material
"""
import importlib
import json
import math
import os
import random
import sys
import time

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector

import scene_lib as S
from scene_lib import lib

SUN_COLOR, SKY_COLOR = (1.0, .955, .87), (.80, .92, 1.0)
HAZE = np.array(S.lin("C4DAE8"))
NAMES = {"harbour": "Harbour", "flight_deck": "FlightDeck", "airstrip": "Airstrip"}


def light(sun_from):
    """Sunlit white ground comes out as 1. sun_from: direction the sun shines from, degrees in the scene's frame."""
    sc = bpy.context.scene
    lamp = bpy.data.lights.new("Sun", "SUN")
    lamp.energy, lamp.angle, lamp.color = 2.9, math.radians(1.2), SUN_COLOR
    ob = bpy.data.objects.new("Sun", lamp)
    a, e = math.radians(sun_from), math.radians(46)
    ob.rotation_euler = Vector((math.cos(a) * math.cos(e), math.sin(a) * math.cos(e), math.sin(e))).to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(ob)
    sc.world = bpy.data.worlds.new("World")
    sc.world.use_nodes = True
    n = sc.world.node_tree.nodes["Background"]
    n.inputs[0].default_value, n.inputs[1].default_value = (*SKY_COLOR, 1), .42


def join(layer):
    obs = [o for o in bpy.data.objects if o.type == "MESH" and o.get("layer") == layer]
    if not obs:
        return None
    bpy.ops.object.select_all(action="DESELECT")
    for o in obs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1:
        bpy.ops.object.join()
    ob = obs[0]
    ob.name = layer
    for l in [l.name for l in ob.data.uv_layers if l.name not in ("UVMap", "Detail")]:
        ob.data.uv_layers.remove(ob.data.uv_layers[l])
    return ob


def coords(ob):
    me = ob.data
    v = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", v)
    i = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", i)
    return v.reshape(-1, 3)[i]


def set_uv(ob, name, uv):
    l = ob.data.uv_layers.get(name) or ob.data.uv_layers.new(name=name)
    l.data.foreach_set("uv", uv.astype(np.float32).ravel())
    return l


def planar(ob, half):
    l = set_uv(ob, "UVMap", coords(ob)[:, :2] * .5 / half + .5)
    l.active = l.active_render = True


def unwrap(ob, size):
    l = ob.data.uv_layers.get("UVMap") or ob.data.uv_layers.new(name="UVMap")
    l.active = l.active_render = True
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    # Faces near the vehicle or marked large get their full share of the texture. Those far away get less.
    co = coords(ob)
    uv = np.empty(len(co) * 2, np.float32)
    l = ob.data.uv_layers["UVMap"]
    l.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    r = np.linalg.norm(co[:, :2], axis=1)
    # whole islands must scale together, so the step is taken per connected piece
    piece = pieces(ob)
    count = np.bincount(piece)
    far = np.bincount(piece, r) / count
    k = np.clip(FOCUS / np.maximum(far, 1), .25, 1.0)
    uv *= k[piece][:, None]
    l.data.foreach_set("uv", uv.ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=2.0 / size, shape_method="AABB")
    bpy.ops.object.mode_set(mode="OBJECT")


FOCUS = 70.0


def pieces(ob):
    """Number of the connected piece for every face corner."""
    me = ob.data
    n = len(me.vertices)
    root = np.arange(n)
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    while True:
        low = np.minimum(root[e[:, 0]], root[e[:, 1]])
        new = root.copy()
        np.minimum.at(new, e[:, 0], low)
        np.minimum.at(new, e[:, 1], low)
        new = new[new]
        if (new == root).all():
            break
        root = new
    _, ids = np.unique(root, return_inverse=True)
    i = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", i)
    return ids[i]


def bake(ob, size, samples, kind="COMBINED"):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = False
    sc.cycles.max_bounces = 3
    img = bpy.data.images.new("bake", size, size, alpha=True, float_buffer=True, is_data=True)
    for m in ob.data.materials:
        m.node_tree.nodes["target"].image = img
        m.node_tree.nodes.active = m.node_tree.nodes["target"]
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    t = time.time()
    extra = dict(pass_filter={"DIRECT", "INDIRECT", "DIFFUSE", "COLOR"}) if kind == "COMBINED" else {}
    bpy.ops.object.bake(type=kind, use_clear=True, margin=4, margin_type="EXTEND", **extra)
    a = np.empty(size * size * 4, np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    print("baked", ob.name, kind, size, round(time.time() - t, 1), "s", flush=True)
    return a.reshape(size, size, 4)[..., :3]


def save(path, rgb):
    h, w = rgb.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False, is_data=True)
    img.pixels.foreach_set(np.concatenate([np.clip(rgb, 0, 1), np.ones((h, w, 1))], -1).astype(np.float32).ravel())
    img.filepath_raw, img.file_format = path, "PNG"
    img.save()
    bpy.data.images.remove(img)


def weights(ob, rgb):
    """Vertex colour: how much of each channel of the detail picture a face shows."""
    a = ob.data.color_attributes.get("Detail") or ob.data.color_attributes.new("Detail", "BYTE_COLOR", "CORNER")
    c = np.zeros((len(ob.data.loops), 4), np.float32)
    c[:, :3] = rgb
    c[:, 3] = 1
    a.data.foreach_set("color", c.ravel())


def export(ob, name, scale, out, lift=0.0):
    """scale: metres to table size. lift: centimetres the whole scene stands above the table."""
    ob.data.materials.clear()
    ob.data.materials.append(lib.material("M_Scene"))
    for p in ob.data.polygons:
        p.material_index = 0
    ob.data.transform(Matrix.Translation((0, 0, lift / 100)) @ Matrix.Scale(scale, 4))
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    ob.name = ob.data.name = name
    bpy.ops.export_scene.fbx(filepath=f"{out}/{name}.fbx", use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                             mesh_smooth_type="FACE", use_tspace=False, add_leaf_bones=False, bake_anim=False, colors_type="LINEAR")
    co = np.array([v.co[:] for v in ob.data.vertices]) * 100
    return {"mesh": name, "triangles": sum(len(p.vertices) - 2 for p in ob.data.polygons),
            "min": [round(float(v), 1) for v in co.min(0)], "max": [round(float(v), 1) for v in co.max(0)]}


# ---------------------------------------------------------------- shared parts

def sky(out):
    """A strip of sky all the way round: 4096 pixels for 360 degrees, -3 to 27 degrees above the horizon."""
    w, h = 4096, 512
    n = S.noise(4096, 5, 11, 8, .56)
    wisps = S.noise(4096, 9, 5, 7, .6)
    e = (np.arange(h) + .5) / h * 30 - 3
    low, mid, top = (np.array(S.lin(c)) for c in ("D3E4EC", "A7CBE2", "6CA5D2"))
    base = S.mix(S.mix(np.broadcast_to(low, (h, w, 3)), mid, np.repeat(S.smooth(0, 9, e)[:, None], w, 1)), top, np.repeat(S.smooth(7, 27, e)[:, None], w, 1))
    # clouds: flat bottoms, heaped tops, smaller near the horizon
    rows = (200 + 900 * np.log1p(np.clip(e, 0, 40) * .35)).astype(int) % 4096
    c = n[rows]
    s = S.smooth(.56, .74, c + .10 * (wisps[rows] - .5)) * np.repeat(S.smooth(.6, 3.0, e)[:, None], w, 1)
    lit = S.smooth(-.03, .05, c - np.roll(n, 22, 0)[rows] + .02)
    cloud = S.mix(np.broadcast_to(np.array(S.lin("C3D0DA")), (h, w, 3)), np.array(S.lin("FBFAF6")), lit)
    a = S.mix(base, cloud, s * .88)
    thin = S.smooth(.45, .9, S.noise(4096, 4, 31, 7, .6)[(rows * 3) % 4096]) * np.repeat(S.smooth(4, 14, e)[:, None], w, 1)
    a = S.mix(a, np.array(S.lin("F4F6F6")), thin * .35)
    save(f"{out}/T_SceneSky_D.png", S.srgb(a))
    lib.reset()
    R, z0, z1 = 44.0, 44 * math.tan(math.radians(-3)), 44 * math.tan(math.radians(27))
    seg, v, f, uv = 64, [], [], []
    for i in range(seg + 1):
        t = 2 * math.pi * i / seg
        v += [(R * math.cos(t), R * math.sin(t), z0), (R * math.cos(t), R * math.sin(t), z1)]
    for i in range(seg):
        f.append((2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2))
        uv += [(i / seg, 0), (i / seg, 1), ((i + 1) / seg, 1), ((i + 1) / seg, 0)]
    me = bpy.data.meshes.new("sky")
    me.from_pydata(v, [], f)
    ob = bpy.data.objects.new("sky", me)
    bpy.context.scene.collection.objects.link(ob)
    set_uv(ob, "UVMap", np.array(uv))
    return export(ob, "SM_SceneSky", 1.0, out)


def detail(out):
    """R: grit of asphalt, concrete and deck paint. G: grass. B: tree crowns seen from above. Grey means no change."""
    n = 1024
    rng = np.random.default_rng(2)
    white = rng.random((n, n)).astype(np.float32)
    blur = lambda a, k: sum(np.roll(np.roll(a, i, 0), j, 1) for i in range(k) for j in range(k)) / k**2
    grit = .5 + (blur(white, 2) - .5) * .55 + (S.noise(n, 6, 3) - .5) * .26 + (S.noise(n, 48, 4, 4) - .5) * .22
    blades = np.zeros((n, n), np.float32)
    for k, (dx, dy) in enumerate(((0, 1), (1, 1), (-1, 1), (1, 2), (-1, 2))):
        w = rng.random((n, n)).astype(np.float32)
        blades = np.maximum(blades, sum(np.roll(np.roll(w, i * dy, 0), i * dx, 1) for i in range(7)) / 7)
    blades = (blades - blades.mean()) / blades.std()
    grass = .5 + blades * .085 + (S.noise(n, 10, 8) - .5) * .34
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n
    g = 9
    best = np.full((n, n), -9, np.float32)
    tone = np.zeros((n, n), np.float32)
    for i in range(g * g):
        cx, cy = ((i % g) + rng.random()) / g, ((i // g) + rng.random()) / g
        r = (.62 + .5 * rng.random()) / g
        dx, dy = (xx - cx + .5) % 1 - .5, (yy - cy + .5) % 1 - .5
        hgt = np.sqrt(np.clip(1 - (dx**2 + dy**2) / r**2, 0, 1)) * (.75 + .5 * rng.random())
        shade = hgt * .75 - (dx + dy) / r * .16 + (rng.random() - .5) * .26
        k = hgt > np.maximum(best, 0)
        tone = np.where(k, shade, tone)
        best = np.maximum(best, hgt)
    crown = .16 + tone * .85 + (S.noise(n, 40, 9, 4) - .5) * .34
    crown += .5 - crown.mean()
    a = np.stack([grit, grass, crown], -1)
    a += .5 - a.mean((0, 1))
    save(f"{out}/T_SceneDetail.png", a)


def waves(out):
    """RG: slope of the water, B: height. Repeats at its edges."""
    n = 512
    rng = np.random.default_rng(7)
    y, x = np.mgrid[0:n, 0:n] / n * 2 * math.pi
    h = np.zeros((n, n))
    for _ in range(90):
        k = int(rng.integers(2, 26))
        a = rng.normal(.6, .75)
        kx, ky = round(k * math.cos(a)), round(k * math.sin(a))
        if kx == ky == 0:
            continue
        h += np.sin(kx * x + ky * y + rng.random() * 6.28) / math.hypot(kx, ky)**1.15
    h = np.sign(h) * np.abs(h)**.9
    h /= np.abs(h).max()
    gx, gy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)), (np.roll(h, -1, 0) - np.roll(h, 1, 0))
    s = 3.2 * max(gx.std(), gy.std())
    save(f"{out}/T_SceneWaves.png", np.stack([.5 + .5 * np.clip(gx / s, -1, 1), .5 + .5 * np.clip(gy / s, -1, 1), .5 + .5 * h], -1))


def plants(out, size, samples):
    lib.reset()
    light(295)
    kinds = list(S.PLANTS)
    for i, kind in enumerate(kinds):
        for ob in S.PLANTS[kind]():
            S.put(ob, kind)
            ob.data.transform(Matrix.Translation((i * 60.0, 0, 0)))
    obs = [join(k) for k in kinds]
    for m in {m.name for o in obs for m in o.data.materials}:
        S.shade(m)
    for i, ob in enumerate(obs):
        ob.data.uv_layers.new(name="UVMap")
    bpy.ops.object.select_all(action="DESELECT")
    for ob in obs:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    bpy.ops.object.join()
    ob = obs[0]
    ob.name = "Plants"
    global FOCUS
    keep, FOCUS = FOCUS, 1e9
    unwrap(ob, size)
    FOCUS = keep
    save(f"{out}/T_ScenePlants_D.png", S.leafy(S.srgb(bake(ob, size, samples) * 1.12)))
    bpy.ops.wm.save_as_mainfile(filepath=f"{out}/Plants.blend")


def plant_meshes(out):
    """Loads the finished plants as one mesh per kind, standing at the origin."""
    with bpy.data.libraries.load(f"{out}/Plants.blend") as (a, b):
        b.meshes = [m for m in a.meshes]
    me = max((m for m in b.meshes if m and m.uv_layers.get("UVMap")), key=lambda m: len(m.polygons))
    res = {}
    for i, kind in enumerate(S.PLANTS):
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if abs(v.co.x - i * 60) > 30], context="VERTS")
        bmesh.ops.translate(bm, vec=(-i * 60.0, 0, 0), verts=bm.verts)
        m = bpy.data.meshes.new(kind)
        bm.to_mesh(m)
        bm.free()
        m.materials.clear()
        m.materials.append(lib.material("leaf_a"))
        for p in m.polygons:
            p.material_index = 0
        res[kind] = m
    return res


def plant(meshes, spots):
    """spots: (kind, x, y, z, size, turn)"""
    for kind, x, y, z, size, turn in spots:
        ob = bpy.data.objects.new("plant", meshes[kind].copy())
        ob.data.transform(Matrix.Translation((x, y, z)) @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Scale(size, 4))
        bpy.context.scene.collection.objects.link(ob)
        S.put(ob, "Trees")


# ---------------------------------------------------------------- one scene

def build(name, out, size, samples):
    lib.reset()
    mod = importlib.import_module(name)
    light(mod.SUN_FROM)
    mod.paint()
    mod.build()
    plant(plant_meshes(out), mod.plants())
    info = {"scale": mod.SCALE}
    layers = {l: join(l) for l in ("Ground", "Far", "Props", "Super", "Trees", "Sea")}
    layers = {k: v for k, v in layers.items() if v}
    if "Sea" in layers:  # the water does not stand in the way of any light
        layers["Sea"].hide_render = True
    for m in {m.name for o in layers.values() for m in o.data.materials}:
        S.shade(m)
    tag = NAMES[name]
    cm = mod.SCALE * 100
    for key, ob in layers.items():
        co = coords(ob)
        if key == "Ground":
            planar(ob, mod.GROUND_HALF)
            set_uv(ob, "Detail", co[:, :2] * cm / 46.0)
            weights(ob, mod.detail_of(ob, co))
            a = bake(ob, size, samples)
            save(f"{out}/T_{tag}_Ground_D.png", S.srgb(a))
        elif key == "Far":
            planar(ob, mod.FAR_HALF)
            set_uv(ob, "Detail", (co[:, :2] + co[:, 2:] * np.array([.8, -.8])) * cm / mod.FAR_TILE)
            fade = np.exp(-np.maximum(np.linalg.norm(co[:, :2], axis=1) - mod.HAZE_FROM, 0) / mod.HAZE_LENGTH * 1.6)
            weights(ob, fade[:, None] * np.array([0, 0, 1.0]))
            a = bake(ob, size, samples)
            X, Y = S.canvas(size, mod.FAR_HALF)
            r = np.hypot(X, Y)
            a = S.mix(a * 1.05, HAZE, np.clip(1 - np.exp(-np.maximum(r - mod.HAZE_FROM, 0) / mod.HAZE_LENGTH), 0, .86))
            save(f"{out}/T_{tag}_Far_D.png", S.srgb(a))
        elif key in ("Props", "Super"):
            continue
        elif key == "Trees":
            weights(ob, np.zeros(3))
        elif key == "Sea":
            set_uv(ob, "UVMap", co[:, :2] * cm / 100.0)
            weights(ob, mod.foam_of(co))
    props = [layers[k] for k in ("Props", "Super") if k in layers]
    for ob in props:
        if "Super" in layers:  # it folds away in the app, so it must not leave its shadow on the deck and hull
            layers["Super"].hide_render = ob is not layers["Super"]
        t = time.time()
        unwrap(ob, size)
        print("unwrapped", ob.name, round(time.time() - t, 1), flush=True)
        weights(ob, np.zeros(3))
        a = bake(ob, size, samples)
        save(f"{out}/T_{tag}_{ob.name}_D.png", S.srgb(a))
    for key, ob in layers.items():
        ob.hide_render = False
        info[key] = export(ob, f"SM_{tag}_{key}", mod.SCALE, out, getattr(mod, "LIFT", 0.0))
    with open(f"{out}/{tag}.json", "w") as f:
        json.dump(info, f, indent=1)
    print(tag, {k: v["triangles"] for k, v in info.items() if isinstance(v, dict)}, "total", sum(v["triangles"] for v in info.values() if isinstance(v, dict)))


if __name__ == "__main__":
    a = sys.argv[1:]
    out = os.path.abspath(a[1])
    os.makedirs(out, exist_ok=True)
    size, samples = int(a[2]) if len(a) > 2 else 2048, int(a[3]) if len(a) > 3 else 128
    if a[0] == "shared":
        detail(out)
        waves(out)
        info = {"Sky": sky(out)}
        with open(f"{out}/Shared.json", "w") as f:
            json.dump(info, f, indent=1)
        plants(out, size // 2, samples)
    else:
        build(a[0], out, size, samples)
