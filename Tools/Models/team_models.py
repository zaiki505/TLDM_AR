"""Turns the team's own Blender files into parts that build_vehicles.py can bake and export.

What it does with a file: applies all transforms, turns the nose to +X, puts the wheels on Z = 0, separates the
loose pieces, takes off the old markings, drops faces that nobody can see, turns inward faces out, lowers the
triangle count and gives every piece a paint from vehicle_lib.PAINTS.
"""
import math
import random

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import vehicle_lib as lib

PALETTE = 32  # colours in the 128 pixel wide palette textures


class Piece:
    """One loose piece. co: points, faces: index lists, uv: one pair per corner, tag: paint per face."""
    def __init__(self, ob, co, faces, uv, tag):
        self.ob, self.co, self.faces, self.uv, self.tag = ob, co, faces, uv, tag
        self.lo, self.hi = co.min(0), co.max(0)
        self.tags = set(tag)
        self.name = "Piece"

    def inside(self, lo, hi):
        return all(self.lo >= np.array(lo)) and all(self.hi <= np.array(hi))


def srgb_hex(c):
    return "".join("%02X" % max(0, min(255, round(v * 255))) for v in c)


def read(path, origin):
    """All loose pieces, in metres with X forward. origin: the point of the file that becomes 0, 0, 0."""
    bpy.ops.wm.open_mainfile(filepath=path, use_scripts=False, load_ui=False)
    palettes = {}
    pieces = []
    for ob in [o for o in bpy.data.objects if o.type == "MESH"]:
        me = ob.data
        n = len(me.vertices)
        co = np.empty(n * 3)
        me.vertices.foreach_get("co", co)
        m = np.array(ob.matrix_world)
        co = co.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3] - np.array(origin)
        co = np.stack([-co[:, 1], co[:, 0], co[:, 2]], 1)
        _, first, weld = np.unique(np.round(co / 2e-4).astype(np.int64), axis=0, return_index=True, return_inverse=True)
        weld = weld.ravel()
        co = co[first]
        uv = np.empty(len(me.loops) * 2, np.float32)
        me.uv_layers[0].data.foreach_get("uv", uv)
        uv = uv.reshape(-1, 2)
        parent = list(range(len(co)))

        def find(i):
            while parent[i] != i:
                parent[i] = parent[parent[i]]
                i = parent[i]
            return i
        for e in me.edges:
            a, b = find(weld[e.vertices[0]]), find(weld[e.vertices[1]])
            if a != b:
                parent[a] = b
        tags = []
        for mat in me.materials:
            tex = [t for t in mat.node_tree.nodes if t.type == "TEX_IMAGE" and t.image]
            if mat.name.startswith("Palette"):
                base = next(t.image for t in tex if "baseColor" in t.image.name)
                rough = next(t.image for t in tex if "Roughness" in t.image.name)
                palettes.setdefault("base", np.array(base.pixels[:]).reshape(base.size[1], base.size[0], -1)[1])
                palettes.setdefault("rough", np.array(rough.pixels[:]).reshape(rough.size[1], rough.size[0], -1)[1])
                tags.append(None)
            else:
                tags.append(mat.name)
        groups = {}
        for p in me.polygons:
            ids = [int(weld[v]) for v in p.vertices]
            if len(set(ids)) < 3:
                continue
            ls = list(p.loop_indices)
            tag = tags[p.material_index]
            if tag is None:
                tag = int(uv[ls[0]][0] * PALETTE)
            groups.setdefault(find(ids[0]), []).append((ids, uv[ls], tag))
        for g in groups.values():
            used = sorted({i for f in g for i in f[0]})
            new = {v: k for k, v in enumerate(used)}
            pieces.append(Piece(ob.name, co[used], [[new[i] for i in f[0]] for f in g], [f[1] for f in g], [f[2] for f in g]))
    return pieces, palettes


def palette_paints(prefix, palettes, glass):
    """Registers one paint per palette colour."""
    for i in range(PALETTE):
        c, r = palettes["base"][i * 4 + 2], palettes["rough"][i * 4 + 2]
        if i in glass:
            continue
        lib.PAINTS[f"{prefix}{i}"] = (srgb_hex(c[:3]), round(float(max(.12, r[1])), 2), round(float(min(.6, r[2])), 2), 0, 0)


def look(pieces, rays=40, need=2, seed=1):
    """Marks the faces that can be seen from outside and turns pieces that face inwards."""
    pts, tris, owner = [], [], []
    for pi, p in enumerate(pieces):
        off = len(pts)
        pts += [tuple(c) for c in p.co]
        for fi, f in enumerate(p.faces):
            tris.append([off + i for i in f])
            owner.append((pi, fi))
    tree = BVHTree.FromPolygons(pts, tris)
    rnd = random.Random(seed)
    ball = []
    for i in range(rays * 2):
        z = 1 - (2 * i + 1) / (rays * 2)
        a = i * 2.399963
        r = math.sqrt(1 - z * z)
        ball.append(Vector((r * math.cos(a), r * math.sin(a), z)))
    rnd.shuffle(ball)
    seen = [[None] * len(p.faces) for p in pieces]
    vote = [0.0] * len(pieces)
    for (pi, fi), t in zip(owner, tris):
        v = [Vector(pts[i]) for i in t]
        n = Vector((0, 0, 0))
        for i in range(1, len(v) - 1):
            n += (v[i] - v[0]).cross(v[i + 1] - v[0])
        area = n.length
        if area < 1e-12:
            continue
        n /= area
        c = sum(v, Vector((0, 0, 0))) / len(v)
        spots = [c] + [c.lerp(w, .8) for w in v[:3]]
        out = []
        for side in (1, -1):
            free = 0
            for k, d in enumerate(ball):
                if d.dot(n) * side <= .05:
                    continue
                if tree.ray_cast(spots[k % len(spots)] + n * side * 6e-4, d)[0] is None:
                    free += 1
                    if free >= need:
                        break
            out.append(free >= need)
        seen[pi][fi] = out
        vote[pi] += area * (out[0] - out[1])
    lost = turned = 0
    result = []
    for p, s, w in zip(pieces, seen, vote):
        keep = [i for i, o in enumerate(s) if o and (o[0] or o[1])]
        lost += len(p.faces) - len(keep)
        if not keep:
            continue
        flip = w < 0
        turned += flip
        p.faces = [p.faces[i][::-1] if flip else p.faces[i] for i in keep]
        p.uv = [p.uv[i][::-1] if flip else p.uv[i] for i in keep]
        p.tag = [p.tag[i] for i in keep]
        result.append(p)
    print(f"hidden faces dropped: {lost}, pieces turned outwards: {turned}", flush=True)
    return result


def place(pieces, name, part, paint, ratio=1.0, smooth=38.0):
    """One object from many pieces. paint: function that gives the paint name for a piece and a face tag."""
    verts, faces, uvs, mats, names = [], [], [], [], []
    for p in pieces:
        off = len(verts)
        verts += [tuple(c) for c in p.co]
        for f, u, t in zip(p.faces, p.uv, p.tag):
            faces.append([off + i for i in f])
            uvs.append(u)
            q = paint(p, t)
            if q not in names:
                names.append(q)
            mats.append(names.index(q))
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    layer = me.uv_layers.new(name="src")
    layer.data.foreach_set("uv", np.concatenate(uvs).astype(np.float32).ravel())
    me.polygons.foreach_set("material_index", mats)
    for q in names:
        me.materials.append(lib.material(q))
    me.validate()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    ob["part"] = part
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    before = len(bm.faces)
    bm.to_mesh(me)
    bm.free()
    if ratio < 1:
        mod = ob.modifiers.new("Fewer", "DECIMATE")
        mod.ratio = ratio
        new = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        ob.modifiers.clear()
        ob.data = new
    lib.resmooth(ob, smooth)
    print(f"{name}: {before} -> {len(ob.data.polygons)}", flush=True)
    return ob


def clear():
    """Empties the file but keeps the packed textures out of the build."""
    lib.reset()


def paint_textures(path, prefix, names, folder):
    """Turns the painted textures of the file into neutral ones: panel lines stay, the old colour goes."""
    import os
    os.makedirs(folder, exist_ok=True)
    for mat in names:
        nodes = [n for n in bpy.data.materials[mat].node_tree.nodes if n.type == "TEX_IMAGE"]
        base = next(n.image for n in nodes if "baseColor" in n.image.name)
        normal = next(n.image for n in nodes if "normal" in n.image.name)
        w, h = base.size
        a = np.empty(w * h * 4, np.float32)
        base.pixels.foreach_get(a)
        a = a.reshape(h, w, 4)[..., :3]
        # two paints at most per texture: split them, then compare each pixel with the usual tone of its own paint
        lum = a @ np.array([.3, .59, .11], np.float32)
        chroma = a.max(2) - a.min(2)
        cls = chroma > .15
        tone = np.ones_like(lum)
        for k in (True, False):
            if (cls == k).sum() > 50:
                tone[cls == k] = lum[cls == k] / np.median(lum[cls == k])
        edge = np.zeros_like(cls)
        for dy, dx in ((0, 1), (1, 0)):
            d = cls ^ np.roll(cls, (dy, dx), (0, 1))
            edge |= d
        for _ in range(3):
            edge |= np.roll(edge, 1, 0) | np.roll(edge, -1, 0) | np.roll(edge, 1, 1) | np.roll(edge, -1, 1)
        tone[edge] = 1
        tone = np.where(tone < .93, np.clip(1 - (1 - tone) * 1.35, .45, 1), 1 + (tone - 1) * .7)  # lines a little stronger
        tone = np.clip(tone * .93, 0, 1)
        img = bpy.data.images.new("tone", w, h, is_data=True)
        img.pixels.foreach_set(np.dstack([tone, tone, tone, np.ones_like(tone)]).astype(np.float32).ravel())
        img.filepath_raw, img.file_format = f"{folder}/{mat}_tone.png", "PNG"
        img.save()
        with open(f"{folder}/{mat}_normal.png", "wb") as f:
            f.write(normal.packed_file.data)
        lib.PAINTS[mat] = ("FFFFFF", .42, 0.0, 1, 0)
        lib.SOURCE_TEXTURES[mat] = (f"{folder}/{mat}_tone.png", f"{folder}/{mat}_normal.png")
