"""Flight deck of a frigate at sea for the Westland Wasp. The bow points along +X. At the start the camera looks towards -16 degrees."""
import math

import numpy as np

import scene_lib as S
from scene_lib import Kit

SCALE = .07
SUN_FROM = 145
GROUND_HALF, FAR_HALF, FAR_TILE = 23.0, 620.0, 230.0
HAZE_FROM, HAZE_LENGTH = 60.0, 420.0
STERN, FACE, BOW, HALF, WATER = -21.5, 15.0, 92.0, 9.0, -6.2


def paint():
    n = 2048
    x, y = S.canvas(n, GROUND_HALF)
    a, b, fine = S.noise(n, 6, 1), S.noise(n, 26, 2), S.noise(n, 200, 3, 3)
    c = lambda h: np.array(S.lin(h))
    g = c("5E686F") * (.86 + .24 * a[..., None] + .12 * (fine[..., None] - .5))
    seam = np.minimum(1.5 - np.abs(x % 3 - 1.5), 1.5 - np.abs(y % 3 - 1.5))
    g = S.mix(g, c("454D53"), S.smooth(.035, .0, seam) * .55)
    r = np.hypot(x, y)
    soft = lambda d, w: S.smooth(w + .02, w - .02, np.abs(d))
    wear = .80 + .20 * S.smooth(.2, .6, b)
    white, yellow = c("E9E9E3"), c("E5B32C")
    g = S.mix(g, yellow, soft(r - 6.6, .20) * wear)
    bars = np.minimum(np.maximum(np.abs(np.abs(y) - 1.9) - .28, np.abs(x) - 2.3), np.maximum(np.abs(x) - .28, np.abs(y) - 1.9))
    g = S.mix(g, white, S.smooth(.02, -.02, bars) * wear)
    frame = np.maximum(np.abs(y) - (HALF - .62), np.maximum(STERN + .75 - x, x - (FACE - 1.2)))
    g = S.mix(g, white, soft(frame, .10) * wear)
    line = np.maximum(np.abs(y) - .11, 6.9 - np.abs(x + 0)) * 1.0
    g = S.mix(g, white, S.smooth(.02, -.02, np.maximum(line, x)) * wear)
    for s in (-1, 1):       # rails that guide the helicopter into the hangar
        g = S.mix(g, yellow, S.smooth(.02, -.02, np.maximum(np.abs(y - s * 2.6) - .07, 7.4 - x)) * wear)
    dots = np.hypot((x + .75) % 1.5 - .75, (y + .75) % 1.5 - .75)
    g = S.mix(g, c("2C3237"), S.smooth(.10, .07, dots) * .9)
    tyre = np.exp(-((np.abs(y) - 1.15) / .25)**2) * S.smooth(-6, 2, x)
    g = S.mix(g, c("3B4146"), tyre * .35 * S.noise(n, 40, 13, 3))
    g = S.mix(g, c("7D6A58"), S.smooth(.88, .99, b) * .35)
    S.picture("ground", g, GROUND_HALF)
    x, y = S.canvas(1024, FAR_HALF)
    a, b = S.noise(1024, 9, 41), S.noise(1024, 60, 42, 5)
    f = S.mix(np.broadcast_to(c("3F6A31"), (1024, 1024, 3)), c("5F883C"), a)
    S.picture("far", S.mix(f, c("2E562B"), S.smooth(.5, .95, b) * .8), FAR_HALF)


def detail_of(ob, co):
    out = np.zeros((len(co), 3), np.float32)
    out[:, 0] = 1
    return out


def width(x):
    """Half width of the hull at deck level."""
    t = max(0.0, (x - 38) / (BOW - 38))
    return HALF * (1 - t**2.0) + .05


def foam_of(co):
    x, y = co[:, 0], np.abs(co[:, 1])
    w = np.array([width(min(max(v, STERN), BOW)) for v in x]) * .86
    side = np.where((x > STERN - 1) & (x < BOW + 2), np.exp(-((y - w) / 1.5)**2) * .85, 0)
    spread = np.clip((BOW - x) * .13, 0, 60)          # the bow wave runs out behind the ship
    vee = np.where(x < BOW, np.exp(-((y - spread - 1) / (1.5 + spread * .10))**2) * .8 * np.exp(-(BOW - x) / 130), 0)
    wake = np.where(x < STERN + 1, np.exp(-(y / (8.5 + (STERN - x) * .05))**4) * .95 * np.exp(-(STERN - x) / 150), 0)
    out = np.zeros((len(co), 3), np.float32)
    out[:, 0] = np.clip(np.maximum(np.maximum(side, vee), wake), 0, 1)
    return out


def hull(k):
    st = []
    xs = [STERN, STERN + 1, -10, 0, 12, 24, 36, 46, 56, 64, 72, 79, 85, 89, BOW]
    for x in xs:
        w = width(x)
        t = max(0.0, (x - 30) / (BOW - 30))
        z = t**2 * 2.4 if x > FACE else 0
        lean = -5.0 * max(0, (x - 70) / (BOW - 70))
        st.append([(x, -w, z - .05), (x + lean * .5, -w * (.96 - .2 * t), -3), (x + lean, -w * (.88 - .34 * t), WATER - .8),
                   (x + lean, w * (.88 - .34 * t), WATER - .8), (x + lean * .5, w * (.96 - .2 * t), -3), (x, w, z - .05)])
    k.add(S.rings("hull", st, "navy_hull", smooth=30))
    k.add(S.rings("boot", [[(p[0] + (.02 if i else -.03), p[1] * 1.006, z) for p, z in ((r[1], WATER + .75), (r[2], WATER - .5), (r[3], WATER - .5), (r[4], WATER + .75))] for i, r in enumerate(st)], "boot", caps=False, closed=False))
    fore = [r for r in st if r[0][0] >= 12]
    fore[0] = [(FACE, y, 0 if z > -1 else z) for x, y, z in fore[0]]
    k.add(S.face_up(S.rings("foredeck", [[(r[0][0], r[0][1] * .995, r[0][2] + .06), (r[-1][0], r[-1][1] * .995, r[-1][2] + .06)] for r in fore], "navy_deck", caps=False, closed=False)))
    k.box((.12, 2 * HALF - 2.4, .5), (STERN - .05, 0, -1.6), "dark")
    for s in (-1, 1):
        k.box((.14, 1.3, 1.5), (STERN - .06, s * 5.6, -4.4), "dark")
    return st


def nets(k):
    """Safety nets on frames, folded out around the flight deck."""
    n = 12
    L = FACE - STERN - 2
    for s in (-1, 1):
        for i in range(n):
            x = STERN + 1 + L * (i + .5) / n
            w = L / n * .94
            y0, y1 = s * (HALF + .05), s * (HALF + 1.35)
            a, b = x - w / 2, x + w / 2
            k.tube([(a, y0, -.12), (a, y1, .05), (b, y1, .05), (b, y0, -.12)], .045, "white", 4)
            for j in range(1, 4):
                k.tube([(a + w * j / 4, y0, -.12), (a + w * j / 4, y1, .05)], .02, "steel", 3)
            for j in (1, 2):
                q = j / 3
                k.tube([(a, y0 + (y1 - y0) * q, -.12 + .17 * q), (b, y0 + (y1 - y0) * q, -.12 + .17 * q)], .02, "steel", 3)
    for i in range(6):
        y = -HALF + 2 * HALF * (i + .5) / 6
        w = 2 * HALF / 6 * .94
        k.tube([(STERN, y - w / 2, -.12), (STERN - 1.3, y - w / 2, .05), (STERN - 1.3, y + w / 2, .05), (STERN, y + w / 2, -.12)], .045, "white", 4)
        for j in range(1, 4):
            k.tube([(STERN, y - w / 2 + w * j / 4, -.12), (STERN - 1.3, y - w / 2 + w * j / 4, .05)], .02, "steel", 3)


def hangar(k):
    """Everything forward of the flight deck. It folds down when it comes between the camera and the helicopter."""
    x0, x1, h = FACE, FACE + 14, 6.0
    k.box((x1 - x0, 13.0, h), ((x0 + x1) / 2, 0, 0), "navy_house")
    for s in (-1, 1):
        k.box((x1 - x0 - 3, 2.3, 3.2), ((x0 + x1) / 2 + 1.4, s * 7.5, 0), "navy_house")
    # twin roller doors with a warning edge
    for s in (-1, 1):
        c = s * 2.95
        k.box((.16, 5.2, 4.7), (x0 - .05, c, 0), "dark")
        for i in range(12):
            k.box((.12, 4.8, .33), (x0 - .13, c, .06 + .375 * i), "sheet_grey")
        for e in (-1, 1):
            for i in range(6):
                k.box((.10, .22, .39), (x0 - .16, c + e * 2.58, .78 * i), "yellow")
                k.box((.10, .22, .39), (x0 - .16, c + e * 2.58, .39 + .78 * i), "dark")
    # flight control cabin above the doors, with raked windows
    k.box((4.0, 5.6, 1.0), (x0 + 1.2, 0, h - .2), "navy_house")
    k.add(S.rings("cab", [[(x0 - .8, -2.8, h + .8), (x0 - .8, 2.8, h + .8), (x0 + 3.2, 2.8, h + .8), (x0 + 3.2, -2.8, h + .8)],
                          [(x0 - 1.3, -2.9, h + 2.1), (x0 - 1.3, 2.9, h + 2.1), (x0 + 3.2, 2.9, h + 2.1), (x0 + 3.2, -2.9, h + 2.1)]], "glass", smooth=0))
    for i in range(6):
        y = -2.85 + 1.14 * i
        k.tube([(x0 - .82, y * .98, h + .8), (x0 - 1.34, y, h + 2.1)], .06, "navy_house", 4)
    k.box((5.0, 6.3, .25), (x0 + 1.0, 0, h + 2.1), "navy_house")
    k.box((.25, 9.0, .22), (x0 - .35, 0, 5.05), "white")
    for i in range(5):
        k.box((.3, .5, .3), (x0 - .55, -3.6 + 1.8 * i, 5.2), "yellow")
    k.tube([(x0 - .35, 0, h + 2.3), (x0 - .35, 0, h + 3.2)], .06, "white", 5)
    k.drum(.18, .3, (x0 - .35, 0, h + 3.2), "red", 8)
    for s in (-1, 1):                              # doors, ladders, hose boxes, life rafts
        y = s * 6.1
        k.box((.12, .85, 1.95), (x0 - .06, y, .25), "sheet_grey")
        k.drum(.12, .1, (x0 - .16, y, 1.3), "dark", 6)
        k.box((.30, .7, .8), (x0 - .15, s * 5.75 - s * .0, 2.6), "red")
        for e in (-.22, .22):
            k.tube([(x0 - .22, s * 6.32 + e, 2.4), (x0 - .22, s * 6.32 + e, h + .9)], .035, "white", 4)
        for i in range(9):
            k.tube([(x0 - .22, s * 6.32 - .22, 2.6 + .42 * i), (x0 - .22, s * 6.32 + .22, 2.6 + .42 * i)], .025, "white", 3)
        for i in range(3):
            k.add(S.lathe("raft", [(.2, -.75), (.42, -.68), (.42, .68), (.2, .75)], "white", seg=10, axis="X", loc=(x0 + 4.0 + 2.6 * i, s * 7.9, 3.75)))
            k.box((.9, .8, .3), (x0 + 4.0 + 2.6 * i, s * 7.9, 3.2), "dark")
        k.box((1.4, .16, .9), (x0 + 6, s * 8.68, 1.1), "dark")
        k.box((1.4, .16, .9), (x0 + 9, s * 8.68, 1.1), "dark")
        rail = [(x0 + .2, s * 6.35), (x1, s * 6.35)]
        for z in (.55, 1.05):
            k.tube([(a, b, h + z) for a, b in rail], .035, "white", 3)
        for i in range(8):
            k.tube([(x0 + .2 + 1.95 * i, s * 6.35, h), (x0 + .2 + 1.95 * i, s * 6.35, h + 1.05)], .035, "white", 3)
    k.box((3.0, 3.0, 1.1), (x1 - 3, 0, h), "navy_house", bevel=.2)
    # funnel, main mast, bridge, foremast
    k.add(S.tower("base", [(0, x1 - .1, 62, 6.9, 2.5, .3), (3.0, x1 - .1, 60.5, 6.6, 2.5, .3)], "navy_house"))
    k.add(S.tower("mid", [(3.0, 32, 59, 5.2, 2.2, .5), (5.8, 32.4, 57.6, 4.9, 2.2, .5)], "navy_house"))
    k.add(S.tower("funnel", [(5.8, 33.4, 40.4, 2.4, 1.1, 1.1), (11.4, 32.2, 38.2, 1.9, .9, .9)], "navy_house"))
    k.add(S.tower("cap", [(11.4, 32.3, 38.1, 1.85, .9, .9), (12.5, 32.0, 37.6, 1.75, .8, .8)], "boot"))
    for i in range(4):
        k.box((.9, .1, 1.2), (35.0 + 1.1 * i - .4, -2.18, 8.4), "dark")
        k.box((.9, .1, 1.2), (35.0 + 1.1 * i - .4, 2.18, 8.4), "dark")
    k.add(S.tower("bridge", [(5.8, 47, 57.2, 4.8, 2.0, .4), (8.4, 47.4, 55.8, 4.6, 2.0, .4)], "navy_house"))
    k.add(S.tower("bridge_glass", [(7.1, 50, 56.65, 4.74, 2.0, .4), (8.0, 50, 56.15, 4.67, 2.0, .4)], "glass"))
    def mast(x, z0, z1, w):
        legs = [(-w, -w), (w, -w), (w, w), (-w, w)]
        for a, b in legs:
            k.tube([(x + a, b, z0), (x + a * .28, b * .28, z1)], .10, "steel", 4)
        n = 5
        for i in range(n):
            q0, q1 = i / n, (i + 1) / n
            s0, s1 = 1 - .72 * q0, 1 - .72 * q1
            for (a, b), (c, d) in zip(legs, legs[1:] + legs[:1]):
                k.tube([(x + a * s0, b * s0, z0 + (z1 - z0) * q0), (x + c * s1, d * s1, z0 + (z1 - z0) * q1)], .05, "steel", 3)
    mast(44.5, 5.8, 17, 1.5)
    k.box((2.2, 2.2, .2), (44.5, 0, 17), "steel")
    k.box((.6, 4.4, 1.1), (44.5, 0, 17.5), "white")
    k.tube([(44.5, 0, 17), (44.5, 0, 21.5)], .07, "steel", 4)
    k.tube([(44.5, -2.6, 14), (44.5, 2.6, 14)], .07, "steel", 4)
    mast(28.0, h, 12, .9)
    k.box((.4, 2.6, .7), (28, 0, 12.2), "white")
    k.drum(.8, .9, (22, 3.8, h), "white", 12, .7)
    k.drum(.8, .9, (22, -3.8, h), "white", 12, .7)
    k.add(S.tower("gun", [(1.2, 68, 73, 1.8, 1.2, .8), (3.6, 68.6, 72, 1.3, 1.0, .8)], "navy_house"))
    k.tube([(71, 0, 2.7), (77.5, 0, 3.6)], .15, "steel", 6)


def build():
    k = Kit("Ground")
    pts = [(STERN, -HALF), (FACE, -HALF), (FACE, HALF), (STERN, HALF)]
    k.add(S.make("deck", [(x, y, 0) for x, y in pts], [(0, 1, 2, 3)], "ground", smooth=0, normals=False))
    k = Kit("Props")
    st = hull(k)
    nets(k)
    for s in (-1, 1):                              # rails along the forecastle
        pts = [(r[0][0], s * abs(r[0][1]) * .97, r[0][2]) for r in st if r[0][0] >= 24]
        for z in (.5, 1.0):
            k.tube([(x, y, q + z) for x, y, q in pts], .04, "white", 3)
        for x, y, q in pts:
            k.tube([(x, y, q), (x, y, q + 1.0)], .04, "white", 3)
        for i in range(10):
            x = STERN + 2.2 + 3.55 * i
            k.drum(.13, .10, (x, s * (HALF - .28), 0), "yellow", 6, .08)
    t = k.at(10.2, -6.3, 0, 20)                    # deck tractor
    t.box((2.2, 1.2, .55), (0, 0, .25), "yellow", bevel=.08)
    t.box((.7, 1.1, .5), (-.6, 0, .8), "dark", bevel=.05)
    for x in (.7, -.7):
        for y in (.6, -.6):
            t.add(S.lathe("w", [(.27, -.1), (.27, .1)], "rubber", seg=8, axis="Y", loc=(x, y, .27)))
    for x, y in ((12.6, 6.6), (12.6, -7.7)):       # fire bottles
        k.drum(.2, .9, (x, y, 0), "red", 8)
        k.drum(.2, .9, (x + .5, y, 0), "red", 8)
    hangar(Kit("Super"))
    S.warship(Kit("Props", (-215, 150, WATER), 12), 72)
    for i, (x, y, rx, ry, h, t) in enumerate(((-330, -250, 80, 34, 26, 20), (120, -430, 120, 46, 34, -10), (430, -210, 90, 40, 28, 30), (420, 300, 110, 46, 36, -30),
                                              (-120, 470, 140, 46, 32, 5), (-470, 180, 90, 40, 28, 70))):
        S.island("Far", "far", x, y, rx, ry, h, 80 + i, base=WATER - .5, turn=t)
    fine = lambda a, b, s: list(np.arange(a, b, s))
    xs = [-640, -420, -300] + fine(-220, -30, 12) + fine(-30, 104, 5) + [110, 160, 260, 420, 640]
    half = fine(0, 14, 1.4) + fine(14, 38, 3) + [44, 54, 70, 100, 180, 380, 640]
    S.sea(xs, [-v for v in half[:0:-1]] + half, WATER)


def plants():
    return []
