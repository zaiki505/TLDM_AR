"""Builds the vehicle models: geometry, one texture set each, FBX files and the pivot list.

    python3 build_vehicles.py <vehicle> <output folder> [texture size]     (needs: pip install bpy)

vehicle: patrol_vessel, westland_wasp or twin_pioneer.
Textures per vehicle: _D colour (alpha = camouflage pattern), _M masks (R roughness, G metallic,
B primary skin area, A secondary skin area), _N normal map (DirectX green, as Unreal expects).
"""
import importlib
import json
import math
import os
import sys
import time

import bpy
import numpy as np

import vehicle_lib as lib

NAMES = {"patrol_vessel": "PatrolVessel", "westland_wasp": "Wasp", "twin_pioneer": "TwinPioneer",
         "team_wasp": "Wasp", "team_twin_pioneer": "TwinPioneer"}


def lin(hx):
    c = [int(hx[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [x / 12.92 if x <= .04045 else ((x + .055) / 1.055)**2.4 for x in c]


class Graph:
    """Small helper for math node chains."""
    def __init__(self, mat):
        mat.use_nodes = True
        self.t = mat.node_tree
        self.t.nodes.clear()

    def node(self, kind, **kw):
        n = self.t.nodes.new(kind)
        for k, v in kw.items():
            setattr(n, k, v)
        return n

    def math(self, op, a, b=None, c=None):
        n = self.node("ShaderNodeMath", operation=op)
        for i, v in enumerate((a, b, c)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                self.t.links.new(v, n.inputs[i])
        return n.outputs[0]

    def noise(self, vec, scale, detail=3.0):
        n = self.node("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value = scale, detail
        self.t.links.new(vec, n.inputs["Vector"])
        return n.outputs[0]


def lines(g, coord, pitch, width):
    """1 on a seam, 0 elsewhere. Seams repeat every pitch metres."""
    k = g.math("PINGPONG", coord, pitch / 2)
    return g.math("SUBTRACT", 1.0, g.math("SMOOTH_MIN", g.math("DIVIDE", k, width), 1.0, .2))


def shade(name, w):
    """w: half width of a panel seam in metres. Returns a function that switches a paint between the bake passes."""
    hx, rough, metal, role, detail = lib.PAINTS[name]
    mat = bpy.data.materials[name]
    g = Graph(mat)
    pos = g.node("ShaderNodeTexCoord").outputs["Object"]
    sep = g.node("ShaderNodeSeparateXYZ")
    g.t.links.new(pos, sep.inputs[0])
    x, y, z = sep.outputs
    worn = g.math("MULTIPLY_ADD", g.noise(pos, 1.3), .16, .90)       # broad, soft tone changes
    seam = None
    bump = None
    if detail == 1:
        ring = g.math("MULTIPLY", g.math("ARCTAN2", y, g.math("SUBTRACT", z, 1.4)), 1.0)
        seam = g.math("MAXIMUM", lines(g, x, .92, w), lines(g, ring, .785, w))
    elif detail == 2:
        seam = g.math("MAXIMUM", lines(g, y, 1.1, w), lines(g, x, .74, w))
    elif detail == 3:
        seam = g.math("MAXIMUM", lines(g, x, 1.9, w), lines(g, z, .72, w))
        streak = g.node("ShaderNodeCombineXYZ")
        g.t.links.new(g.math("MULTIPLY", x, 5.0), streak.inputs[0])
        g.t.links.new(g.math("MULTIPLY", z, .35), streak.inputs[2])
        worn = g.math("MULTIPLY", worn, g.math("MULTIPLY_ADD", g.noise(streak.outputs[0], 1.0, 2.0), .14, .93))
    elif detail == 4:
        rib = g.math("PINGPONG", g.math("ADD", g.math("ABSOLUTE", y), z), .06)
        bump = g.math("MULTIPLY", rib, .22)
        worn = g.math("MULTIPLY", worn, g.math("MULTIPLY_ADD", g.math("DIVIDE", rib, .06), .14, .88))
    elif detail == 5:
        grain = g.noise(pos, 22.0, 2.0)
        bump = g.math("MULTIPLY", grain, .012)
        worn = g.math("MULTIPLY", worn, g.math("MULTIPLY_ADD", grain, .30, .85))
    own = lib.SOURCE_TEXTURES.get(name)
    if own:
        uv = g.node("ShaderNodeUVMap", uv_map="src").outputs[0]
        tone, line = (g.node("ShaderNodeTexImage", image=bpy.data.images.load(f, check_existing=True)) for f in own)
        for n in (tone, line):
            n.image.colorspace_settings.name = "Non-Color"
            g.t.links.new(uv, n.inputs[0])
        worn = g.math("MULTIPLY", g.math("MULTIPLY_ADD", g.noise(pos, 1.3), .10, .97), tone.outputs[0])
    if seam is not None:
        worn = g.math("MULTIPLY", worn, g.math("MULTIPLY_ADD", seam, -.42, 1.0))
        bump = g.math("MULTIPLY", seam, -.012)

    out = g.node("ShaderNodeOutputMaterial")
    emit = g.node("ShaderNodeEmission")
    bsdf = g.node("ShaderNodeBsdfPrincipled")
    if bump is not None:
        b = g.node("ShaderNodeBump")
        b.inputs["Strength"].default_value, b.inputs["Distance"].default_value = 1.0, 1.0
        g.t.links.new(bump, b.inputs["Height"])
        g.t.links.new(b.outputs[0], bsdf.inputs["Normal"])
    if own:
        nm = g.node("ShaderNodeNormalMap", uv_map="src")
        nm.inputs["Strength"].default_value = 2.0
        g.t.links.new(line.outputs[0], nm.inputs["Color"])
        g.t.links.new(nm.outputs[0], bsdf.inputs["Normal"])

    def colour(rgb_sockets):
        c = g.node("ShaderNodeCombineColor")
        for i, v in enumerate(rgb_sockets):
            if isinstance(v, (int, float)):
                c.inputs[i].default_value = v
            else:
                g.t.links.new(v, c.inputs[i])
        return c.outputs[0]

    base = lin(hx)
    rough_v = g.math("ADD", g.math("MULTIPLY", g.noise(pos, 3.0), .16), rough - .08) if name != "glass" else rough
    # soft blotches, two sizes, for the camouflage skin
    blot = g.math("ADD", g.noise(pos, .55, 1.0), g.math("MULTIPLY", g.noise(pos, 1.4, .5), .22))
    camo = g.math("MULTIPLY", g.math("SUBTRACT", blot, .595), 40.0)
    camo = g.math("MINIMUM", g.math("MAXIMUM", camo, 0.0), 1.0)
    passes = {
        "colour": colour([g.math("MULTIPLY", worn, v) for v in base]),
        "mask": colour([rough_v, metal, 1.0 if role == 1 else 0.0]),
        "extra": colour([1.0 if role == 2 else 0.0, camo, 0.0]),
    }
    image = g.node("ShaderNodeTexImage")
    g.t.nodes.active = image

    def use(p, img):
        image.image = img
        if p == "surface":
            g.t.links.new(bsdf.outputs[0], out.inputs[0])
        else:
            g.t.links.new(passes[p], emit.inputs[0])
            g.t.links.new(emit.outputs[0], out.inputs[0])
    return use


def join_parts():
    """One mesh per moving part."""
    groups = {}
    for ob in [o for o in bpy.data.objects if o.type == "MESH"]:
        groups.setdefault(ob["part"], []).append(ob)
    out = {}
    for part, obs in groups.items():
        bpy.ops.object.select_all(action="DESELECT")
        for ob in obs:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = obs[0]
        if len(obs) > 1:
            bpy.ops.object.join()
        obs[0].name = part
        out[part] = obs[0]
    return out


def unwrap(parts, size):
    bpy.ops.object.select_all(action="DESELECT")
    for ob in parts.values():
        for layer in [l.name for l in ob.data.uv_layers if l.name != "src"]:
            ob.data.uv_layers.remove(ob.data.uv_layers[layer])
        layer = ob.data.uv_layers.new(name="UVMap")
        layer.active = layer.active_render = True
        ob.select_set(True)
    bpy.context.view_layer.objects.active = parts["Body"]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(58), island_margin=0, area_weight=.5, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    for ob in parts.values():  # the narrow stripes of a flag need more texture, or their colours mix at a distance
        flag = {i for i, m in enumerate(ob.data.materials) if m and m.name.startswith("flag_")}
        uv = ob.data.uv_layers["UVMap"].data
        for p in ob.data.polygons:
            if p.material_index in flag:
                for k in p.loop_indices:
                    uv[k].uv = uv[k].uv * 3
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=2.5 / size, shape_method="AABB")
    bpy.ops.object.mode_set(mode="OBJECT")


def bake(parts, size, seam):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.use_denoising = False
    sc.render.bake.margin = 3
    sc.render.bake.margin_type = "EXTEND"
    uses = [shade(m.name, seam) for m in bpy.data.materials if m.name in lib.PAINTS]
    if not sc.world:
        sc.world = bpy.data.worlds.new("World")
    sc.world.light_settings.distance = 1.2
    result = {}
    for key, kind, samples in (("colour", "EMIT", 10), ("mask", "EMIT", 1), ("extra", "EMIT", 4), ("normal", "NORMAL", 8), ("ao", "AO", 20)):
        t = time.time()
        img = bpy.data.images.new(key, size, size, alpha=True, float_buffer=True, is_data=True)
        if key == "normal":
            img.generated_color = (.5, .5, 1, 1)
        for use in uses:
            use(key if kind == "EMIT" else "surface", img)
        sc.cycles.samples = samples
        for i, (name, ob) in enumerate(parts.items()):
            for other in parts.values():  # a spinning part must not leave its shadow on the body
                other.hide_render = other is not ob
            bpy.ops.object.select_all(action="DESELECT")
            ob.select_set(True)
            bpy.context.view_layer.objects.active = ob
            extra = dict(normal_space="TANGENT", normal_g="NEG_Y") if kind == "NORMAL" else {}
            bpy.ops.object.bake(type=kind, use_clear=i == 0, margin=3, **extra)
        a = np.empty(size * size * 4, np.float32)
        img.pixels.foreach_get(a)
        result[key] = a.reshape(size, size, 4)
        print("baked", key, round(time.time() - t, 1), "s", flush=True)
    for ob in parts.values():
        ob.hide_render = False
    return result


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= .0031308, a * 12.92, 1.055 * a**(1 / 2.4) - .055)


def save(path, rgba, size):
    img = bpy.data.images.new(os.path.basename(path), size, size, alpha=True, is_data=True)
    img.alpha_mode = "CHANNEL_PACKED"
    img.pixels.foreach_set(np.clip(rgba, 0, 1).astype(np.float32).ravel())
    img.filepath_raw, img.file_format = path, "PNG"
    img.save()


def export(parts, module, name, out):
    """One FBX per part, with its pivot at the origin. Real size, 1 Unreal unit = 1 cm."""
    one = lib.material("M_" + name)
    info = {}
    for part, ob in parts.items():
        ob.data.materials.clear()
        ob.data.materials.append(one)
        for p in ob.data.polygons:
            p.material_index = 0
        if "src" in ob.data.uv_layers:
            ob.data.uv_layers.remove(ob.data.uv_layers["src"])
        px, py, pz = module.PIVOTS.get(part, (0, 0, 0))
        ob.data.transform(lib.Matrix.Translation((-px, -py, -pz)))
        bpy.ops.object.select_all(action="DESELECT")
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        file = f"SM_{name}" + ("" if part == "Body" else "_" + part)
        ob.name = ob.data.name = file
        bpy.ops.export_scene.fbx(filepath=f"{out}/{file}.fbx", use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                                 mesh_smooth_type="FACE", use_tspace=False, add_leaf_bones=False, bake_anim=False)
        co = np.array([v.co[:] for v in ob.data.vertices])
        info[part] = {"mesh": file, "triangles": sum(len(p.vertices) - 2 for p in ob.data.polygons),
                      # Unreal is left-handed: Y changes sign. Centimetres at full size.
                      "pivot": [round(px * 100, 2), round(-py * 100, 2), round(pz * 100, 2)],
                      "min": [round(float(v) * 100, 1) for v in co.min(0)], "max": [round(float(v) * 100, 1) for v in co.max(0)]}
        ob.data.transform(lib.Matrix.Translation((px, py, pz)))
    with open(f"{out}/{name}.json", "w") as f:
        json.dump(info, f, indent=1)
    print(json.dumps({k: (v["triangles"], v["pivot"]) for k, v in info.items()}))


def main(vehicle, out, size=2048):
    os.makedirs(out, exist_ok=True)
    name = NAMES[vehicle]
    module = importlib.import_module(vehicle)
    lib.reset()
    module.build()
    parts = join_parts()
    t = time.time()
    unwrap(parts, size)
    print("unwrapped", round(time.time() - t, 1), "s", flush=True)
    r = bake(parts, size, module.SEAM)
    ao = np.clip(r["ao"][..., :1], 0, 1)
    ao = .30 + .70 * ao**1.1
    d = np.concatenate([srgb(r["colour"][..., :3] * ao), r["extra"][..., 1:2]], -1)
    m = np.concatenate([r["mask"][..., :3], r["extra"][..., :1]], -1)
    n = np.concatenate([r["normal"][..., :3], np.ones_like(ao)], -1)
    for key, a in (("D", d), ("M", m), ("N", n)):
        save(f"{out}/T_{name}_{key}.png", a, size)
    export(parts, module, name, out)
    bpy.ops.wm.save_as_mainfile(filepath=f"{out}/{name}.blend")


if __name__ == "__main__":
    a = sys.argv[1:]
    main(a[0], os.path.abspath(a[1]), int(a[2]) if len(a) > 2 else 2048)
