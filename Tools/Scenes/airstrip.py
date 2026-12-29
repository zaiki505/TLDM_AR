"""Jungle airstrip for the Twin Pioneer. The runway lies along X. At the start the camera looks towards 134 degrees."""
import math
import random

import numpy as np

import scene_lib as S
from scene_lib import Kit

SCALE = .039
SUN_FROM = 295
GROUND_HALF, FAR_HALF, FAR_TILE = 150.0, 1150.0, 160.0
HAZE_FROM, HAZE_LENGTH = 130.0, 1100.0
RUNWAY = (-112.0, 146.0, 8.6)          # from, to, half width
APRON = (-86.0, -22.0, 26.0, 52.0)     # x0, x1, y0, y1
TAXI = (-46.0, -36.0)


def view_limit(x, y):
    """How high a plant or the forest may stand here, in metres. Higher ones would hide the mission markers and the
    plane, because the mission camera looks across the forest edge from 6 to 8 metres away, whichever way the scene turns."""
    return 3.1 + max(math.hypot(x, y) - 25.6, 0) * .27


def clearing(x, y):
    """How far a point is outside the open ground, in metres. Negative inside."""
    a = np.maximum(np.abs(x - 6) - 142, np.abs(y) - 34)
    b = np.maximum(np.abs(x + 42) - 74, np.abs(y - 50) - 44)
    c = np.hypot(x - 52, y + 44) - 26
    wob = 4 * np.sin(x * .07 + 1) + 3 * np.sin(y * .11 + x * .03)
    return np.minimum(np.minimum(a, b), c) + wob


def paint():
    n = 2048
    x, y = S.canvas(n, GROUND_HALF)
    a, b, fine = S.noise(n, 7, 1), S.noise(n, 26, 2), S.noise(n, 120, 3, 4)
    c = lambda h: np.array(S.lin(h))
    g = S.mix(np.broadcast_to(c("5F8A3C"), (n, n, 3)), c("86A04E"), a)
    g = S.mix(g, c("4A7433"), S.smooth(.55, .9, b))
    g = S.mix(g, c("A79A62"), S.smooth(.62, .95, .6 * a + .4 * fine) * .75)
    # bare earth beside the hard ground and where cars drive
    x0, x1, w = RUNWAY
    edge = np.maximum(np.maximum(x0 - x, x - x1), np.abs(y) - w)
    ap = np.maximum(np.maximum(APRON[0] - x, x - APRON[1]), np.maximum(APRON[2] - y, y - APRON[3]))
    tx = np.maximum(np.maximum(TAXI[0] - x, x - TAXI[1]), np.maximum(-y, y - 30))
    hard = np.minimum(np.minimum(edge, ap), tx)
    dirt = c("A98C62") * (.8 + .4 * fine[..., None])
    g = S.mix(g, dirt, S.smooth(2.6, .2, hard + (b - .5) * 4.5) * .9)
    road = np.abs(y - (74 + 5 * np.sin(x * .05))) - 1.9 + (fine - .5) * 1.4
    road = np.maximum(road, np.maximum(-112 - x, x - 26))
    path = np.abs(x - (30 + 5 * np.sin(y * .12))) - 1.1 + (fine - .5) * 1.2
    path = np.maximum(path, np.maximum(-52 - y, y + 9))
    g = S.mix(g, dirt * 1.08, S.smooth(.9, -.6, np.minimum(road, path)))
    # tarmac: grey, with old patches, tyre marks and paler concrete on the apron
    tar = c("6C6D6C") * (.86 + .24 * a[..., None] + .14 * (fine[..., None] - .5))
    tar = S.mix(tar, c("565757"), S.smooth(.70, .74, b) * .55)
    marks = np.exp(-((np.abs(y) - 2.6) / .8)**2) * S.smooth(-100, -80, x) * S.smooth(40, -30, x)
    tar = S.mix(tar, c("38383A"), marks * (.25 + .4 * S.noise(n, 60, 9, 3)))
    slab = c("A5A298") * (.84 + .3 * b[..., None])
    slab = S.mix(slab, c("6A6860"), S.smooth(.16, .0, np.minimum(4 - np.abs((x + 86) % 8 - 4), 3.25 - np.abs((y - 26) % 6.5 - 3.25))) * .6)
    oil = S.smooth(.76, .95, S.noise(n, 34, 21, 4))
    slab = S.mix(slab, c("55534E"), oil * .5)
    k = S.smooth(.25, -.25, edge + (fine - .5) * .5)
    g = S.mix(g, tar, np.maximum(k, S.smooth(.25, -.25, tx)))
    g = S.mix(g, slab, S.smooth(.2, -.2, ap))
    S.picture("ground", g, GROUND_HALF)

    x, y = S.canvas(n, FAR_HALF)
    a, b = S.noise(n, 9, 41), S.noise(n, 60, 42, 5)
    f = S.mix(np.broadcast_to(c("40682F"), (n, n, 3)), c("5E8638"), a)
    f = S.mix(f, c("2F5529"), S.smooth(.5, .95, b) * .8)
    f = S.mix(f, c("7F9548"), S.smooth(.78, .97, S.noise(n, 24, 44)) * .5)
    S.picture("far", f, FAR_HALF)


def forest(x, y):
    d = float(clearing(np.float64(x), np.float64(y)))
    r = math.hypot(x, y)
    if d < 6:
        return -3.0
    top = min(1.0, (d - 6) / 10) * (10.5 + 2.2 * math.sin(x * .13) * math.sin(y * .11) + 1.6 * math.sin(x * .31 + y * .23))
    a = math.atan2(y, x)
    ridge = 13 + 9 * math.sin(2 * a + .6) + 6 * math.sin(5 * a + 2) + 3 * math.sin(11 * a)
    rise = max(0.0, min(1.0, (r - 210) / 620))
    second = max(0.0, min(1.0, (r - 620) / 420))
    top = min(top, view_limit(x, y))
    return top + rise * rise * (3 - 2 * rise) * max(ridge, 2) + second**1.5 * (24 + 17 * math.sin(3 * a + 1.2) + 7 * math.sin(9 * a))


def ground_mesh():
    """A grid whose lines follow the edges of the hard ground, so each cell is either grass or tarmac."""
    xs = sorted({-GROUND_HALF, GROUND_HALF, RUNWAY[0], RUNWAY[1], APRON[0], APRON[1], *TAXI})
    ys = sorted({-GROUND_HALF, GROUND_HALF, -RUNWAY[2], RUNWAY[2], APRON[2], APRON[3]})
    v, f = [], []
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            k = len(v)
            v += [(xs[i], ys[j], 0), (xs[i + 1], ys[j], 0), (xs[i + 1], ys[j + 1], 0), (xs[i], ys[j + 1], 0)]
            f.append((k, k + 1, k + 2, k + 3))
    S.put(S.make("ground", v, f, "ground", smooth=0, normals=False), "Ground")


def detail_of(ob, co):
    out = np.zeros((len(co), 3), np.float32)
    for p in ob.data.polygons:
        cx, cy = p.center[0], p.center[1]
        hard = (RUNWAY[0] < cx < RUNWAY[1] and abs(cy) < RUNWAY[2]) or (APRON[0] < cx < APRON[1] and APRON[2] < cy < APRON[3]) \
            or (TAXI[0] < cx < TAXI[1] and 0 < cy < APRON[3])
        out[p.loop_indices[0]:p.loop_indices[0] + len(p.loop_indices)] = (1, 0, 0) if hard else (0, 1, 0)
    return out


def markings(k):
    flat = lambda x0, x1, y0, y1, p="line_white", z=.03: k.add(S.make("m", [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], [(0, 1, 2, 3)], p, smooth=0, normals=False))
    for i in range(16):
        x = -92 + 14.5 * i
        if x + 7 < 132:
            flat(x, x + 7, -.28, .28)
    for x0, x1 in ((-109, -101), (135, 143)):
        for i in range(8):
            y = -7.0 + 1.86 * i
            flat(x0, x1, y, y + .95)
    for s in (-1, 1):
        flat(-112, 146, s * 8.15 - .12, s * 8.15 + .12)
        flat(-72, -60, s * 4.2 - .8, s * 4.2 + .8)
        flat(100, 112, s * 4.2 - .8, s * 4.2 + .8)
    # yellow lead-in line to the apron
    pts = [(-30, .6), (-36, 2.2), (-40, 7), (-41, 14), (-41, 39)]
    for (xa, ya), (xb, yb) in zip(pts, pts[1:]):
        L = math.hypot(xb - xa, yb - ya)
        nx, ny = -(yb - ya) / L * .14, (xb - xa) / L * .14
        k.add(S.make("m", [(xa - nx, ya - ny, .035), (xb - nx, yb - ny, .035), (xb + nx, yb + ny, .035), (xa + nx, ya + ny, .035)], [(0, 1, 2, 3)], "line_yellow", smooth=0, normals=False))


def arch_hangar(k, w=25.0, d=30.0, h=9.6):
    """Curved-roof hangar with its doors open towards -Y."""
    n = 14
    side = 3.0
    curve = [(-w / 2 * math.cos(math.pi * i / n), side + (h - side) * math.sin(math.pi * i / n)) for i in range(n + 1)]
    outer = [(-w / 2, 0)] + curve + [(w / 2, 0)]
    inner = [(x * .965, z * .972) for x, z in outer]
    v = [(x, 0, z) for x, z in outer] + [(x, d, z) for x, z in outer]
    m = len(outer)
    k.add(S.make("shell", v, [(i, i + 1, i + 1 + m, i + m) for i in range(m - 1)], "sheet_green", smooth=30, normals=False))
    v = [(x, .1, z) for x, z in inner] + [(x, d - .2, z) for x, z in inner]
    k.add(S.make("inside", v, [(i + m, i + 1 + m, i + 1, i) for i in range(m - 1)], "inside", smooth=30, normals=False))
    for y, flip, p in ((d, False, "sheet_green"), (d - .2, True, "inside")):
        f = tuple(range(m))
        k.add(S.make("back", [(x, y, z) for x, z in outer], [f if not flip else f[::-1]], p, smooth=0, normals=False))
    rim = [(x, z) for x, z in outer]
    for (xa, za), (xb, zb), (xc, zc), (xd, zd) in zip(rim, rim[1:], inner, inner[1:]):
        k.add(S.make("rim", [(xa, -.05, za), (xb, -.05, zb), (xd, -.05, zd), (xc, -.05, zc)], [(3, 2, 1, 0)], "white", smooth=0, normals=False))
    # front above the doors, sliding doors pushed to both sides
    top = [(x, z) for x, z in inner if z > 6.2]
    a, b = top[0][0] - 1.3, top[-1][0] + 1.3
    k.add(S.make("front", [(a, .15, 6.1)] + [(x, .15, z) for x, z in top] + [(b, .15, 6.1)], [tuple(range(len(top) + 2))[::-1]], "sheet_green", smooth=0, normals=False))
    for s in (-1, 1):
        k.box((3.6, .25, 5.6), (s * (w / 2 - 2.4), -.35, 0), "sheet_grey")
        k.box((3.2, .25, 5.6), (s * (w / 2 - 4.6), -.02, 0), "sheet_grey")
    k.box((w - .8, .5, .35), (0, -.3, 5.75), "white")
    k.box((w * .93, d - .6, .06), (0, d / 2, 0), "concrete")
    for y in (6, 13, 20, 26):
        for (xa, za), (xb, zb) in zip(inner[1:-1:2], inner[3:-1:2]):
            k.tube([(xa * .98, y, za * .98), (xb * .98, y, zb * .98)], .12, "steel", 4)
    for x, y, p in ((-8, 22, "olive"), (-5, 24, "wood"), (7, 23, "red"), (8.5, 18, "blue")):
        k.box((2.2, 1.6, 1.7), (x, y, 0), p)


def control_tower(k):
    """Small timber and concrete tower with a glass cab."""
    k.box((5.4, 5.4, 6.6), (0, 0, 0), "white_wall")
    k.box((5.6, 5.6, .5), (0, 0, 3.1), "blue")
    k.windows(2, (1.2, 1.2), (-1.2, -2.7, 5.6), 2.4)
    k.windows(2, (1.2, 1.2), (2.7, -1.2, 5.6), 2.4, out=(1, 0))
    k.box((1.1, .16, 2.2), (0, -2.75, 0), "wood_dark")
    k.box((7.0, 7.0, .25), (0, 0, 6.6), "concrete")
    k.add(S.tower("cab", [(6.85, -2.4, 2.4, 2.4, .1, .1), (7.6, -2.4, 2.4, 2.4, .1, .1)], "white_wall"))
    k.add(S.tower("glass", [(7.6, -2.35, 2.35, 2.35, .1, .1), (9.1, -2.7, 2.7, 2.7, .1, .1)], "glass"))
    for a in range(8):
        t = math.radians(a * 45)
        q = 1 / max(abs(math.cos(t)), abs(math.sin(t)))
        k.tube([(2.38 * q * math.cos(t), 2.38 * q * math.sin(t), 7.55), (2.74 * q * math.cos(t), 2.74 * q * math.sin(t), 9.15)], .07, "white", 4)
    k.box((6.4, 6.4, .3), (0, 0, 9.1), "white")
    k.hip(5.6, 5.6, 9.35, 1.0, (0, 0, 0), "roof_red", .1)
    k.tube([(0, 0, 10), (0, 0, 14)], .06, "steel", 4)
    for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        k.tube([(s * 3.4, t * 3.4, 6.8), (s * 3.4, t * 3.4, 7.8)], .05, "white", 4)
    q = [(-3.4, -3.4), (3.4, -3.4), (3.4, 3.4), (-3.4, 3.4), (-3.4, -3.4)]
    for z in (7.3, 7.8):
        k.tube([(a, b, z) for a, b in q], .05, "white", 4)


def kampung_house(k, wall="wood", roof="roof_red"):
    """Timber house on posts with a steep roof."""
    for x in (-4, 0, 4):
        for y in (-2.6, 2.6):
            k.box((.3, .3, 1.6), (x, y, 0), "concrete")
    k.box((9.4, 6.2, .2), (0, 0, 1.5), "wood_dark")
    k.gable(9.0, 5.8, 2.7, 2.5, (0, 0, 1.7), wall, roof, .9)
    k.windows(3, (1.1, 1.2), (-3, -2.9, 3.8), 3.0, "wood_dark")
    k.windows(2, (1.0, 1.2), (4.5, -1.4, 3.8), 2.8, "wood_dark", out=(1, 0))
    k.gable(4, 3.4, 2.3, 1.4, (0, -4.4, 1.7), wall, roof, .6)
    for i in range(5):
        k.box((1.6, .4, .16), (0, -6.4 - .38 * i, 1.45 - .32 * i), "wood")


def truck(k, body="olive", tank=None):
    k.box((2.0, 2.2, 1.9), (2.6, 0, .7), body, bevel=.18)
    k.box((.08, 1.8, .8), (3.62, 0, 1.6), "glass")
    for s in (-1, 1):
        k.box((1.0, .06, .7), (2.7, s * 1.11, 1.65), "glass")
    k.box((6.2, 1.9, .35), (.4, 0, .6), "dark")
    if tank:
        k.add(S.lathe("tank", [(.2, -2.6), (1.0, -2.5), (1.0, 1.2), (.2, 1.3)], tank, seg=12, axis="X", loc=(0, 0, 1.95)))
    else:
        k.box((4.2, 2.2, 1.0), (-.8, 0, .95), body)
        k.prism([(-1.1, 1.95), (1.1, 1.95), (1.0, 2.7), (0, 3.0), (-1.0, 2.7)], -2.9, 1.3, "canvas", "X")
    for x in (2.5, -.9, -2.1):
        for s in (-1, 1):
            k.add(S.lathe("w", [(.48, -.16), (.48, .16)], "rubber", seg=10, axis="Y", loc=(x, s * .95, .48)))


def jeep(k, p="olive"):
    k.box((3.4, 1.6, .7), (0, 0, .5), p, bevel=.1)
    k.box((1.6, 1.5, .75), (-.7, 0, 1.2), "canvas", bevel=.12)
    k.box((.06, 1.4, .5), (.35, 0, 1.2), "glass", rot=(0, -12, 0))
    for x in (1.1, -1.1):
        for s in (-1, 1):
            k.add(S.lathe("w", [(.38, -.13), (.38, .13)], "rubber", seg=10, axis="Y", loc=(x, s * .75, .38)))


def windsock(k):
    k.tube([(0, 0, 0), (0, 0, 6.2)], .09, "white", 6)
    pts, rad = [(0, 0, 6), (1.0, .2, 6.0), (2.0, .4, 5.85), (3.0, .55, 5.6)], [.48, .42, .34, .26]
    for i in range(3):
        k.add(S.tube("sock", pts[i:i + 2], rad[i:i + 2], "orange" if i % 2 == 0 else "white", seg=10))


def build():
    ground_mesh()
    S.hills("Far", "far", 34, 1130, forest, 46, 150)
    k = Kit("Props")
    markings(k)
    arch_hangar(k.at(-49, 53, 0))
    k2 = k.at(-78.5, 65, 0)
    k2.gable(20, 22, 6.2, 2.8, (0, 0, 0), "sheet_grey", "roof_blue", .7)
    k2.box((13, .25, 5.0), (0, -11.05, 0), "door")
    for i in range(5):
        k2.box((.12, .1, 5.0), (-5.2 + 2.6 * i, -11.2, 0), "dark")
    k2.windows(3, (1.6, 1.0), (10.0, -6, 4.6), 6, out=(1, 0))
    control_tower(k.at(-25, 57, 0))
    b = k.at(-10, 66, 0)                         # office with a veranda
    b.gable(17, 7.5, 3.2, 2.2, (0, 0, 0), "cream_wall", "roof_red", 1.2)
    b.windows(5, (1.3, 1.2), (-6.4, -3.75, 2.4), 3.2)
    b.windows(2, (1.2, 1.2), (8.5, -1.8, 2.4), 3.4, out=(1, 0))
    b.box((1.2, .14, 2.2), (0, -3.8, 0), "wood_dark")
    b.box((17, 2.4, .12), (0, -5.4, 2.9), "roof_red", rot=(8, 0, 0))
    for i in range(6):
        b.tube([(-8 + 3.2 * i, -6.4, 0), (-8 + 3.2 * i, -6.4, 2.8)], .09, "white", 5)
    truck(k.at(-64, 45, 0, 12), "olive", "white")
    truck(k.at(-20, 47.5, 0, 172), "olive")
    jeep(k.at(-31, 43, 0, 200))
    jeep(k.at(-6, 58, 0, 85), "white")
    for i in range(14):
        k.drum(.32, .95, (-67 + (i % 5) * .75, 52.5 + (i // 5) * .75, 0), ("red", "olive", "blue")[i % 3], 10)
    for i, (x, y, s) in enumerate(((-34, 50.5, 1.3), (-32.4, 50.8, 1.1), (-33.4, 51.8, 1.0), (-33.6, 50.8, .9))):
        k.box((s, s, s), (x, y, 1.3 if i == 3 else 0), "wood", rot=(0, 0, 12 * i))
    windsock(k.at(-8, 24, 0, 160))
    windsock(k.at(96, -22, 0, 150))
    f = k.at(-17, 44, 0)                          # flagpole
    f.tube([(0, 0, 0), (0, 0, 9)], .08, "white", 6)
    f.box((2.6, .05, 1.3), (1.35, 0, 7.5), "red")
    # village on the other side of the strip
    kampung_house(k.at(44, -40, 0, 172))
    kampung_house(k.at(61, -46, 0, 150), "wood_dark", "roof_grey")
    kampung_house(k.at(32, -56, 0, 200), "cream_wall", "thatch")
    k.gable(6, 5, 2.4, 1.6, (72, -34, 0), "wood", "thatch", .8)
    # fence along the apron road, lights beside the runway
    for i in range(24):
        x = -110 + 5 * i
        k.box((.12, .12, 1.5), (x, 82, 0), "white")
    for z in (.7, 1.3):
        k.tube([(-110, 82, z), (5, 82, z)], .04, "white", 3)
    for i in range(14):
        for s in (-1, 1):
            k.drum(.22, .4, (-105 + 19 * i, s * 9.8, 0), "yellow", 6, .12)


# Height of each plant at size 1, a little over the real one because a crown also reaches towards the plane.
TALL = {"tree1": 15.0, "tree2": 17.2, "tree3": 12.4, "palm1": 13.2, "palm2": 10.5, "bush": 1.7}


def plants():
    rng = random.Random(4)
    out = []
    tall = ["tree1", "tree2", "tree3", "tree1", "palm1"]

    def free(x, y):
        return all(math.hypot(x - a, y - b) > r for a, b, r in ((-49, 68, 21), (-78, 65, 18), (-25, 57, 7), (-10, 65, 12), (44, -40, 9), (61, -46, 9), (32, -56, 9), (72, -34, 6)))
    # the edge of the jungle all the way round the open ground
    tries = 0
    while len(out) < 118 and tries < 60000:
        tries += 1
        x, y = rng.uniform(-170, 175), rng.uniform(-90, 118)
        d = float(clearing(np.float64(x), np.float64(y)))
        if .5 < d < 9 and all((x - o[1])**2 + (y - o[2])**2 > 46 for o in out):
            out.append((rng.choice(tall), x, y, -.3, rng.uniform(.72, 1.08), rng.uniform(0, 6.28)))
    for x, y, kind, s in ((-31, 64, "palm1", .9), (-34, 74, "palm2", 1), (-20, 73, "palm1", 1), (3, 60, "palm2", .95), (5, 68, "palm1", .85), (-63, 78, "tree3", .8),
                          (-92, 50, "palm1", .9), (-95, 58, "palm2", 1), (50, -33, "palm2", 1), (38, -46, "palm1", 1), (54, -56, "palm1", .9), (26, -45, "palm2", .8), (67, -40, "palm1", .8),
                          (-15, 60, "bush", 1), (-28, 52.5, "bush", .8), (-4, 61.5, "bush", 1), (50, -44, "bush", 1.2), (37, -37, "bush", 1)):
        out.append((kind, x, y, -.1, s, rng.uniform(0, 6.28)))
    hedge = []                                   # undergrowth hides the foot of the forest
    while len(hedge) < 125:
        x, y = rng.uniform(-175, 180), rng.uniform(-95, 125)
        if 2.5 < float(clearing(np.float64(x), np.float64(y))) < 7 and all((x - h[1])**2 + (y - h[2])**2 > 22 for h in hedge):
            hedge.append(("bush", x, y, -.3, rng.uniform(2.0, 3.3), rng.uniform(0, 6.28)))
    out += hedge
    out = [(kind, x, y, z, min(size, (view_limit(x, y) - z) / TALL[kind]), turn) for kind, x, y, z, size, turn in out]
    for _ in range(46):
        x, y = rng.uniform(-140, 150), rng.choice((rng.uniform(-36, -20), rng.uniform(16, 24)))
        if -4 < float(clearing(np.float64(x), np.float64(y))) and free(x, y):
            out.append(("bush", x, y, 0, rng.uniform(.6, 1.3), rng.uniform(0, 6.28)))
    return out
