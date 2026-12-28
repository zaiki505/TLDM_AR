"""Shared modelling helpers for the TLDM_AR vehicles. Runs in Blender 5 (or the bpy package).

Units are metres at full size. X points to the bow or nose, Y to port, Z up.
Every object gets one paint from PAINTS. bake.py turns the paints into one texture set per vehicle.
"""
import math
import bpy
import bmesh
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

# name: (sRGB hex, roughness, metallic, skin role, detail)
# skin role: 0 keeps its own colour, 1 takes the skin's primary colour, 2 the secondary colour.
# detail: 0 plain, 1 aircraft panels around X, 2 wing panels, 3 ship plating, 4 corrugated, 5 deck grip
PAINTS = {
    "primary":      ("FFFFFF", 0.42, 0.0, 1, 1),
    "primary_wing": ("FFFFFF", 0.42, 0.0, 1, 2),
    "primary_rib":  ("FFFFFF", 0.45, 0.0, 1, 4),
    "primary_flat": ("FFFFFF", 0.45, 0.0, 1, 0),
    "hull":         ("FFFFFF", 0.50, 0.0, 1, 3),
    "second":       ("FFFFFF", 0.48, 0.0, 2, 0),
    "house":        ("FFFFFF", 0.50, 0.0, 2, 3),
    "antifoul":     ("A5231C", 0.62, 0.0, 0, 3),
    "boottop":      ("17191C", 0.55, 0.0, 0, 0),
    "deck":         ("565E66", 0.85, 0.0, 0, 5),
    "rubber":       ("1B1C1E", 0.88, 0.0, 0, 0),
    "dark":         ("2A2D31", 0.55, 0.2, 0, 0),
    "black":        ("121315", 0.50, 0.0, 0, 0),
    "steel":        ("8B9197", 0.35, 0.6, 0, 0),
    "alloy":        ("B9BEC3", 0.32, 0.5, 0, 0),
    "burnt":        ("7A5A45", 0.45, 0.6, 0, 0),
    "brass":        ("B08A3E", 0.35, 0.6, 0, 0),
    "glass":        ("16242F", 0.08, 0.0, 0, 0),
    "glassframe":   ("30353B", 0.45, 0.2, 0, 0),
    "white":        ("EEF0F1", 0.50, 0.0, 0, 0),
    "offwhite":     ("D9DCDD", 0.55, 0.0, 0, 0),
    "yellow":       ("F2B51D", 0.50, 0.0, 0, 0),
    "red":          ("C8191F", 0.50, 0.0, 0, 0),
    "blue":         ("16246B", 0.50, 0.0, 0, 0),
    "flag_red":     ("CC0000", 0.50, 0.0, 0, 0),
    "flag_white":   ("FFFFFF", 0.50, 0.0, 0, 0),
    "flag_blue":    ("000066", 0.50, 0.0, 0, 0),
    "flag_yellow":  ("FFCC00", 0.50, 0.0, 0, 0),
    "skyblue":      ("4C9BD6", 0.50, 0.0, 0, 0),
    "orange":       ("E2601B", 0.60, 0.0, 0, 0),
    "olive":        ("4E5B3C", 0.60, 0.0, 0, 0),
    "rope":         ("B79E6E", 0.90, 0.0, 0, 0),
    "greenlamp":    ("0E8A4A", 0.20, 0.0, 0, 0),
    "redlamp":      ("D01818", 0.20, 0.0, 0, 0),
}

# paints that bring their own textures: name -> (tone picture, normal map), read through the UV map called "src"
SOURCE_TEXTURES = {}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def material(name):
    m = bpy.data.materials.get(name)
    return m or bpy.data.materials.new(name)


def make(name, verts, faces, paint, part="Body", smooth=40.0, normals=True):
    """Creates a mesh object. smooth is the angle below which edges are shaded smooth (0 = flat)."""
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    me.validate()
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    if normals:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    finish(bm, me, smooth)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(material(paint))
    ob["part"] = part
    return ob


def finish(bm, me, smooth):
    limit = math.radians(smooth)
    for f in bm.faces:
        f.smooth = smooth > 0
    for e in bm.edges:
        e.smooth = len(e.link_faces) == 2 and e.calc_face_angle(0.0) < limit
    bm.to_mesh(me)
    bm.free()


def resmooth(ob, smooth):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    finish(bm, ob.data, smooth)


def move(ob, loc=(0, 0, 0), rot=(0, 0, 0)):
    """Bakes a rotation (degrees, XYZ) and then a translation into the mesh."""
    m = Matrix.Translation(loc)
    for axis, a in zip("XYZ", rot):
        if a:
            m = m @ Matrix.Rotation(math.radians(a), 4, axis)
    ob.data.transform(m)
    return ob


def mirror(ob, plane="Y"):
    """A mirrored copy on the other side."""
    me = ob.data.copy()
    me.transform(Matrix.Scale(-1, 4, Vector((0, 1, 0) if plane == "Y" else (1, 0, 0))))
    me.flip_normals()
    cp = bpy.data.objects.new(ob.name + "_m", me)
    bpy.context.scene.collection.objects.link(cp)
    cp["part"] = ob["part"]
    return cp


def both(*obs):
    return [o for ob in obs for o in (ob, mirror(ob))]


# ---------------------------------------------------------------- basic solids

def grid_faces(rows, cols, closed=True):
    out = []
    for i in range(rows - 1):
        for j in range(cols if closed else cols - 1):
            k = (j + 1) % cols
            out.append((i * cols + j, i * cols + k, (i + 1) * cols + k, (i + 1) * cols + j))
    return out


def rings(name, ring_list, paint, part="Body", caps=True, smooth=40.0, closed=True):
    """Skin over a list of point rings with equal counts."""
    n = len(ring_list[0])
    verts = [p for r in ring_list for p in r]
    faces = grid_faces(len(ring_list), n, closed)
    if caps:
        faces.append(tuple(range(n))[::-1])
        faces.append(tuple(range((len(ring_list) - 1) * n, len(ring_list) * n)))
    return make(name, verts, faces, paint, part, smooth)


def lathe(name, profile, paint, part="Body", seg=24, axis="Z", loc=(0, 0, 0), smooth=40.0, caps=True):
    """profile: (radius, height) pairs, turned around an axis."""
    rs = []
    for r, h in profile:
        ring = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            c, s = max(r, 1e-4) * math.cos(a), max(r, 1e-4) * math.sin(a)
            p = {"Z": (c, s, h), "X": (h, c, s), "Y": (s, h, c)}[axis]
            ring.append((p[0] + loc[0], p[1] + loc[1], p[2] + loc[2]))
        rs.append(ring)
    return rings(name, rs, paint, part, caps, smooth)


def tube(name, pts, r, paint, part="Body", seg=8, flat=None, smooth=50.0):
    """Round bar through points. r may be a list. flat=(axis vector, factor) squashes it into a strut."""
    pts = [Vector(p) for p in pts]
    rr = r if isinstance(r, (list, tuple)) else [r] * len(pts)
    rs = []
    up = None
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if up is None:
            up = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
        if flat:
            up = Vector(flat[0])
        a = d.cross(up).normalized()
        b = a.cross(d).normalized()
        k = flat[1] if flat else 1.0
        rs.append([p + a * (rr[i] * math.cos(t) * k) + b * (rr[i] * math.sin(t))
                   for t in (2 * math.pi * j / seg for j in range(seg))])
    return rings(name, rs, paint, part, True, smooth)


def box(name, size, loc, paint, part="Body", bevel=0.0, rot=(0, 0, 0), seg=2):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    if bevel:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=seg, affect="EDGES", profile=0.5)
    me = bpy.data.meshes.new(name)
    finish(bm, me, 40.0)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(material(paint))
    ob["part"] = part
    return move(ob, loc, rot)


def torus(name, R, r, loc, paint, part="Body", axis="Z", seg=24, sec=8):
    rs = []
    for i in range(seg + 1):
        a = 2 * math.pi * i / seg
        ring = []
        for j in range(sec):
            t = 2 * math.pi * j / sec
            c, s, h = (R + r * math.cos(t)) * math.cos(a), (R + r * math.cos(t)) * math.sin(a), r * math.sin(t)
            p = {"Z": (c, s, h), "X": (h, c, s), "Y": (s, h, c)}[axis]
            ring.append([p[k] + loc[k] for k in range(3)])
        rs.append(ring)
    return rings(name, rs, paint, part, False)


def wheel(name, r, w, loc, part="Body", hub="steel"):
    """Tyre with a rounded tread and a dished hub, axle along Y."""
    h = w / 2
    tyre = [(r * .56, -h * .7), (r * .75, -h), (r * .92, -h * .85), (r * .985, -h * .5), (r, 0),
            (r * .985, h * .5), (r * .92, h * .85), (r * .75, h), (r * .56, h * .7)]
    lathe(name, tyre, "rubber", part, 28, "Y", loc)
    disc = [(r * .10, -h * .95), (r * .22, -h * .9), (r * .26, -h * .55), (r * .5, -h * .45), (r * .57, -h * .75),
            (r * .57, h * .75), (r * .5, h * .45), (r * .26, h * .55), (r * .22, h * .9), (r * .10, h * .95)]
    lathe(name + "_hub", disc, hub, part, 20, "Y", loc)


# ---------------------------------------------------------------- lofted bodies

def pchip(xs, ys, x):
    """Smooth interpolation through stations without overshoot."""
    xs, ys = np.asarray(xs, float), np.asarray(ys, float)
    if xs[0] > xs[-1]:
        xs, ys = xs[::-1], ys[::-1]
    h, d = np.diff(xs), np.diff(ys) / np.diff(xs)
    m = np.zeros_like(ys)
    for i in range(1, len(xs) - 1):
        if d[i - 1] * d[i] > 0:
            w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
            m[i] = (w1 + w2) / (w1 / d[i - 1] + w2 / d[i])
    m[0], m[-1] = d[0], d[-1]
    x = np.clip(np.asarray(x, float), xs[0], xs[-1])
    i = np.clip(np.searchsorted(xs, x) - 1, 0, len(h) - 1)
    t = (x - xs[i]) / h[i]
    return ((2 * t**3 - 3 * t**2 + 1) * ys[i] + (t**3 - 2 * t**2 + t) * h[i] * m[i]
            + (-2 * t**3 + 3 * t**2) * ys[i + 1] + (t**3 - t**2) * h[i] * m[i + 1])


def fuselage(name, stations, paint, part="Body", cuts=60, seg=48, power=None):
    """stations: (x, half width, bottom z, top z, exponent, height share of the widest point)."""
    st = np.array(sorted(stations), float)
    xs = np.unique(np.concatenate([np.linspace(st[0, 0], st[-1, 0], cuts), st[:, 0]]))
    if power:  # more rings near a round nose or tail
        for x0, span in power:
            xs = np.unique(np.concatenate([xs, x0 + span * (1 - np.cos(np.linspace(0, math.pi / 2, 9)))]))
            xs = xs[(xs >= st[0, 0]) & (xs <= st[-1, 0])]
    v = [pchip(st[:, 0], st[:, k], xs) for k in range(1, 6)]
    rs = []
    for i, x in enumerate(xs):
        w, zb, zt, n, share = (float(a[i]) for a in v)
        zm = zb + (zt - zb) * share
        ring = []
        for j in range(seg):
            a = 2 * math.pi * j / seg
            c, s = math.cos(a), math.sin(a)
            y = w * math.copysign(abs(c) ** (2 / n), c)
            z = math.copysign(abs(s) ** (2 / n), s)
            ring.append((x, y, zm + z * (zt - zm if z > 0 else zm - zb)))
        rs.append(ring)
    return rings(name, rs, paint, part)


def airfoil(n=14, thick=0.14, blunt=0.0):
    """Closed section, chord 0 (leading edge) to 1."""
    xs = 0.5 * (1 - np.cos(np.linspace(0, math.pi, n)))
    def half(x):
        return 5 * thick * (0.2969 * np.sqrt(x) - 0.126 * x - 0.3516 * x**2 + 0.2843 * x**3 - 0.1036 * x**4) + blunt * x
    up = [(x, float(half(x)) * 1.15) for x in xs]
    lo = [(x, -float(half(x)) * 0.8) for x in xs]
    return up[::-1] + lo[1:]


def wing(name, stations, paint, part="Body", thick=0.14, vertical=False, blunt=0.0, n=14, cut=(0.0, 1.0)):
    """stations: (span position, leading edge x, chord, height). cut keeps a slice of the chord."""
    sec = airfoil(n, thick, blunt)
    a, b = cut
    if cut != (0.0, 1.0):
        up = [p for p in sec[:n][::-1]]
        lo = [sec[0 + n - 1]] + sec[n:]
        ux, uz = zip(*up)
        lx, lz = zip(*lo)
        t = np.linspace(a, b, max(4, int(n * (b - a)) + 2))
        sec = [(x, float(np.interp(x, ux, uz))) for x in t[::-1]] + [(x, float(np.interp(x, lx, lz))) for x in t]
    rs = []
    for s, le, c, h in stations:
        ring = []
        for x, z in sec:
            if vertical:
                ring.append((le - x * c, h + z * c, s))
            else:
                ring.append((le - x * c, s, h + z * c))
        rs.append(ring)
    return rings(name, rs, paint, part, True, 35.0)


def tower(name, levels, paint, part="Body", corner=6, smooth=35.0):
    """Superstructure block. levels: (z, back x, front x, half width, front radius, back radius)."""
    rs = []
    for z, x0, x1, hw, rf, rb in levels:
        ring = []
        for cx, cy, r, a0 in ((x1 - rf, hw - rf, rf, 0), (x0 + rb, hw - rb, rb, 90),
                              (x0 + rb, -hw + rb, rb, 180), (x1 - rf, -hw + rf, rf, 270)):
            for k in range(corner + 1):
                a = math.radians(a0 + 90 * k / corner)
                ring.append((cx + r * math.cos(a), cy + r * math.sin(a), z))
        rs.append(ring)
    return rings(name, rs, paint, part, True, smooth)


# ---------------------------------------------------------------- surface patches: windows, doors, markings

def tree_of(obs):
    verts, polys = [], []
    for ob in (obs if isinstance(obs, (list, tuple)) else [obs]):
        k = len(verts)
        verts += [v.co.copy() for v in ob.data.vertices]
        polys += [[k + i for i in p.vertices] for p in ob.data.polygons]
    return BVHTree.FromPolygons(verts, polys)


def rounded(pts, r, seg=4):
    """Rounds the corners of a 2D outline."""
    out = []
    n = len(pts)
    for i in range(n):
        p, a, b = Vector(pts[i]), Vector(pts[i - 1]), Vector(pts[(i + 1) % n])
        da, db = (a - p), (b - p)
        k = min(r, da.length * .45, db.length * .45)
        s, e = p + da.normalized() * k, p + db.normalized() * k
        for j in range(seg + 1):
            t = j / seg
            out.append(tuple(s * (1 - t)**2 + p * (2 * t * (1 - t)) + e * t**2))
    return out


def rect(u0, v0, u1, v1, r=0.05):
    return rounded([(u0, v0), (u1, v0), (u1, v1), (u0, v1)], r)


def circle(u, v, r, seg=24):
    return [(u + r * math.cos(2 * math.pi * i / seg), v + r * math.sin(2 * math.pi * i / seg)) for i in range(seg)]


def star(u, v, R, r, n=14, turn=0.0):
    return [(u + (R if i % 2 == 0 else r) * math.sin(math.pi * i / n + turn),
             v + (R if i % 2 == 0 else r) * math.cos(math.pi * i / n + turn)) for i in range(2 * n)]


def fan(pts, centre):
    """Triangles around a centre, for outlines that are not convex."""
    n = len(pts)
    return list(pts) + [centre], [(i, (i + 1) % n, n) for i in range(n)]


def malaysian_flag():
    """The Jalur Gemilang in its official shape: 2 wide, 1 high, from the top left corner, y upwards.

    Returns (paint, points, faces, layer). Fourteen stripes with red on top, a canton over the upper eight,
    and a crescent that opens towards the fourteen-pointed star beside it.
    """
    out = []
    for i in range(14):
        a, n = (1.0, 8) if i < 8 else (0.0, 16)
        xs = np.linspace(a, 2, n + 1)
        out.append(("flag_red" if i % 2 == 0 else "flag_white", [(x, -y / 14) for x in xs for y in (i + 1, i)],
                    [(2 * j, 2 * j + 2, 2 * j + 3, 2 * j + 1) for j in range(n)], 0))
    out.append(("flag_blue", [(x, -y / 14) for x in np.linspace(0, 1, 9) for y in (8, 0)],
                [(2 * j, 2 * j + 2, 2 * j + 3, 2 * j + 1) for j in range(8)], 1))
    n, y = 32, -2 / 7
    arc = lambda x, r, a: [(x + r * math.cos(t), y + r * math.sin(t)) for t in np.linspace(math.radians(a), math.radians(360 - a), n)]
    out.append(("flag_yellow", arc(.411, .2145, 54.7) + arc(.4585, .1905, 66.4), [(j, j + 1, n + j + 1, n + j) for j in range(n - 1)], 2))
    out.append(("flag_yellow", *fan(star(.625, y, .1785, .0714), (.625, y)), 2))
    return out


def grow(pts, d):
    """Offsets an outline outwards."""
    n = len(pts)
    area = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))
    sgn = 1 if area > 0 else -1
    out = []
    for i in range(n):
        a, p, b = Vector(pts[i - 1]), Vector(pts[i]), Vector(pts[(i + 1) % n])
        t = ((p - a).normalized() + (b - p).normalized())
        t = t.normalized() if t.length > 1e-9 else (b - a).normalized()
        out.append((p.x + sgn * t.y * d, p.y - sgn * t.x * d))
    return out


def flat_text(body, size, bold=0.0):
    """2D triangles of a text, centred on the origin."""
    cu = bpy.data.curves.new("txt", "FONT")
    cu.body, cu.size, cu.align_x, cu.align_y = body, size, "CENTER", "CENTER"
    cu.offset, cu.resolution_u = bold, 3
    ob = bpy.data.objects.new("txt", cu)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    vs = [(v.co.x, v.co.y) for v in me.vertices]
    fs = [tuple(p.vertices) for p in me.polygons]
    bpy.data.objects.remove(ob)
    return vs, fs


def patch(name, target, outline, origin, u, v, paint, lift=0.012, step=0.12, part="Body", reach=6.0, rim=0.0):
    """Projects a 2D outline (or text triangles) onto a surface and lifts it a little.

    origin, u, v place the drawing plane outside the target. The projection runs along -(u x v).
    """
    u, v, origin = Vector(u).normalized(), Vector(v).normalized(), Vector(origin)
    d = -u.cross(v).normalized()
    bm = bmesh.new()
    if isinstance(outline, tuple) and len(outline) == 2 and isinstance(outline[1], list):
        vs = [bm.verts.new((p[0], p[1], 0)) for p in outline[0]]
        for f in outline[1]:
            try:
                bm.faces.new([vs[i] for i in f])
            except ValueError:
                pass
        pts = outline[0]
    else:
        pts = outline
        bm.faces.new([bm.verts.new((p[0], p[1], 0)) for p in pts])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    lo = [min(p[k] for p in pts) for k in (0, 1)]
    hi = [max(p[k] for p in pts) for k in (0, 1)]
    for k in (0, 1):
        n = int((hi[k] - lo[k]) / step)
        for i in range(1, n + 1):
            co = [0, 0, 0]
            no = [0, 0, 0]
            co[k], no[k] = lo[k] + (hi[k] - lo[k]) * i / (n + 1), 1
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=co, plane_no=no)
    tree = target if isinstance(target, BVHTree) else tree_of(target)
    miss = []
    for w in bm.verts:
        o = origin + u * w.co.x + v * w.co.y
        hit, nrm, _, _ = tree.ray_cast(o, d, reach)
        if hit is None:
            miss.append(w)
            continue
        if nrm.dot(d) > 0:
            nrm = -nrm
        w.co = hit + nrm * lift
    if miss:
        bmesh.ops.delete(bm, geom=miss, context="VERTS")
    if rim > 0 and bm.faces:  # turn the edge down so the patch reads as solid
        edges = [e for e in bm.edges if e.is_boundary]
        r = bmesh.ops.extrude_edge_only(bm, edges=edges)
        bmesh.ops.translate(bm, vec=d * rim, verts=[g for g in r["geom"] if isinstance(g, bmesh.types.BMVert)])
    if not bm.faces:
        bm.free()
        print("patch missed its target:", name)
        return None
    for f in bm.faces:
        f.normal_update()
    if sum(f.normal.dot(d) * f.calc_area() for f in bm.faces) > 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    finish(bm, me, 30.0)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    me.materials.append(material(paint))
    ob["part"] = part
    return ob


def window(name, target, outline, origin, u, v, frame=0.035, step=0.12, part="Body", glass="glass", lift=0.012):
    patch(name + "_frame", target, grow(outline, frame), origin, u, v, "glassframe", lift, step, part, rim=lift * 1.5)
    patch(name, target, outline, origin, u, v, glass, lift * 1.9, step, part)


PORT = ((-1, 0, 0), (0, 0, 1))      # u, v when looking at the port side from outside
STARBOARD = ((1, 0, 0), (0, 0, 1))


def on_sides(fn):
    """Calls fn(side sign, origin y, u, v, flip) for port and starboard. flip mirrors X in the drawing plane."""
    fn(1, PORT, -1)
    fn(-1, STARBOARD, 1)


def cut_paint(ob, z, below):
    """Splits a mesh at a height and paints the part below it."""
    me = ob.data
    if below not in [m.name for m in me.materials]:
        me.materials.append(material(below))
    idx = [m.name for m in me.materials].index(below)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, z), plane_no=(0, 0, 1))
    for f in bm.faces:
        if f.calc_center_median().z < z:
            f.material_index = idx
    bm.to_mesh(me)
    bm.free()


def triangles():
    return {ob.name: sum(len(p.vertices) - 2 for p in ob.data.polygons) for ob in bpy.data.objects if ob.type == "MESH"}


# ---------------------------------------------------------------- preview pictures

def preview(path, cam, target, lens=50, res=(1400, 900), samples=24, skin=("6B7682", "C9CED4")):
    """Quick Cycles picture with flat paints, to judge the shape."""
    def lin(h):
        c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
        return [x / 12.92 if x <= .04045 else ((x + .055) / 1.055)**2.4 for x in c] + [1]
    for m in bpy.data.materials:
        if m.name in PAINTS:
            hx, ro, me, role, _ = PAINTS[m.name]
            m.use_nodes = True
            b = m.node_tree.nodes.get("Principled BSDF")
            b.inputs["Base Color"].default_value = lin(skin[role - 1] if role else hx)
            b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = ro, me
    render(path, cam, target, lens, res, samples)


def render(path, cam, target, lens=50, res=(1400, 900), samples=24):
    sc = bpy.context.scene
    if "PreviewCam" not in bpy.data.objects:
        c = bpy.data.objects.new("PreviewCam", bpy.data.cameras.new("PreviewCam"))
        sc.collection.objects.link(c)
        s = bpy.data.objects.new("PreviewSun", bpy.data.lights.new("PreviewSun", "SUN"))
        s.data.energy, s.data.angle = 3.0, 0.05
        s.rotation_euler = (math.radians(40), math.radians(15), math.radians(-35))
        sc.collection.objects.link(s)
        w = bpy.data.worlds.new("PreviewWorld")
        sc.world = w
        w.use_nodes = True
        w.node_tree.nodes["Background"].inputs[0].default_value = (.55, .65, .78, 1)
        w.node_tree.nodes["Background"].inputs[1].default_value = 0.7
    c = bpy.data.objects["PreviewCam"]
    c.data.lens = lens
    c.location = cam
    c.rotation_euler = (Vector(target) - Vector(cam)).to_track_quat("-Z", "Y").to_euler()
    sc.camera = c
    sc.render.engine = "CYCLES"
    sc.cycles.samples, sc.cycles.use_denoising = samples, True
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.view_settings.view_transform = "Standard"
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
