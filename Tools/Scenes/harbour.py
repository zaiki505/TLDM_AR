"""Naval harbour for the patrol vessel. The quay runs along X on the port side. At the start the camera looks towards 134 degrees."""
import math
import random

import numpy as np

import scene_lib as S
from scene_lib import Kit
from airstrip import truck, jeep

SCALE = .0222
LIFT = 4.2                   # the waterline of the patrol vessel, in table centimetres
SUN_FROM = 295
GROUND_HALF, FAR_HALF, FAR_TILE = 235.0, 1950.0, 190.0
HAZE_FROM, HAZE_LENGTH = 220.0, 1700.0
QUAY, TOP, BACK = 60.0, 2.6, 235.0


def paint():
    n = 2048
    x, y = S.canvas(n, GROUND_HALF)
    a, b, fine = S.noise(n, 7, 1), S.noise(n, 30, 2), S.noise(n, 130, 3, 4)
    c = lambda h: np.array(S.lin(h))
    slab = c("AAA79C") * (.80 + .30 * a[..., None] + .16 * (fine[..., None] - .5))
    seam = np.minimum(4 - np.abs((x + 200) % 8 - 4), 4 - np.abs((y - 60) % 8 - 4))
    slab = S.mix(slab, c("6E6C64"), S.smooth(.24, .0, seam) * .55)
    slab = S.mix(slab, c("66645E"), S.smooth(.74, .95, b) * .5)
    road = c("626463") * (.86 + .3 * a[..., None])
    on_road = np.minimum(np.abs(y - 84) - 4.2, np.maximum(np.abs(x - 18) - 4, 84 - y))
    g = S.mix(slab, road, S.smooth(.2, -.2, on_road))
    grass = S.mix(np.broadcast_to(c("5F8A3C"), (n, n, 3)), c("84994E"), a)
    grass = S.mix(grass, c("4B7434"), S.smooth(.5, .9, b))
    green = np.maximum(92 - y, 6.5 - np.abs(x - 18)) + (fine - .5)
    yard = np.maximum(np.abs(x + 95) - 42, np.abs(y - 112) - 21)     # warehouse yard
    yard = np.minimum(yard, np.maximum(np.abs(x - 80) - 44, np.abs(y - 108) - 16))
    g = S.mix(g, grass, S.smooth(.4, -.4, np.maximum(green, -yard)))
    S.picture("ground", g, GROUND_HALF)
    x, y = S.canvas(n, FAR_HALF)
    a, b = S.noise(n, 9, 41), S.noise(n, 60, 42, 5)
    f = S.mix(np.broadcast_to(c("3F6A31"), (n, n, 3)), c("5F883C"), a)
    f = S.mix(f, c("2E562B"), S.smooth(.5, .95, b) * .8)
    S.picture("far", f, FAR_HALF)


def ground_mesh():
    k = Kit("Ground")
    v = lambda x0, x1, y0, y1: k.add(S.make("g", [(x0, y0, TOP), (x1, y0, TOP), (x1, y1, TOP), (x0, y1, TOP)], [(0, 1, 2, 3)], "ground", smooth=0, normals=False))
    v(-GROUND_HALF, GROUND_HALF, QUAY, 92)
    v(-GROUND_HALF, GROUND_HALF, 92, BACK)


def detail_of(ob, co):
    out = np.zeros((len(co), 3), np.float32)
    out[:, 0] = 1
    return out


def foam_of(co):
    out = np.zeros((len(co), 3), np.float32)
    out[:, 0] = np.where((np.abs(co[:, 1] - QUAY) < 1.5) & (np.abs(co[:, 0]) < 240), .55, 0)
    return out


def land(x, y):
    r, a = math.hypot(x, y), math.atan2(y, x)
    if abs(x) < GROUND_HALF - 1 and y < BACK - 1:
        return -4
    e = max(0.0, min(1.0, (r - 235) / 700))
    top = 9 + 2 * math.sin(x * .06) * math.sin(y * .05)
    hill = 40 + 24 * math.sin(3.2 * a + 1.1) + 16 * math.sin(7 * a + .4) + 6 * math.sin(17 * a)
    edge = min(1.0, max(0.0, (y - QUAY - 4 - 9 * math.sin(r * .03)) / 34))
    return -4 + edge * (top + 4 + e * e * (3 - 2 * e) * hill)


def quay(k):
    L = 2 * GROUND_HALF
    k.box((L, .5, TOP + 3), (0, QUAY + .24, -3), "concrete_dark")
    k.box((L, 1.0, .22), (0, QUAY + .5, TOP), "concrete")
    for s in (-1, 1):
        k.box((.5, BACK - QUAY, TOP + 3), (s * GROUND_HALF, (BACK + QUAY) / 2, -3), "concrete_dark")
    for i in range(38):
        x = -226 + 12.2 * i
        if abs(x) > 185 and i % 2:
            continue
        k.box((.9, .5, 2.6), (x, QUAY - .2, -.4), "rubber")
        k.drum(.34, .55, (x + 6, QUAY + 1.6, TOP), "dark", 8, .42)
    k.add(S.make("line", [(-230, QUAY + 2.6, TOP + .04), (230, QUAY + 2.6, TOP + .04), (230, QUAY + 2.95, TOP + .04), (-230, QUAY + 2.95, TOP + .04)], [(0, 1, 2, 3)], "line_yellow", smooth=0, normals=False))
    for i in range(30):
        x = -170 + 12 * i
        k.add(S.make("line", [(x, 83.9, TOP + .04), (x + 5, 83.9, TOP + .04), (x + 5, 84.2, TOP + .04), (x, 84.2, TOP + .04)], [(0, 1, 2, 3)], "line_white", smooth=0, normals=False))


def warehouse(k, w, d, h, wall, roof, doors=3):
    k.gable(w, d, h, d * .17, (0, 0, 0), wall, roof, .8)
    k.box((w + .2, d + .2, 1.0), (0, 0, 0), "concrete_dark")
    for i in range(doors):
        x = -w / 2 + w * (i + .5) / doors
        k.box((6.2, .3, 6.0), (x, -d / 2 - .1, 0), "white")
        k.box((5.6, .4, 5.6), (x, -d / 2 - .12, 0), "door")
    n = int(w / 7)
    k.windows(n, (3.2, .9), (-w / 2 + w / n / 2, -d / 2 - .02, h - .7), w / n)
    k.windows(3, (2.4, .9), (w / 2 + .02, -d / 3, h - .8), d / 3, out=(1, 0))
    for i in range(3):
        k.drum(.7, 1.3, (-w / 3 + w / 3 * i, 0, h + d * .17 - .2), "sheet_grey", 8)


def headquarters(k):
    """Three storeys, ribbon windows, sun shades and a hipped red roof."""
    w, d = 38, 13
    k.box((w, d, 11.4), (0, 0, 0), "white_wall")
    for f in range(3):
        z = 1.2 + 3.7 * f
        k.box((w - 3, .2, 1.8), (0, -d / 2 - .05, z), "glass")
        k.box((.2, d - 3, 1.8), (w / 2 + .05, 0, z), "glass")
        k.box((.2, d - 3, 1.8), (-w / 2 - .05, 0, z), "glass")
        k.box((w + 1.8, 1.3, .25), (0, -d / 2 - .6, z + 2.0), "white")
        for i in range(13):
            k.box((.22, .5, 1.9), (-w / 2 + 1.5 + (w - 3) / 12 * i, -d / 2 - .2, z), "white")
    k.hip(w, d, 11.4, 4.2, (0, 0, 0), "roof_red", 1.4)
    k.box((7, 5, 4.3), (0, -d / 2 - 2.5, 0), "cream_wall")
    k.box((5, .3, 3.0), (0, -d / 2 - 5.05, 0), "glass")
    k.hip(7, 5, 4.3, 2.2, (0, -d / 2 - 2.5, 0), "roof_red", .8)
    k.tube([(9, -d / 2 - 6, 0), (9, -d / 2 - 6, 13)], .12, "white", 6)
    k.box((3.6, .06, 1.8), (10.85, -d / 2 - 6, 11), "red")


def signal_tower(k):
    k.add(S.lathe("shaft", [(2.7, 0), (2.2, 15)], "white_wall", seg=16))
    k.add(S.lathe("band", [(2.50, 6.0), (2.42, 8.2)], "blue", seg=16, caps=False))
    k.add(S.lathe("deck", [(2.2, 14.4), (4.4, 15.4), (4.4, 15.8)], "concrete", seg=16))
    k.add(S.lathe("cab", [(3.1, 15.8), (3.1, 16.6)], "white_wall", seg=12))
    k.add(S.lathe("glass", [(3.0, 16.6), (3.5, 18.9)], "glass", seg=12))
    k.add(S.lathe("roof", [(3.9, 18.9), (3.9, 19.3), (1.0, 20.2)], "white", seg=12))
    for i in range(12):
        a = 2 * math.pi * i / 12
        k.tube([(3.05 * math.cos(a), 3.05 * math.sin(a), 16.5), (3.55 * math.cos(a), 3.55 * math.sin(a), 18.95)], .08, "white", 4)
        k.tube([(4.25 * math.cos(a), 4.25 * math.sin(a), 15.8), (4.25 * math.cos(a), 4.25 * math.sin(a), 16.9)], .05, "white", 3)
    k.add(S.lib.torus("rail", 4.25, .06, (0, 0, 16.9), "white", seg=16, sec=4))
    k.tube([(0, 0, 20), (0, 0, 26)], .1, "steel", 5)
    k.tube([(-1.6, 0, 23), (1.6, 0, 23)], .07, "steel", 4)
    k.box((1.6, .2, .5), (0, 0, 21.4), "white")


def harbour_crane(k):
    """Portal crane with a lattice jib, on rails along the quay."""
    for x in (-4.5, 4.5):
        for y in (-3.6, 3.6):
            k.tube([(x, y, .6), (x * .62, y * .62, 10)], .42, "yellow", 6)
            k.box((2.2, .9, .9), (x, y, 0), "dark")
        k.tube([(x, -3.6, 1.6), (x, 3.6, 1.6)], .25, "yellow", 5)
    k.box((7, 6, .8), (0, 0, 10), "yellow")
    k.drum(1.6, 1.0, (0, 0, 10.8), "dark", 10)
    t = k.at(0, 0, 11.8, -62)
    t.box((6.5, 3.6, 3.2), (-1.4, 0, 0), "yellow")
    t.box((2.0, 1.6, 2.0), (2.8, -1.3, .4), "glass")
    t.box((2.4, 3.8, 1.8), (-5.4, 0, .2), "concrete_dark")
    a, b = (2.0, 1.0), (19.0, 14.5)
    def p(s, off, side):
        x, z = a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s
        w = 1 - .75 * s
        return (x - .62 * off * w * 1.2, side * w, z + .78 * off * w * 1.2)
    for off, side in ((0, -.9), (0, .9), (1, 0)):
        t.tube([p(0, off, side), p(1, off, side)], .15, "yellow", 4)
    for i in range(9):
        q, r = i / 9, (i + 1) / 9
        t.tube([p(q, 0, -.9), p((q + r) / 2, 1, 0), p(r, 0, -.9)], .07, "yellow", 3)
        t.tube([p(q, 0, .9), p((q + r) / 2, 1, 0), p(r, 0, .9)], .07, "yellow", 3)
    t.tube([(-2.6, 0, 3.2), (-1.0, 0, 9.5)], .2, "yellow", 5)
    t.tube([(-1.0, 0, 9.5), b[:1] + (0,) + b[1:]], .05, "dark", 3)
    t.tube([(-1.0, 0, 9.5), (-5.6, 0, 2)], .06, "dark", 3)
    t.tube([(19, 0, 14.4), (19, 0, 2)], .05, "dark", 3)
    t.box((.7, .5, 1.1), (19, 0, 1), "yellow")


def lamp(k):
    k.tube([(0, 0, 0), (0, 0, 9.5), (0, -1.8, 10)], .11, "steel", 5)
    k.box((.5, 1.1, .2), (0, -2.1, 9.9), "white")


def light_beacon(k, p):
    k.drum(4.6, 2.2, (0, 0, -1.2), "concrete_dark", 12, 4.0)
    k.add(S.lathe("b", [(1.5, 1), (1.05, 8.4)], p, seg=12))
    k.add(S.lathe("b2", [(1.42, 3.4), (1.26, 5.4)], "white", seg=12, caps=False))
    k.drum(1.7, .3, (0, 0, 8.4), "white", 12)
    k.drum(.75, 1.3, (0, 0, 8.7), "glass", 10)
    k.drum(1.0, .9, (0, 0, 10), p, 10, .1)


def rocks(k, pts, seed):
    rng = random.Random(seed)
    for (xa, ya), (xb, yb) in zip(pts, pts[1:]):
        n = int(math.hypot(xb - xa, yb - ya) / 2.3)
        for i in range(n):
            t = i / n
            for w, z, r in ((-2.4, -.3, 1.9), (2.4, -.3, 1.9), (0, .9, 1.9)):
                b = S.blob(r * rng.uniform(.8, 1.3), "rock", rng.randrange(9999), .75, 1, .5)
                nx, ny = -(yb - ya) / (n * 2.3), (xb - xa) / (n * 2.3)
                S.move(b, (xa + (xb - xa) * t + nx * w + rng.uniform(-.6, .6), ya + (yb - ya) * t + ny * w + rng.uniform(-.6, .6), z))
                k.add(b)


def fishing_boat(k, p):
    st = []
    for i in range(7):
        t = i / 6
        w = 1.7 * (1 - max(0, t - .5)**2 * 3.6)
        d = 1.0 + max(0, t - .4)**2 * 3
        x = -6 + 12.5 * t
        st.append([(x, -w, d), (x - t * .6, -w * .7, -.4), (x - t * .6, w * .7, -.4), (x, w, d)])
    k.add(S.rings("hull", st, p, smooth=30))
    k.box((3.2, 2.2, 2.1), (-2.4, 0, .9), "white_wall")
    k.box((3.3, 1.8, .7), (-2.4, 0, 1.9), "glass")
    k.box((3.9, 2.7, .16), (-2.4, 0, 3.0), "roof_blue")
    k.tube([(1.2, 0, .8), (1.2, 0, 5.4)], .08, "wood", 4)


def build():
    ground_mesh()
    S.hills("Far", "far", 150, 1930, land, 34, 90, (0, 180))
    for i, (x, y, rx, ry, h, t) in enumerate(((-260, -640, 150, 74, 44, 20), (420, -820, 230, 100, 60, -15), (-900, -420, 260, 120, 66, 40), (980, -330, 210, 100, 52, 10),
                                              (60, -1500, 420, 120, 70, 0), (-880, -1250, 330, 130, 88, 30), (1050, -1180, 330, 140, 80, -30), (-1500, -150, 260, 120, 60, 80), (1560, -120, 260, 120, 60, 95))):
        S.island("Far", "far", x, y, rx, ry, h, 60 + i, turn=t)
    k = Kit("Props")
    quay(k)
    g = k.at(0, 0, TOP)
    warehouse(g.at(-118, 112), 58, 24, 9.5, "sheet_grey", "roof_blue", 4)
    warehouse(g.at(-64, 108), 34, 20, 8, "cream_wall", "roof_red", 2)
    headquarters(g.at(46, 122))
    signal_tower(g.at(-36, 98))
    warehouse(g.at(100, 110), 44, 22, 9, "sheet_green", "roof_grey", 3)
    warehouse(g.at(168, 114), 50, 24, 9.5, "white_wall", "roof_blue", 3)
    warehouse(g.at(-190, 116), 56, 24, 9, "sheet_rust", "roof_grey", 3)
    harbour_crane(g.at(-84, 70))
    harbour_crane(g.at(130, 70, 0, 25))
    colors = ("roof_blue", "roof_red", "sheet_green", "orange", "sheet_grey")
    rng = random.Random(2)
    for x0, y0, nx in ((-60, 76, 4), (24, 73, 2), (-140, 76, 4), (150, 76, 3)):
        for i in range(nx):
            for j in range(1 + (i + nx) % 2):
                g.box((6.1, 2.45, 2.5), (x0 + 6.6 * i, y0, 2.52 * j), rng.choice(colors))
    truck(g.at(-30, 80, 0, 4))
    truck(g.at(64, 88, 0, 183), "blue")
    truck(g.at(-102, 88, 0, 2), "olive", "white")
    jeep(g.at(-44, 72, 0, 70))
    jeep(g.at(5, 86, 0, 180), "white")
    for i in range(9):
        lamp(g.at(-172 + 42 * i, 79))
    for i in range(10):
        g.box((1.2, 1.0, .9), (-20 + (i % 5) * 1.5, 68 + (i // 5) * 1.3, 0), "wood")
    S.warship(k.at(-118, 52.5, 0, 180), 72)
    S.warship(k.at(104, 52.5, 0, 0), 60, 8.6, 3.6)
    fishing_boat(k.at(38, 55.5, 0, 184), "blue")
    fishing_boat(k.at(22, 55.8, 0, 178), "green")
    rocks(k, [(-190, -86), (-120, -120), (-62, -128)], 5)
    rocks(k, [(178, -96), (110, -128), (30, -134)], 6)
    light_beacon(k.at(-54, -128), "red")
    light_beacon(k.at(22, -134), "green")
    fishing_boat(k.at(-96, -86, 0, 30), "red")
    fishing_boat(k.at(110, -84, 0, 150), "blue")
    S.sea([-2000, -900, -400, -240, -160, -80, 0, 80, 160, 240, 400, 900, 2000], [-2000, -900, -400, -200, -100, 0, 40, 58, 59.2, 60.4, 90])


def plants():
    rng = random.Random(8)
    out = []
    for i in range(17):
        x = -150 + 20 * i
        if abs(x + 36) > 7 and abs(x - 18) > 8:
            out.append((rng.choice(("palm1", "palm2")), x + rng.uniform(-3, 3), 94 + rng.uniform(-.6, 1), TOP, rng.uniform(.85, 1.1), rng.uniform(0, 6.28)))
    for _ in range(56):
        x, y = rng.uniform(-225, 225), rng.uniform(134, 200)
        out.append((rng.choice(("tree1", "tree2", "tree3")), x, y, TOP - .3, rng.uniform(.75, 1.1), rng.uniform(0, 6.28)))
    for x, y in ((24, 104), (30, 112), (68, 106), (74, 128), (-40, 118), (-24, 112), (-12, 104), (0, 108), (10, 118), (-10, 122)):
        out.append((rng.choice(("tree3", "tree1", "palm1")), x, y, TOP - .2, rng.uniform(.65, .9), rng.uniform(0, 6.28)))
    for i in range(16):
        out.append(("bush", 27 + 2.6 * i, 111.5 + (i % 2) * .4, TOP, .8, i))
    return out
