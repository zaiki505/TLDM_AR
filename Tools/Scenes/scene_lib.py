"""Shared helpers for the virtual scenes shown when the camera is off. Runs in Blender 5 (or the bpy package).

Shapes are modelled in metres at real size, in the vehicle's frame: X is forward, Y to port, Z up. Each scene has a
SCALE that brings it down to the size of its table-top vehicle. Light is baked into the textures, so the app draws
the scenes without any lights.
"""
import math
import os
import random
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Models"))
import vehicle_lib as lib  # noqa: E402

box, tube, lathe, rings, make, move, tower = lib.box, lib.tube, lib.lathe, lib.rings, lib.make, lib.move, lib.tower

# name: (sRGB hex, pattern). Patterns: flat, wall (rain streaks), corr (corrugated sheet), tile (roof tiles),
# slab (concrete), plank (wood), plate (ship plating), leaf, rock, image (colour comes from a painted picture)
PAINTS = {
    "white_wall": ("E4E2DA", "wall"), "cream_wall": ("D8CCB0", "wall"), "grey_wall": ("A9AFB2", "wall"),
    "roof_red": ("A2503A", "tile"), "roof_blue": ("4F6B7E", "corr"), "roof_grey": ("8D9497", "corr"),
    "sheet_green": ("6E8272", "corr"), "sheet_grey": ("A6ACAD", "corr"), "sheet_rust": ("8E6F58", "corr"),
    "concrete": ("B3B0A6", "slab"), "concrete_dark": ("7D7C76", "slab"), "rubber": ("1E1F21", "flat"),
    "glass": ("2C4250", "flat"), "door": ("55606A", "corr"), "dark": ("33383C", "flat"), "inside": ("3C403F", "flat"),
    "yellow": ("E2A81E", "wall"), "red": ("BE3226", "wall"), "green": ("2F7A4C", "wall"), "orange": ("DD6B22", "flat"),
    "blue": ("2C5F96", "wall"), "white": ("EDEDEA", "flat"), "steel": ("8B9296", "flat"), "olive": ("5C6642", "wall"),
    "navy_hull": ("8F99A1", "plate"), "navy_house": ("A3ACB3", "plate"), "navy_deck": ("59626A", "flat"), "boot": ("23262A", "flat"),
    "antifoul": ("7E2E27", "flat"),
    "wood": ("8B6A47", "plank"), "wood_dark": ("5F4933", "plank"), "thatch": ("9A8052", "plank"), "canvas": ("8E8E6E", "flat"),
    "trunk": ("77624B", "plank"), "palm_trunk": ("94846C", "plank"),
    "leaf_a": ("4F7434", "leaf"), "leaf_b": ("3F662F", "leaf"), "leaf_c": ("647F3A", "leaf"), "palm_leaf": ("587F39", "leaf"),
    "rock": ("7F7A70", "rock"), "sand": ("D2C096", "rock"),
    "ground": ("FFFFFF", "image"), "far": ("FFFFFF", "image"),
    "line_white": ("E9E8E2", "flat"), "line_yellow": ("E3B12F", "flat"),
}
PICTURES = {}   # paint name -> (image, half width in metres of the square it covers)


def lin(hx):
    c = [int(hx[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [x / 12.92 if x <= .04045 else ((x + .055) / 1.055)**2.4 for x in c]


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= .0031308, a * 12.92, 1.055 * a**(1 / 2.4) - .055)


# ---------------------------------------------------------------- pictures painted with numpy

def noise(n, cells, seed, octaves=5, gain=.55):
    """Smooth random picture from 0 to 1 that repeats at its edges."""
    rng = np.random.default_rng(seed)
    out, amp, total = np.zeros((n, n), np.float32), 1.0, 0.0
    for o in range(octaves):
        c = cells * 2**o
        if c > n:
            break
        g = rng.random((c, c), np.float32)
        t = np.arange(n) * c / n
        i = t.astype(int)
        f = (t - i).astype(np.float32)
        f = f * f * (3 - 2 * f)
        a, b = g[i % c], g[(i + 1) % c]
        rows = a + (b - a) * f[:, None]
        l, r = rows[:, i % c], rows[:, (i + 1) % c]
        out += amp * (l + (r - l) * f[None])
        total += amp
        amp *= gain
    out /= total
    lo, hi = np.percentile(out, (1, 99))
    return np.clip((out - lo) / (hi - lo), 0, 1)


def mix(a, b, k):
    return a + (b - a) * k[..., None]


def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def canvas(n, half):
    """World x and y of every pixel of a picture that covers -half to half metres."""
    v = (np.arange(n) + .5) / n * 2 * half - half
    return np.meshgrid(v, v)


def picture(name, rgb, half):
    """Registers a painted colour picture (linear RGB) for a paint."""
    n = rgb.shape[0]
    img = bpy.data.images.new(name + "_paint", n, n, float_buffer=True, is_data=True)
    img.pixels.foreach_set(np.concatenate([rgb, np.ones((n, n, 1))], -1).astype(np.float32).ravel())
    img.pack()
    PICTURES[name] = (img, half)


# ---------------------------------------------------------------- paints as Blender materials

def shade(name):
    hx, kind = PAINTS[name]
    mat = lib.material(name)
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()

    def node(k, **kw):
        n = t.nodes.new(k)
        for a, b in kw.items():
            setattr(n, a, b)
        return n

    def m(op, a, b=None, c=None):
        n = node("ShaderNodeMath", operation=op)
        for i, v in enumerate((a, b, c)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            elif v is not None:
                t.links.new(v, n.inputs[i])
        return n.outputs[0]

    pos = node("ShaderNodeNewGeometry").outputs["Position"]
    sep = node("ShaderNodeSeparateXYZ")
    t.links.new(pos, sep.inputs[0])
    x, y, z = sep.outputs

    def fbm(scale, detail=3.0, stretch=None):
        n = node("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value = scale, detail
        v = pos
        if stretch:
            c = node("ShaderNodeVectorMath", operation="MULTIPLY")
            c.inputs[1].default_value = stretch
            t.links.new(pos, c.inputs[0])
            v = c.outputs[0]
        t.links.new(v, n.inputs["Vector"])
        return n.outputs[0]

    def seam(coord, pitch, width):
        return m("LESS_THAN", m("PINGPONG", coord, pitch / 2), width)

    k = m("MULTIPLY_ADD", fbm(.35), .24, .88)
    along = m("ADD", x, y)
    if kind in ("wall", "corr", "plate", "tile"):
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", fbm(1.0, 3.0, (1.6, 1.6, .12)), .34, .83))
    if kind == "corr":
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", m("PINGPONG", along, .22), 1.3, .84))
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", seam(z, 2.6, .05), -.25, 1.0))
    elif kind == "tile":
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", m("FRACT", m("MULTIPLY", z, 3.2)), .34, .80))
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", m("PINGPONG", along, .2), .8, .92))
    elif kind == "slab":
        s = m("MAXIMUM", seam(x, 5.0, .05), seam(y, 5.0, .05))
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", s, -.35, 1.0))
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", fbm(.12, 4.0), .45, .78))
    elif kind == "plate":
        s = m("MAXIMUM", seam(x, 3.0, .025), seam(z, 1.5, .025))
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", s, -.22, 1.0))
    elif kind == "plank":
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", fbm(1.0, 2.0, (9.0, 9.0, 1.2)), .6, .7))
    elif kind == "leaf":
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", fbm(2.6, 4.0), 1.1, .45))
    elif kind == "rock":
        k = m("MULTIPLY", k, m("MULTIPLY_ADD", fbm(1.2, 5.0), .9, .55))

    c = node("ShaderNodeVectorMath", operation="SCALE")
    if kind == "image":
        img, half = PICTURES[name]
        tex = node("ShaderNodeTexImage", image=img)
        uv = node("ShaderNodeVectorMath", operation="MULTIPLY_ADD")
        uv.inputs[1].default_value, uv.inputs[2].default_value = [.5 / half] * 3, (.5, .5, 0)
        t.links.new(pos, uv.inputs[0])
        t.links.new(uv.outputs[0], tex.inputs[0])
        t.links.new(tex.outputs[0], c.inputs[0])
        c.inputs["Scale"].default_value = 1.0
    else:
        c.inputs[0].default_value = lin(hx)
        t.links.new(k, c.inputs["Scale"])
    bsdf = node("ShaderNodeBsdfDiffuse")
    out = node("ShaderNodeOutputMaterial")
    t.links.new(c.outputs[0], bsdf.inputs[0])
    t.links.new(bsdf.outputs[0], out.inputs[0])
    image = node("ShaderNodeTexImage", name="target")
    t.nodes.active = image
    return image


# ---------------------------------------------------------------- objects

def put(ob, layer):
    ob["layer"] = layer
    return ob


class Kit:
    """Adds shapes to one layer (Props, Super, Ground, Far or Trees), with an optional position and turn."""
    def __init__(self, layer="Props", at=(0, 0, 0), turn=0.0):
        self.layer, self.m = layer, Matrix.Translation(at) @ Matrix.Rotation(math.radians(turn), 4, "Z")

    def at(self, x, y, z=0.0, turn=0.0):
        k = Kit(self.layer)
        k.m = self.m @ Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(turn), 4, "Z")
        return k

    def add(self, ob):
        ob.data.transform(self.m)
        return put(ob, self.layer)

    def box(self, size, loc, paint, rot=(0, 0, 0), bevel=0.0):
        """loc is the middle of the base."""
        return self.add(box("b", size, (loc[0], loc[1], loc[2] + size[2] / 2), paint, rot=rot, bevel=bevel, seg=1))

    def tube(self, pts, r, paint, seg=6):
        return self.add(tube("t", pts, r, paint, seg=seg))

    def drum(self, r, h, loc, paint, seg=12, r2=None):
        r2 = r if r2 is None else r2
        return self.add(lathe("d", [(r, 0), (r2, h)], paint, seg=seg, loc=loc))

    def prism(self, outline, y0, y1, paint, axis="Y", smooth=0.0):
        """An outline of (x, z) points pulled along Y, or (y, z) points along X."""
        def p(a, z, d):
            return (a, d, z) if axis == "Y" else (d, a, z)
        return self.add(rings("p", [[p(a, z, d) for a, z in outline] for d in (y0, y1)], paint, smooth=smooth))

    def gable(self, w, d, h, rise, loc, wall, roof, over=.6):
        """A building with a pitched roof, ridge along X. w along X, d along Y."""
        x, y, z = loc
        k = self.at(x, y, z)
        k.box((w, d, h), (0, 0, 0), wall)
        k.prism([(-d / 2, h), (d / 2, h), (0, h + rise)], -w / 2, w / 2, wall, "X")
        s, t = d / 2 + over, .18
        drop = rise * over / (d / 2)
        k.prism([(-s, h - drop + .05), (0, h + rise + .05), (s, h - drop + .05), (s, h - drop + .05 + t), (0, h + rise + .1 + t), (-s, h - drop + .05 + t)],
                -w / 2 - over, w / 2 + over, roof, "X")
        return k

    def hip(self, w, d, h, rise, loc, roof, over=1.0):
        """A hipped roof on its own, base at height h."""
        x, y, z = loc
        a, b = w / 2 + over, d / 2 + over
        r = max(a - b, .2)
        v = [(-a, -b, h), (a, -b, h), (a, b, h), (-a, b, h), (-r, 0, h + rise), (r, 0, h + rise)]
        f = [(0, 1, 5, 4), (1, 2, 5), (2, 3, 4, 5), (3, 0, 4), (3, 2, 1, 0)]
        ob = make("hip", v, f, roof, smooth=0)
        ob.data.transform(Matrix.Translation((x, y, z)))
        return self.add(ob)

    def windows(self, n, size, start, step, paint="glass", frame="white", out=(0, -1)):
        """A row of n windows on a wall. start is the middle of the first one, step the distance along the wall."""
        w, h = size
        ax = Vector((-out[1], out[0], 0))
        for i in range(n):
            c = Vector(start) + ax * step * i
            for s, d, p in ((.12, .05, frame), (0, .09, paint)):
                dims = (w + 2 * s, d * 2, h + 2 * s) if out[0] == 0 else (d * 2, w + 2 * s, h + 2 * s)
                self.box(dims, (c.x, c.y, c.z - h / 2 - s), p)


# ---------------------------------------------------------------- plants

def blob(r, paint, seed, squash=.75, sub=2, rough=.30):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    rng = np.random.default_rng(seed)
    w = rng.normal(size=(7, 3)) * 2.4
    ph = rng.random(7) * 6.28
    for v in bm.verts:
        k = 1 + rough * float(np.mean(np.sin(w @ np.array(v.co) + ph))) * 1.6
        v.co = Vector((v.co.x * r * k, v.co.y * r * k, v.co.z * r * k * squash))
    me = bpy.data.meshes.new("blob")
    lib.finish(bm, me, 60)
    ob = bpy.data.objects.new("blob", me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(lib.material(paint))
    ob["part"] = "Body"
    return ob


def face_up(ob):
    """Turns every face so that its front looks up. For open sheets, where Blender cannot tell the outside."""
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    for f in bm.faces:
        f.normal_update()
    bmesh.ops.reverse_faces(bm, faces=[f for f in bm.faces if f.normal.z < 0])
    bm.to_mesh(ob.data)
    bm.free()
    return ob


def leaves(obs, count, size, paint, seed):
    """Loose leaf clusters standing out of the crown, so that its outline is not a smooth ball."""
    rng = np.random.default_rng(seed)
    pts = []
    for ob in obs:
        c = np.mean([v.co[:] for v in ob.data.vertices], 0)
        pts += [(np.array(p.center), np.array(p.center) - c) for p in ob.data.polygons]
    v, f = [], []
    for i in rng.choice(len(pts), count, replace=count > len(pts)):
        p, n = pts[i]
        n = n / (np.linalg.norm(n) + 1e-6)
        if n[2] < -.55:
            continue
        a = np.cross(n, rng.normal(size=3))
        a /= np.linalg.norm(a) + 1e-6
        d = n * .55 + a * .8 + np.array([0, 0, .15])
        side = np.cross(n, a)
        s = size * rng.uniform(.6, 1.25)
        k = len(v)
        v += [p - side * s * .5, p + side * s * .5, p + d * s + side * s * .18, p + d * s - side * s * .18]
        f.append((k, k + 1, k + 2, k + 3))
    ob = make("leaves", v, f, paint, smooth=60, normals=False)
    return face_up(ob)


def hollow(obs):
    """Drops the faces of each part of a crown that lie inside another part or face the ground."""
    trees = [lib.tree_of(o) for o in obs]
    for i, o in enumerate(obs):
        bm = bmesh.new()
        bm.from_mesh(o.data)
        dead = []
        for f in bm.faces:
            c = f.calc_center_median()
            if f.normal.z < -.75:
                dead.append(f)
                continue
            for j, t in enumerate(trees):
                if j != i:
                    p, n, _, dist = t.find_nearest(c)
                    if (c - p).dot(n) < -.05:
                        dead.append(f)
                        break
        bmesh.ops.delete(bm, geom=dead, context="FACES")
        lib.finish(bm, o.data, 60)


def broadleaf(seed, h=13.0, spread=4.6, paint="leaf_a"):
    rng = random.Random(seed)
    obs = [tube("trunk", [(0, 0, -.5), (.2, .1, h * .3), (.1, -.1, h * .62)], [.42, .30, .2], "trunk", seg=6)]
    crown = []
    for i in range(6):
        a = i * 1.05 + rng.random()
        r = spread * (.52 + .2 * rng.random())
        d = spread * .5 if i else 0
        z = h * (.62 + .2 * rng.random()) if i else h * .80
        b = move(blob(r, paint, seed * 17 + i, .72, 1), (d * math.cos(a), d * math.sin(a), z))
        crown.append(b)
    hollow(crown)
    obs += crown
    obs.append(leaves(crown, 130, spread * .21, paint, seed))
    return obs


def palm(seed, h=11.0):
    rng = random.Random(seed)
    bend = 1.2 + rng.random()
    trunk = [(bend * (t * t), .3 * t, h * t) for t in (0, .25, .5, .75, 1)]
    trunk[0] = (0, 0, -.4)
    obs = [tube("trunk", trunk, [.30, .22, .19, .17, .15], "palm_trunk", seg=6)]
    top = Vector(trunk[-1])
    v, f = [], []
    for i in range(15):
        a = i * 2.4 + rng.random() * .4
        length = 3.7 + rng.random() * 1.0
        lift = .95 - .11 * (i % 8) + rng.random() * .15
        d = Vector((math.cos(a), math.sin(a), 0))
        s = Vector((-d.y, d.x, 0))
        prev = None
        for j in range(6):
            t = j / 5
            p = top + d * length * t * (1 - .12 * t) + Vector((0, 0, length * (lift * t - 1.15 * t * t)))
            w = (.10 + 1.0 * math.sin(math.pi * min(1, t * .86 + .10))) * .62
            row = [p - s * w - Vector((0, 0, w * .5)), p, p + s * w - Vector((0, 0, w * .5))]
            k = len(v)
            v += row
            if prev is not None:
                f += [(prev, prev + 1, k + 1, k), (prev + 1, prev + 2, k + 2, k + 1)]
            prev = k
    obs.append(make("fronds", v, f, "palm_leaf", smooth=30, normals=False))
    return obs


def bush(seed):
    crown = [move(blob(1.0 + .3 * i, "leaf_b" if i else "leaf_c", seed + i, .7, 1), (i * .9 - .8, (i % 2) * .7, .6)) for i in range(3)]
    hollow(crown)
    return crown + [leaves(crown, 62, .30, "leaf_c", seed)]


def leafy(px, count=26000, seed=3):
    """Paints small leaves over the green parts of the finished plant picture (0 to 1), so that a crown made of few faces
    reads as foliage: a dark gap between leaves, lighter leaves on top."""
    rng = np.random.default_rng(seed)
    h, w = px.shape[:2]
    k = max(1.0, w / 1024)
    m = np.full((h, w), .62, np.float32)
    for x, y, a, tone in zip(rng.uniform(0, w, count), rng.uniform(0, h, count), rng.uniform(0, math.pi, count), np.sort(rng.uniform(.72, 1.34, count))):
        r = int(8 * k)
        x0, x1, y0, y1 = max(0, int(x) - r), min(w, int(x) + r), max(0, int(y) - r), min(h, int(y) + r)
        gx, gy = np.meshgrid(np.arange(x0, x1) - x, np.arange(y0, y1) - y)
        along, across = gx * math.cos(a) + gy * math.sin(a), -gx * math.sin(a) + gy * math.cos(a)
        inside = (along / (6.2 * k))**2 + (across / (2.9 * k))**2 < 1
        m[y0:y1, x0:x1][inside] = tone * (1 - .10 * (np.abs(across[inside]) < .5 * k))
    green = np.clip((px[..., 1] - np.maximum(px[..., 0], px[..., 2])) * 14, 0, 1)[..., None]
    out = px.copy()
    out[..., :3] = np.clip(px[..., :3] * (1 + green * (m[..., None] - 1)), 0, 1)
    return out


PLANTS = {"tree1": lambda: broadleaf(3, 14, 5.2, "leaf_a"), "tree2": lambda: broadleaf(8, 17, 5.0, "leaf_b"), "tree3": lambda: broadleaf(21, 11, 4.6, "leaf_c"),
          "palm1": lambda: palm(5, 11), "palm2": lambda: palm(9, 8.5), "bush": lambda: bush(4)}


# ---------------------------------------------------------------- land that is far away

def hills(layer, paint, r0, r1, height, rows=26, cols=150, arc=(0, 360)):
    """A ring of land. height(x, y) gives metres."""
    full = arc[1] - arc[0] >= 360
    rs = []
    for i in range(rows):
        r = r0 * (r1 / r0)**(i / (rows - 1))
        ring = []
        for j in range(cols):
            a = math.radians(arc[0] + (arc[1] - arc[0]) * j / (cols if full else cols - 1))
            x, y = r * math.cos(a), r * math.sin(a)
            ring.append((x, y, height(x, y)))
        rs.append(ring)
    v = [p for r in rs for p in r]
    f = lib.grid_faces(rows, cols, full)
    ob = make("hills", v, f, paint, smooth=60, normals=False)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    for q in bm.faces:
        q.normal_update()
    if sum(q.normal.z for q in bm.faces) < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    lib.finish(bm, ob.data, 60)
    return put(ob, layer)


def island(layer, paint, x, y, rx, ry, h, seed, seg=52, rows=10, base=0.0, turn=0.0):
    rng = np.random.default_rng(seed)
    ph, am = rng.random(5) * 6.28, rng.random(5) * .16
    rs = []
    for i in range(rows):
        t = i / (rows - 1)
        ring = []
        for j in range(seg):
            a = 2 * math.pi * j / seg
            edge = 1 + sum(am[k] * math.sin((k + 1) * a + ph[k]) for k in range(5))
            s = math.cos(t * math.pi / 2)**.8 if i < rows - 1 else .02
            bump = 1 + .16 * math.sin(3 * a + ph[0] + 4 * t) + .10 * math.sin(7 * a + ph[1]) + .05 * math.sin(16 * a + 9 * t + ph[2])
            z = h * (math.sin(t * math.pi / 2)**.8) * (bump if 0 < i < rows - 1 else 1)
            ring.append((rx * s * edge * math.cos(a), ry * s * edge * math.sin(a), base + (z if i else -h * .1)))
        rs.append(ring)
    return put(move(rings("island", rs, paint, smooth=60), (x, y, 0), (0, 0, turn)), layer)


def ground_plane(paint, half, z, step, hole=None, layer="Ground"):
    n = max(2, int(2 * half / step))
    v = [(-half + 2 * half * i / n, -half + 2 * half * j / n, z) for j in range(n + 1) for i in range(n + 1)]
    f = []
    for j in range(n):
        for i in range(n):
            cx, cy = -half + 2 * half * (i + .5) / n, -half + 2 * half * (j + .5) / n
            if hole and hole(cx, cy):
                continue
            k = j * (n + 1) + i
            f.append((k, k + 1, k + n + 2, k + n + 1))
    return put(make("ground", v, f, paint, smooth=0, normals=False), layer)


# ---------------------------------------------------------------- a grey warship, used at the quay and at sea

def warship(k, L=72.0, B=9.5, deck=4.2):
    """Simple corvette, bow along +X, waterline at z = 0."""
    st = []
    for i in range(15):
        t = i / 14
        x = -L / 2 + L * t
        w = B / 2 * min(1.0, 1.05 - max(0, (t - .52) / .48)**2.1 * 1.03) * (.90 + .10 * min(1, t * 6))
        d = deck + max(0, t - .55)**2 * 9
        st.append([(x - .0, -max(w, .05), d), (x - 1.2 * t * 0, -max(w * .82, .04), .15), (x, -max(w * .74, .03), -1.0),
                   (x, max(w * .74, .03), -1.0), (x, max(w * .82, .04), .15), (x, max(w, .05), d)])
    k.add(rings("hull", st, "navy_hull", smooth=30))
    k.add(face_up(rings("deck", [[(r[0][0], r[0][1] * .98, r[0][2] + .04), (r[-1][0], r[-1][1] * .98, r[-1][2] + .04)] for r in st], "navy_deck", caps=False, closed=False)))
    k.add(rings("boot", [[(p[0], p[1] * 1.01, min(p[2], .55)) for p in (r[1], r[2], r[3], r[4])] for r in st], "boot", caps=False, closed=False))
    k.add(tower("h1", [(deck, -14, 13, 4.0, 1.5, .4), (deck + 2.8, -13.5, 11.8, 3.7, 1.5, .4)], "navy_house"))
    k.add(tower("h2", [(deck + 2.8, 0, 11.4, 3.4, 1.5, .4), (deck + 5.4, .4, 9.6, 3.1, 1.5, .4)], "navy_house"))
    k.add(tower("win", [(deck + 4.1, 5.2, 10.75, 3.33, 1.5, .4), (deck + 4.9, 5.2, 10.15, 3.24, 1.5, .4)], "glass"))
    k.add(tower("f", [(deck + 2.8, -9, -4.4, 1.5, .7, .7), (deck + 7, -9.8, -5.8, 1.2, .6, .6)], "navy_house"))
    k.add(tower("f2", [(deck + 7, -9.7, -5.9, 1.1, .5, .5), (deck + 7.7, -9.8, -6.1, 1.05, .5, .5)], "boot"))
    top = deck + 5.4
    for dx, dy in ((0, 0), (-2.4, 1.2), (-2.4, -1.2)):
        k.tube([(2 + dx, dy, top), (.8, 0, top + 8.5)], .12, "steel", 5)
    k.tube([(.8, -2.2, top + 6), (.8, 2.2, top + 6)], .08, "steel", 4)
    k.tube([(.8, 0, top + 8), (.8, 0, top + 12)], .07, "steel", 4)
    k.box((.5, 3.0, .8), (1.6, 0, top + 4.2), "white")
    gz = deck + 2.0 * 0 + 1.0
    k.add(tower("gun", [(gz, 18, 22.4, 1.5, 1, .8), (gz + 2, 18.6, 21.4, 1.1, .8, .8)], "navy_house"))
    k.tube([(21, 0, gz + 1.2), (26.5, 0, gz + 1.9)], .13, "steel", 6)
    k.box((5, 2.2, 1.2), (-19, 0, deck), "white", bevel=.4)
    k.box((3, 4.5, 2.2), (-25, 0, deck), "navy_house")
    rail = [r[0] for r in st]
    for s in (1, -1):
        k.tube([(p[0], p[1] * .97 * s, p[2] + 1.0) for p in rail[:-1]], .04, "white", 3)
        for p in rail[:-1]:
            k.tube([(p[0], p[1] * .97 * s, p[2]), (p[0], p[1] * .97 * s, p[2] + 1.0)], .04, "white", 3)


# ---------------------------------------------------------------- water

def sea(xs, ys, z=0.0):
    """Flat water. xs and ys are the grid lines, close together where the foam needs it."""
    v = [(x, y, z) for y in ys for x in xs]
    n = len(xs)
    f = [(j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i) for j in range(len(ys) - 1) for i in range(n - 1)]
    return put(make("sea", v, f, "dark", smooth=0, normals=False), "Sea")
