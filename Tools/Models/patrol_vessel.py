"""Patrol craft 3143, as displayed outside the Royal Malaysian Navy Museum in Melaka (Vosper 103 ft type, 31.4 m).
Z = 0 is the waterline. Pivots: radar aerial and forward gun."""
import math
import bpy
import numpy as np
from mathutils import Vector
from vehicle_lib import *

SEAM = 0.034  # half width of the panel seams, about one texture pixel
PIVOTS = {"Radar": (-1.35, 0, 6.75), "Gun": (8.6, 0, 2.62)}
STERN, WL = -15.4, 0.0


def stem_x(z):
    return float(pchip([-1.7, -1.35, -1.0, -0.5, 0, 1, 2, 3.1], [8.6, 10.6, 12.0, 13.0, 13.55, 14.4, 15.15, 16.0], z))


def deck_z(s):
    return 1.72 + 0.06 * s + 1.15 * max(0, (s - .35) / .65)**2.0


def half_deck(s):
    aft = 2.55 + .42 * math.sin(min(s / .5, 1) * math.pi / 2)
    return aft if s < .5 else 2.97 * max(0, 1 - ((s - .5) / .5)**2.7)**.85


def half_wl(s):
    aft = 2.35 + .28 * math.sin(min(s / .4, 1) * math.pi / 2)
    return aft if s < .4 else 2.63 * max(0, 1 - ((s - .4) / .6)**1.9)**1.05


def keel_z(s):
    return float(pchip([0, .25, .55, .8, 1], [-.62, -1.05, -1.55, -1.62, -1.35], s))


def hull_point(s, t):
    """t: 0 keel, 0.5 waterline, 1 deck edge."""
    zk, zd, bw, bd = keel_z(s), deck_z(s), half_wl(s), half_deck(s)
    if t <= .5:
        a = t / .5 * math.pi / 2
        n = 1.0 + .25 * (1 - s)
        y, z = bw * math.sin(a)**(1 / n), zk * math.cos(a)**(1 + .6 * s)
    else:
        k = (t - .5) / .5
        flare = 1 + 1.3 * max(0, (s - .45) / .55)
        y, z = bw + (bd - bw) * k**flare, zd * k
    x = STERN + s * (stem_x(z) - STERN)
    return x, y, z


def deck_at(x):
    s = min(1, max(0, (x - STERN) / (15.7 - STERN)))
    for _ in range(8):
        s = min(1, max(0, (x - STERN) / (stem_x(deck_z(s)) - STERN)))
    return s, deck_z(s), half_deck(s)


def deck_height(x, y=0.0):
    s, z, b = deck_at(x)
    return z + .07 * (1 - (y / max(b, .3))**2)


def gun(cx, cy, cz, part):
    """Bofors 40 mm L/70 on its turntable, pointing to +X."""
    L = lambda dx, dy, dz: (cx + dx, cy + dy, cz + dz)
    lathe("ring", [(.95, 0), (.95, .07), (.86, .13), (.55, .15), (.5, .42), (.42, .5)], "second", part, 32, loc=L(0, 0, 0))
    lathe("bolts", [(1.02, -.02), (1.02, .03)], "dark", part, 32, loc=L(0, 0, 0))
    for y in (-.42, .42):  # trunnion cheeks
        rings("cheek", [[L(x, y + o, z) for x, z in ((-.5, .3), (.35, .3), (.3, .75), (.1, 1.18), (-.15, 1.18), (-.45, .8))]
                        for o in (-.045, .045)], "second", part)
        lathe("trun", [(.13, -.07), (.13, .07)], "dark", part, 14, "Y", L(-.02, y, 1.02))
    z = 1.04
    box("receiver", (1.15, .34, .36), L(-.28, 0, z), "dark", part, .04)
    box("breech", (.5, .26, .24), L(-1.0, 0, z - .02), "steel", part, .04)
    box("autoloader", (.42, .3, .5), L(-.42, 0, z + .4), "dark", part, .04)
    for i in range(4):
        lathe("round", [(.035, 0), (.035, .3), (.02, .38), (.004, .46)], "brass", part, 8, loc=L(-.55 + i * .085, 0, z + .5))
    lathe("jacket", [(.11, 0), (.11, .5), (.085, .56), (.085, .95), (.06, 1.0)], "dark", part, 16, "X", L(.28, 0, z))
    for i in range(9):  # recoil spring
        torus("spring", .1, .014, L(.4 + i * .055, 0, z), "steel", part, "X", 14, 5)
    lathe("barrel", [(.055, 0), (.045, 1.2), (.04, 1.95), (.075, 1.98), (.095, 2.28), (.05, 2.285), (.045, 2.1)], "dark", part, 14, "X", L(1.2, 0, z))
    tube("cyl", [L(.2, 0, z - .2), L(1.0, 0, z - .2)], .055, "steel", part, 10)
    for y in (-1, 1):  # open gun shield
        rings("shield", [[L(x + o, y * w, zz) for x, w, zz in ((.62, .16, .42), (.62, .92, .42), (.48, .98, 1.05), (.3, .8, 1.62), (.3, .16, 1.62))]
                         for o in (0, .035)], "second", part, smooth=0)
        box("seat", (.32, .3, .06), L(-.55, y * .72, .62), "black", part, .02)
        box("seatback", (.05, .3, .32), L(-.73, y * .72, .8), "black", part, .02)
        tube("seatarm", [L(-.4, y * .45, .4), L(-.55, y * .72, .58)], .035, "dark", part, 6)
        torus("handwheel", .13, .015, L(-.12, y * .72, .95), "steel", part, "X", 16, 5)
        tube("handshaft", [L(-.12, y * .72, .95), L(.02, y * .45, .95)], .02, "steel", part, 6)
        box("sight", (.06, .16, .12), L(.0, y * .6, 1.42), "black", part, .015)


def build():
    # Hull
    S = np.concatenate([np.linspace(0, .6, 26), np.linspace(.62, .94, 20), np.linspace(.95, 1, 9)])
    T = np.concatenate([np.linspace(0, .5, 12), np.linspace(.5, 1, 13)[1:]])
    rs = []
    for s in S:
        half = [hull_point(s, t) for t in T]
        rs.append([(x, -y, z) for x, y, z in half[::-1]] + [(x, y, z) for x, y, z in half[1:]])
    hull = rings("Hull", rs, "hull", closed=False, caps=False, smooth=50)
    n = len(rs[0])
    make("Transom", rs[0], [tuple(range(n))], "hull")
    for name in ("Hull", "Transom"):
        ob = bpy.data.objects[name]
        cut_paint(ob, .30, "boottop")
        cut_paint(ob, 0.0, "antifoul")
    tree = tree_of(hull)

    # Deck with camber, toe rail and rubbing strake
    rows = []
    for s in S[:-1]:
        x, y, z = hull_point(s, 1)
        rows.append([(x, y * k, z - .02 + .07 * (1 - k * k)) for k in np.linspace(-1, 1, 13)])
    deck = rings("Deck", rows, "deck", closed=False, caps=False)
    if sum(p.normal.z * p.area for p in deck.data.polygons) < 0:
        deck.data.flip_normals()
    for sg in (1, -1):
        edge = [hull_point(s, 1) for s in S]
        tube("Toerail", [(x, sg * max(0, y - .03), z + .03) for x, y, z in edge], .055, "hull", seg=6)
        rub = [hull_point(s, .86) for s in S if s < .97]
        tube("Strake", [(x, sg * (y + .01), z) for x, y, z in rub], .05, "hull", seg=6)

    # Deckhouse, bridge and after house, following the rounded lines in the museum photo
    D = 1.66
    house = tower("House", [(D, -9.6, 6.1, 2.02, .9, .5), (2.9, -9.3, 5.75, 1.98, .9, .5), (3.55, -9.0, 5.45, 1.86, .9, .5),
                            (3.7, -8.85, 5.3, 1.72, .85, .5)], "house")
    bridge = tower("Bridge", [(3.6, -.9, 4.55, 1.78, .95, .35), (4.25, -.85, 4.4, 1.72, .95, .35), (5.1, -.7, 3.75, 1.5, .85, .35),
                              (5.22, -.65, 3.55, 1.35, .8, .35), (5.27, -.5, 3.3, 1.1, .7, .3)], "house")
    tower("BridgeBrow", [(5.08, -.8, 3.98, 1.6, .9, .4), (5.14, -.8, 3.98, 1.6, .9, .4)], "house")
    aft = tower("AfterHouse", [(3.6, -8.4, -3.3, 1.6, .5, .8), (4.5, -7.9, -3.4, 1.45, .5, .8), (4.68, -7.6, -3.5, 1.25, .5, .7)], "house")
    tower("Fairing", [(3.6, -3.6, -.7, 1.2, .3, .3), (4.4, -3.6, -.7, 1.05, .3, .3)], "house")
    tower("BridgeFoot", [(D, 5.2, 7.0, 1.25, .5, .2), (2.55, 5.2, 6.7, 1.15, .5, .2), (2.62, 5.2, 6.6, 1.05, .45, .2)], "house")

    def side(sg, frame, f):
        u, v = frame
        o = lambda x, z: (x, sg * 5, z)
        # bridge side windows, doors, portholes
        for x0, x1, x2, x3 in ((2.55, 3.35, 3.05, 2.55), (1.55, 2.4, 2.4, 1.55), (.55, 1.4, 1.4, .55), (-.4, .4, .4, -.4)):
            window("BrW", bridge, rounded([(f * x0, -.36), (f * x1, -.36), (f * x2, .32), (f * x3, .32)], .08), o(0, 4.62), u, v)
        for x in (-4.4, -5.7, -7.0):
            window("AftW", aft, rect(-.42, -.24, .42, .24, .12), o(x, 4.1), u, v)
        for x in (4.3, .1, -1.6, -3.3, -7.0, -8.2):
            window("Port", house, circle(0, 0, .17, 16), o(x, 2.95), u, v, .05)
        for x in (2.6, -5.2):
            patch("DoorFrame", house, rect(-.44, -.86, .44, .86, .2), o(x, 2.62), u, v, "house", .03, rim=.05)
            patch("Door", house, rect(-.37, -.79, .37, .79, .16), o(x, 2.62), u, v, "second", .045, rim=.02)
            window("DoorPort", house, circle(0, .4, .13, 16), o(x, 2.62), u, v, .03, lift=.05)
            for k in (-.5, 0, .5):
                patch("Dog", house, rect(-.34 * f - .05, k - .02, -.34 * f + .05, k + .02, .01), o(x, 2.62), u, v, "dark", .06, rim=.03)
        for x in (1.0, -2.45, -6.2):  # vents
            patch("Vent", house, rect(-.28, -.2, .28, .2, .03), o(x, 3.02), u, v, "dark", .02, rim=.03)
            for k in range(5):
                patch("Slat", house, rect(-.25, -.15 + k * .07, .25, -.12 + k * .07, .005), o(x, 3.02), u, v, "house", .035)
        # hull number with its drop shadow, draught marks and exhausts
        num = flat_text("3143", 1.0, .018)
        patch("NumShadow", tree, num, (10.75 - .06 * 1, sg * 5, 1.52), u, v, "black", .014, .15)
        patch("Num", tree, num, (10.75 - .06 * 1 + (.05 if sg > 0 else -.05), sg * 5, 1.58), u, v, "white", .026, .15)
        for k in range(4):
            patch("Draught", tree, flat_text(str(6 - k), .2, .004), (13.1 - k * .12, sg * 5, .75 - k * .28 + .1), u, v, "white", .015, .1)
        for x in (-11.4, -12.6):
            patch("ExhFlange", tree, circle(0, 0, .25, 20), o(x, .72), u, v, "dark", .03, rim=.05)
            patch("Exhaust", tree, circle(0, 0, .17, 20), o(x, .72), u, v, "black", .045)
        for x in (9.6, 6.4, 2.0, -2.0, -6.0):
            patch("Scuttle", tree, circle(0, 0, .15, 16), o(x, 1.0), u, v, "glassframe", .02, rim=.03)
            patch("ScuttleG", tree, circle(0, 0, .1, 16), o(x, 1.0), u, v, "glass", .03)
    on_sides(side)

    # Bridge front windows
    for y in (-1.05, -.35, .35, 1.05):
        window("BrF", bridge, rounded([(y - .29, -.36), (y + .29, -.36), (y * .92 + .25, .3), (y * .92 - .25, .3)], .07),
               (8, 0, 4.62), (0, 1, 0), (0, 0, 1), .03)
        tube("Wiper", [(4.42 - abs(y) * .12, y + .1, 4.36), (4.2 - abs(y) * .12, y - .05, 4.72)], .012, "black", seg=5)
    for y in (-.62, .62):  # large windows facing aft
        window("AftB", aft, rect(-.45, -.28, .45, .28, .1), (-12, y, 4.12), (0, -1, 0), (0, 0, 1))

    # Handrails on the houses
    for sg in (1, -1):
        for a, b, y, z in ((-8.6, 5.0, 1.98, 3.32), (-7.4, -3.7, 1.52, 4.42)):
            tube("Grab", [(a, sg * y, z), (b, sg * y, z)], .018, "second", seg=6)
            for x in np.arange(a + .3, b, 1.1):
                tube("GrabLeg", [(x, sg * (y - .12), z), (x, sg * y, z)], .013, "second", seg=5)

    # Bridge-top rail, searchlight, horn, compass
    ring = [(3.0, .95), (3.0, -.95), (2.2, -1.25), (-.5, -1.25), (-.5, 1.25), (2.2, 1.25)]
    for h in (.45, .85):
        tube("TopRail", [(x, y, 5.2 + h) for x, y in ring + ring[:1]], .018, "offwhite", seg=6)
    for x, y in ring + [(.85, 1.25), (.85, -1.25)]:
        tube("TopPost", [(x, y, 5.15), (x, y, 6.05)], .02, "offwhite", seg=6)
    for y in (.75, -.75):
        tube("LightLeg", [(2.55, y, 5.2), (2.55, y, 5.6)], .035, "dark")
        lathe("Light", [(.1, -.16), (.2, -.12), (.23, .1), (.23, .16)], "offwhite", seg=20, axis="X", loc=(2.55, y, 5.78))
        lathe("LightGlass", [(.2, .161), (.17, .185), (.05, .2)], "glass", seg=20, axis="X", loc=(2.55, y, 5.78))
    lathe("Binnacle", [(.2, 0), (.16, .1), (.13, .7), (.2, .8), (.2, .95), (.1, 1.05)], "second", loc=(1.2, 0, 5.2), seg=18)
    for y in (.16, -.16):
        lathe("Horn", [(.03, 0), (.035, .3), (.1, .45)], "brass", seg=14, axis="X", loc=(3.05, y, 5.42))

    # Mast: tripod, radar platform, yards, aerials and lamps
    top = Vector((-1.95, 0, 10.4))
    tube("MastPole", [(-1.95, 0, 4.3), (-1.95, 0, 7.4), top], [.13, .1, .05], "second", seg=12)
    for y in (-.85, .85):
        tube("MastLeg", [(-3.1, y, 4.35), (-2.0, 0, 7.5)], [.07, .05], "second", seg=8)
    for k in (.3, .6):
        a, b = Vector((-3.1, -.85, 4.35)).lerp(Vector((-2, 0, 7.5)), k), Vector((-3.1, .85, 4.35)).lerp(Vector((-2, 0, 7.5)), k)
        tube("MastTie", [a, b], .03, "second", seg=6)
        tube("MastTie", [a, (-1.95, 0, a.z)], .03, "second", seg=6)
        tube("MastTie", [b, (-1.95, 0, a.z)], .03, "second", seg=6)
    lathe("RadarTable", [(.1, -.25), (.42, -.06), (.42, 0)], "second", loc=(-1.35, 0, 6.42), seg=20)
    tube("RadarArm", [(-1.95, 0, 6.1), (-1.35, 0, 6.2)], .07, "second")
    lathe("RadarBase", [(.24, 0), (.24, .16), (.17, .3)], "offwhite", loc=(-1.35, 0, 6.42), seg=20)
    for z, w in ((8.1, 1.5), (9.2, .9)):
        tube("Yard", [(-1.95, -w, z + .08), (-1.95, 0, z), (-1.95, w, z + .08)], .035, "second")
        for y in (-w, -w * .5, w * .5, w):
            lathe("Lamp", [(.05, 0), (.06, .02), (.06, .14), (.04, .18)], "white" if abs(y) < w else ("redlamp" if y > 0 else "greenlamp"),
                  loc=(-1.95, y, z + .08), seg=10)
            tube("Halyard", [(-1.95, y, z), (-3.0 + .2 * abs(y), y * .55, 4.5)], .008, "rope", seg=4)
    lathe("MastTop", [(.03, 0), (.1, .03), (.1, .2), (.02, .28)], "offwhite", loc=top, seg=12)
    for y in (1.35, -1.35):  # whip aerials
        lathe("WhipBase", [(.08, 0), (.08, .2), (.03, .35)], "black", loc=(-3.8, y * .82, 4.6), seg=10)
        tube("Whip", [(-3.8, y * .82, 4.9), (-4.0, y * .9, 7.4), (-4.3, y * .98, 9.4)], [.022, .015, .008], "black", seg=5)
    lathe("Dome", [(.28, 0), (.32, .12), (.32, .3), (.27, .5), (.14, .62), (.01, .66)], "offwhite", loc=(-5.6, 0, 4.66), seg=24)
    # radar aerial (moving)
    R = PIVOTS["Radar"]
    lathe("RadarHead", [(.12, -.05), (.14, .02), (.1, .12)], "offwhite", "Radar", 16, loc=R)
    box("RadarBar", (.16, 2.1, .2), (R[0], 0, R[2] + .2), "offwhite", "Radar", .05)
    box("RadarFace", (.02, 1.96, .12), (R[0] + .085, 0, R[2] + .2), "dark", "Radar")

    # Guns
    G = PIVOTS["Gun"]
    lathe("GunBand", [(1.35, -.1), (1.3, .12), (1.1, .16)], "house", loc=(G[0], 0, deck_height(G[0]) - .02), seg=36)
    lathe("GunDrum", [(1.05, -.3), (1.0, .0)], "second", loc=(G[0], 0, G[2]), seg=32)
    gun(*G, "Gun")
    az = deck_height(-11.6) + .12
    lathe("AftBand", [(1.35, -.2), (1.3, .02), (1.1, .06)], "house", loc=(-11.6, 0, az - .02), seg=36)
    k = len(bpy.data.objects)
    before = set(bpy.data.objects)
    gun(0, 0, 0, "Body")
    for ob in set(bpy.data.objects) - before:
        move(ob, (-11.6, 0, az), (0, 0, 180))
    for sg in (1, -1):  # ready-use lockers
        box("Locker", (.9, .5, .6), (6.3, sg * 1.95, deck_height(6.3, 1.9) + .28), "house", bevel=.04)
        box("Locker", (1.1, .5, .6), (-10.2 + .0, sg * 1.95, deck_height(-10.2, 1.9) + .28), "house", bevel=.04)

    # Guard rails
    for sg in (1, -1):
        pts = []
        for x in list(np.arange(-15.1, 12.6, 1.35)) + [13.4, 14.6]:
            s, z, b = deck_at(x)
            pts.append(Vector((x, sg * max(.05, b - .13), z)))
        for p in pts:
            tube("Stanchion", [p, p + Vector((0, 0, .95))], .022, "offwhite", seg=6)
        for h in (.35, .65, .95):
            tube("Wire", [p + Vector((0, 0, h)) for p in pts], .012 if h < .9 else .017, "offwhite", seg=5)
    for h in (.35, .65, .95):
        s, z, b = deck_at(-15.1)
        tube("SternWire", [(-15.1, -b + .13, z + h), (-15.1, b - .13, z + h)], .014, "offwhite", seg=5)
        s, z, b = deck_at(14.6)
        tube("BowWire", [(14.6, -max(.05, b - .13), z + h), (15.3, 0, z + h + .05), (14.6, max(.05, b - .13), z + h)], .014, "offwhite", seg=5)
    tube("Jackstaff", [(15.3, 0, 2.85), (15.4, 0, 4.7)], [.03, .018], "offwhite", seg=6)

    # Foredeck: windlass, bollards, hatches, anchors
    z = deck_height(12.2)
    lathe("Capstan", [(.24, 0), (.24, .08), (.15, .14), (.13, .34), (.2, .42), (.18, .5)], "dark", loc=(12.2, 0, z), seg=20)
    box("Windlass", (.5, .7, .28), (11.5, 0, z + .1), "second", bevel=.05)
    for y in (.3, -.3):
        tube("Chain", [(12.0, y * .6, z + .1), (13.2, y * .8, deck_height(13.2) + .05), (14.0, y * 1.1, deck_height(14) + .04)], .035, "dark", seg=6)
    for x, y in ((13.0, .75), (10.2, 1.75), (1.0, 2.62), (-9.0, 2.5), (-14.4, 2.0)):
        for sg in (1, -1):
            zz = deck_height(x, y)
            box("BollardBase", (.62, .2, .04), (x, sg * y, zz + .02), "dark", bevel=.01)
            for dx in (-.18, .18):
                lathe("Bollard", [(.06, 0), (.06, .2), (.085, .23), (.085, .27), (.05, .29)], "dark", loc=(x + dx, sg * y, zz + .02), seg=12)
    for x, y, a in ((10.6, 0, .7), (-13.9, 0, .8)):
        zz = deck_height(x)
        box("Hatch", (a, a, .26), (x, y, zz + .1), "house", bevel=.05)
        box("HatchLid", (a + .08, a + .08, .06), (x, y, zz + .25), "second", bevel=.02)
        torus("HatchWheel", .13, .015, (x, y, zz + .34), "steel", seg=16, sec=5)
    for x, y in ((7.2, 1.2), (7.2, -1.2), (-9.9, .7), (-9.9, -.7), (-13.0, 1.5), (-13.0, -1.5)):
        lathe("Mushroom", [(.09, 0), (.09, .3), (.2, .32), (.2, .38), (.08, .47)], "house", loc=(x, y, deck_height(x, y)), seg=16)
    for sg in (1, -1):  # stowed anchors
        p = tree.ray_cast(Vector((13.3, sg * 5, 1.55)), Vector((0, -sg, 0)))[0]
        lathe("Hawse", [(.2, -.04), (.2, .05), (.12, .06)], "dark", axis="Y", loc=p, seg=18)
        tube("Shank", [p + Vector((0, sg * .06, 0)), p + Vector((-.15, sg * .12, -.62))], .05, "dark", seg=8)
        for dx in (-.32, .18):
            tube("Fluke", [p + Vector((-.15, sg * .12, -.62)), p + Vector((-.12 + dx, sg * .14, -.42)), p + Vector((-.05 + dx * 1.1, sg * .13, -.12))],
                 [.07, .06, .015], "dark", seg=6)

    # Life rafts, lifebuoys, inflatable boat with its davit
    for sg in (1, -1):
        for x in (-1.2, -2.7):
            zz = 3.95
            lathe("Raft", [(.05, -.6), (.27, -.56), (.3, -.4), (.3, -.04), (.32, -.03), (.32, .03), (.3, .04), (.3, .4), (.27, .56), (.05, .6)],
                  "white", axis="X", loc=(x, sg * 1.52, zz + .1), seg=22)
            for dx in (-.3, .3):
                box("Cradle", (.08, .6, .22), (x + dx, sg * 1.5, zz - .22), "dark")
                torus("Strap", .312, .012, (x + dx * .7, sg * 1.52, zz + .1), "black", axis="X", seg=22, sec=5)
        for x, zz in ((3.6, 2.7), (-6.4, 2.45)):
            y = tree_of(house).ray_cast(Vector((x, sg * 5, zz)), Vector((0, -sg, 0)))[0].y
            torus("Buoy", .27, .06, (x, y + sg * .07, zz), "orange", axis="Y", seg=28)
            for a in range(4):
                an = math.radians(45 + 90 * a)
                box("BuoyBand", (.15, .13, .13), (x + .27 * math.cos(an), y + sg * .07, zz + .27 * math.sin(an)), "white", bevel=.03, rot=(0, -45 - 90 * a, 0))
    bz = deck_height(-13.9) + .55
    # Propellers, shafts and rudders
    for y in (0, 1.35, -1.35):
        tube("Shaft", [(-8.5, y, -1.0), (-13.4, y, -1.35)], .06, "steel", seg=10)
        tube("PBracket", [(-12.7, y, -1.3), (-12.8, y + .25, -.6)], .05, "antifoul", seg=8, flat=((1, 0, 0), .4))
        tube("PBracket", [(-12.7, y, -1.3), (-12.8, y - .25, -.6)], .05, "antifoul", seg=8, flat=((1, 0, 0), .4))
        lathe("PropHub", [(.02, -.24), (.1, -.12), (.12, .08), (.08, .14)], "brass", axis="X", loc=(-13.5, y, -1.36), seg=14)
        for i in range(3):
            pts = [(0, .08), (-.17, .2), (-.23, .38), (-.12, .52), (.06, .54), (.19, .4), (.15, .2)]
            blade = rings("PropBlade", [[(.06 * q + o, q, r) for q, r in pts] for o in (-.012, .012)], "brass")
            move(blade, (-13.5, y, -1.36), (120 * i, 0, 0))
    for y in (.85, -.85):
        wing("Rudder", [(-1.7, -14.05, .5, y), (-1.0, -14.0, .62, y), (-.45, -13.98, .66, y)], "antifoul", vertical=True, thick=.14)

    # Ensign staff and the Malaysian flag
    sx = -14.95
    tube("Ensign", [(sx, 0, 1.75), (sx - .55, 0, 4.4)], [.035, .02], "offwhite", seg=8)
    flag(Vector((sx - .5, 0, 4.25)), 1.7, .95)


def flag(corner, w, h, part="Body"):
    """Jalur Gemilang hanging from the staff, streaming aft with a gentle wave."""
    def at(u, v, side):
        x = corner.x - u * w + .2 * (v - 1) * 0
        y = corner.y + .09 * math.sin(u * 7) * u + side * .004
        return (x, y, corner.z - (1 - v) * h - .12 * u * u)
    cols = 14
    for side in (1, -1):
        def poly(pts2, faces, paint, lift):
            vs = [Vector(at(u, v, side)) + Vector((0, side * lift, 0)) for u, v in pts2]
            ob = make("Flag", vs, faces, paint, part, 60, False)
            if sum(p.normal.y * p.area for p in ob.data.polygons) * side < 0:
                ob.data.flip_normals()
        for i in range(14):
            v0, v1 = 1 - (i + 1) / 14, 1 - i / 14
            u0 = .5 if i < 8 else 0
            us = np.linspace(u0, 1, cols if u0 == 0 else cols // 2 + 1)
            poly([(u, v) for u in us for v in (v0, v1)], [(2 * j, 2 * j + 1, 2 * j + 3, 2 * j + 2) for j in range(len(us) - 1)],
                 "red" if i % 2 == 0 else "white", 0)
        us = np.linspace(0, .5, 8)
        poly([(u, v) for u in us for v in (1 - 8 / 14, 1)], [(2 * j, 2 * j + 1, 2 * j + 3, 2 * j + 2) for j in range(len(us) - 1)], "blue", 0)
        cu, cv, a = .2, 1 - 4 / 14, h / w
        R, r, off, N = .24, .205, .06, 18
        outer = [(cu + R * a * math.cos(t), cv + R * math.sin(t)) for t in np.linspace(.62, 2 * math.pi - .62, N)]
        inner = [(cu + off * a + r * a * math.cos(t), cv + r * math.sin(t)) for t in np.linspace(.78, 2 * math.pi - .78, N)]
        poly(outer + inner, [(j, j + 1, N + j + 1, N + j) for j in range(N - 1)], "yellow", .006)
        st = star(0, 0, .17, .085)
        poly([(cu + .09 * a, cv)] + [(cu + .09 * a + p[0] * a, cv + p[1]) for p in st], [(0, 1 + j, 1 + (j + 1) % 28) for j in range(28)], "yellow", .008)


if __name__ == "__main__":
    import sys
    reset()
    build()
    t = triangles()
    print("triangles", sum(t.values()), sorted(t.items(), key=lambda a: -a[1])[:12])
    out = sys.argv[-1]
    preview(out + "/ship_a.png", (30, 26, 14), (0, 0, 2.2), 50)
    preview(out + "/ship_b.png", (-24, 24, 13), (-2, 0, 2.5), 42)
    preview(out + "/ship_c.png", (17, 14, 9), (4, 0, 3.6), 55)
