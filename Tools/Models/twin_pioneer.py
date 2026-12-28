"""Scottish Aviation Twin Pioneer FM1064 "Lang Rajawali", as displayed in Melaka. Length 13.79 m, span 23.32 m.
Z = 0 is the ground. The body is modelled level; the app tips it 4 degrees nose up on its tail wheel.
Pivots: both propellers and the flap hinge."""
import math
import bpy
import numpy as np
from mathutils import Vector
from vehicle_lib import *

ENG_Y, ENG_Z, WING_Z = 2.72, 2.42, 2.72
LE, CHORD = 2.05, 2.95
FLAP_X = LE - CHORD * .80
SEAM = 0.024  # half width of the panel seams, about one texture pixel
PIVOTS = {"PropL": (3.62, ENG_Y, ENG_Z), "PropR": (3.62, -ENG_Y, ENG_Z), "Flaps": (FLAP_X, 0, WING_Z - .03)}


def build():
    body = fuselage("Body", [
        # x, half width, bottom, top, exponent, widest point
        (6.25, .04, 1.38, 1.46, 2.0, .5), (6.18, .24, 1.18, 1.66, 2.0, .5), (5.9, .45, 1.00, 1.86, 2.1, .5), (5.4, .62, .86, 2.03, 2.2, .48),
        (4.95, .70, .80, 2.16, 2.4, .46), (4.75, .73, .78, 2.27, 2.5, .45), (4.35, .76, .76, 2.60, 2.8, .43), (4.0, .78, .75, 2.70, 3.1, .43),
        (3.0, .80, .74, 2.74, 3.6, .44), (.5, .80, .74, 2.74, 3.8, .44), (-1.2, .80, .78, 2.72, 3.6, .45), (-2.8, .72, .95, 2.68, 3.2, .48),
        (-4.6, .54, 1.28, 2.60, 2.9, .52), (-6.2, .32, 1.66, 2.50, 2.6, .55), (-7.2, .14, 1.95, 2.40, 2.3, .55), (-7.45, .04, 2.08, 2.28, 2.0, .5)],
        "primary", cuts=84, seg=60, power=[(6.25, -.7)])
    tree = tree_of(body)

    # Wing with leading edge slats, rounded tips, control surface breaks
    tip = 11.66
    st = [(0, LE, CHORD, WING_Z)] + [(y, LE, CHORD, WING_Z) for y in (.9, 3, 7.4)]
    st += [(10.4, LE - .22, CHORD * .84, WING_Z + .03), (11.0, LE - .34, CHORD * .76, WING_Z + .035), (11.4, LE - .55, CHORD * .60, WING_Z + .04),
           (11.6, LE - .85, CHORD * .38, WING_Z + .04), (tip, LE - 1.15, CHORD * .15, WING_Z + .04)]
    full = [(-y, a, c, h) for y, a, c, h in st[:0:-1]] + st
    # outer panels are complete; between the flap ends the wing stops at the hinge
    wing("WingMid", [s for s in full if abs(s[0]) <= 7.41], "primary_wing", thick=.15, n=20, cut=(0, .80))
    for sg in (1, -1):
        wing("WingTip", [(sg * y, a, c, h) for y, a, c, h in st if y >= 7.39], "primary_wing", thick=.15, n=20)
        for a, b in ((1.0, 3.55), (3.6, 6.6), (6.65, 10.2)):  # slats
            sl = [(sg * y, LE + .07 - (0 if y < 7.4 else .22 * (y - 7.4) / 3), CHORD * (1 if y < 7.4 else 1 - .16 * (y - 7.4) / 3), WING_Z + .035 + (0 if y < 7.4 else .03 * (y - 7.4) / 3))
                  for y in np.linspace(a, b, 5)]
            wing("Slat", sl, "primary_flat", thick=.165, n=20, cut=(0, .13))
        for y in (1.6, 3.4, 5.2, 7.2):
            box("FlapTrack", (.62, .05, .13), (FLAP_X + .02, sg * y, WING_Z - .16), "dark", bevel=.015)
        # aileron and tab gaps
        for y in (7.42, 9.1, 10.75):
            box("AilGap", (.46, .014, .075), (LE - CHORD * .88 + (.12 if y > 9 else 0), sg * y, WING_Z), "dark")
        lathe("TipLamp", [(.02, -.08), (.045, -.03), (.045, .05), (.01, .1)], "redlamp" if sg > 0 else "greenlamp", axis="X", loc=(LE - .62, sg * 11.42, WING_Z + .05), seg=12)
        lathe("LandLamp", [(.14, 0), (.13, -.03), (.04, -.05)], "glass", loc=(LE - .75, sg * 7.2, WING_Z - .19), seg=20)
        # flaps (moving)
        F = PIVOTS["Flaps"]
        wing("Flap", [(sg * y, FLAP_X - .02, .66, WING_Z - .035) for y in (.95, 3.0, 5.2, 7.36)], "primary_rib", "Flaps", .15, n=12)

    # Nacelles and engines
    for sg in (1, -1):
        y = sg * ENG_Y
        nac = fuselage("Nacelle", [(2.62, .50, ENG_Z - .50, ENG_Z + .50, 2, .5), (2.2, .54, ENG_Z - .54, ENG_Z + .52, 2, .5), (1.2, .50, ENG_Z - .50, ENG_Z + .50, 2.1, .5),
                                   (0.0, .36, ENG_Z - .30, ENG_Z + .44, 2.2, .55), (-1.0, .16, ENG_Z - .02, ENG_Z + .36, 2.1, .55), (-1.5, .03, ENG_Z + .18, ENG_Z + .24, 2, .5)],
                       "primary", cuts=30, seg=36)
        move(nac, (0, y, 0))
        lathe("Cowl", [(.50, 3.42), (.60, 3.36), (.66, 3.20), (.67, 2.95), (.655, 2.62), (.60, 2.60), (.58, 2.7), (.60, 3.2), (.50, 3.40)],
              "primary", axis="X", loc=(0, y, ENG_Z), seg=40, caps=False)
        lathe("CowlRing", [(.485, 3.425), (.555, 3.455), (.63, 3.39), (.675, 3.23), (.674, 3.18), (.60, 3.18)], "second", axis="X", loc=(0, y, ENG_Z), seg=40, caps=False)
        for a in range(0, 360, 30):  # cooling gills
            if a in (270,):
                continue
            g = box("Gill", (.24, .30, .014), (0, 0, 0), "primary_flat")
            move(g, (0, 0, 0), (0, -14, 0))
            move(g, (2.52, 0, .655))
            move(g, (0, y, ENG_Z), (a, 0, 0))
        lathe("Crankcase", [(.10, 3.60), (.17, 3.52), (.24, 3.36), (.26, 3.1), (.26, 2.7)], "steel", axis="X", loc=(0, y, ENG_Z), seg=24)
        lathe("Firewall", [(.02, 2.72), (.6, 2.71)], "black", axis="X", loc=(0, y, ENG_Z), seg=30)
        for i in range(9):  # nine cylinders with fins and push rods
            a = 360 / 9 * i
            for k in range(5):
                c = lathe("Fin", [(.075, .27 + k * .055), (.112, .282 + k * .055), (.075, .294 + k * .055)], "dark", seg=10, caps=False)
                move(c, (3.04, y, ENG_Z), (a, 0, 0))
            c = lathe("Cyl", [(.076, .2), (.076, .53), (.05, .56)], "dark", seg=10)
            move(c, (3.04, y, ENG_Z), (a, 0, 0))
            for dy in (-.05, .05):
                r = tube("Rod", [(3.20, dy * .5, .22), (3.14, dy, .54)], .011, "alloy", seg=5)
                move(r, (0, y, ENG_Z), (a, 0, 0))
        tube("ExhaustPipe", [(2.75, y + sg * .1, ENG_Z - .60), (2.45, y + sg * .12, ENG_Z - .70), (2.05, y + sg * .12, ENG_Z - .73)], [.09, .1, .1], "burnt", seg=14)
        lathe("ExhaustEnd", [(.075, 2.045), (.02, 2.05)], "black", axis="X", loc=(0, y + sg * .12, ENG_Z - .73), seg=14)
        lathe("OilCooler", [(.13, 2.6), (.16, 2.5), (.15, 1.9), (.06, 1.5)], "primary_flat", axis="X", loc=(0, y - sg * .12, ENG_Z - .52), seg=18)
        nt = tree_of(nac)
        for x in (1.9, 1.1):
            patch("NacPanel", nt, rect(-.3, -.18, .3, .18, .04), (x, sg * 5, ENG_Z + .05), *(PORT if sg > 0 else STARBOARD), "primary_flat", .012, .12, rim=.012)
        propeller("PropL" if sg > 0 else "PropR")

    # Struts, sponsons and fixed main gear
    for sg in (1, -1):
        rings("Sponson", [[(1.35 + px * c, sg * yy, zz + pz * h) for px, pz in ((.75, 0), (.6, .6), (.15, 1), (-.4, .8), (-.95, .1), (-.4, -.75), (.15, -1), (.6, -.6))]
                               for yy, zz, c, h in ((.55, .98, 1.0, .20), (1.1, .92, .85, .16), (1.62, .86, .62, .13), (1.78, .85, .4, .08))], "primary_flat", smooth=60)
        tube("MainStrut", [(1.28, sg * 1.60, .92), (1.10, sg * 5.55, WING_Z - .14)], [.17, .15], "primary_flat", seg=14, flat=((1, 0, 0), .42))
        tube("GearStrut", [(1.38, sg * 1.66, .8), (1.95, sg * 2.62, ENG_Z - .4)], [.115, .10], "primary_flat", seg=12, flat=((1, 0, 0), .55))
        tube("JuryStrut", [(1.18, sg * 3.7, 1.90), (1.12, sg * 3.55, WING_Z - .18)], .035, "primary_flat", seg=8)
        tube("Leg", [(1.38, sg * 1.66, .92), (1.38, sg * 1.68, .40)], [.09, .075], "dark", seg=12)
        tube("AxleArm", [(1.38, sg * 1.68, .42), (1.38, sg * 1.68, .33)], .085, "dark", seg=12)
        for yy in (1.50, 1.86):
            wheel("Wheel", .36, .20, (1.38, sg * yy, .29), hub="alloy")
        tube("Axle", [(1.38, sg * 1.5, .29), (1.38, sg * 1.86, .29)], .045, "steel", seg=10)
        tube("BrakePipe", [(1.27, sg * 1.68, .9), (1.24, sg * 1.70, .6), (1.32, sg * 1.70, .38)], .012, "rubber", seg=5)
        lathe("StrutCap", [(.14, -.03), (.16, 0), (.14, .03)], "dark", loc=(1.10, sg * 5.55, WING_Z - .19), seg=18)
    # tail wheel, set higher because the real aircraft sits on it
    tz = .30 + .44
    tube("TailLeg", [(-5.75, 0, 1.66), (-6.05, 0, tz + .28)], [.07, .06], "dark", seg=10)
    for sg in (1, -1):
        tube("TailFork", [(-6.05, sg * .04, tz + .28), (-6.12, sg * .11, tz + .1), (-6.15, sg * .11, tz - .02)], .025, "dark", seg=8)
    wheel("TailWheel", .20, .13, (-6.15, 0, tz - .02), hub="alloy")

    # Tail: tailplane, elevators, three oval fins with ribbed rudders
    tpz = 2.40
    wing("Tailplane", [(y, -5.62 - .10 * (abs(y) / 3.3), 1.32 - .16 * (abs(y) / 3.3), tpz) for y in (-3.3, -1.6, 0, 1.6, 3.3)], "primary_wing", thick=.12, n=14, cut=(0, .66))
    wing("Elevator", [(y, -6.50, .52, tpz) for y in (-3.28, -1.6, 0, 1.6, 3.28)], "primary_rib", thick=.13, n=10)

    def fin(y, z0, z1, x0, chord):
        h = z1 - z0
        prof = [(0, .30), (.04, .52), (.14, .78), (.32, .97), (.50, 1.0), (.70, .90), (.86, .68), (.95, .46), (1.0, .22)]
        hinge = x0 - chord * .56
        st_f, st_r = [], []
        for t, c in prof:
            z, full_c = z0 + t * h, chord * c
            le = hinge + full_c * .56
            st_f.append((z, le, full_c * .545, y))
            st_r.append((z, hinge - .012, full_c * .44, y))
        wing("Fin", st_f, "primary_wing", thick=.17, vertical=True, blunt=.035, n=10)
        wing("Rudder", st_r, "primary_rib", thick=.13, vertical=True, blunt=.0, n=8)
        return hinge
    for sg in (1, -1):
        fin(sg * 3.3, 1.45, 3.62, -5.55, 1.58)
        ft = tree_of([o for o in bpy.data.objects if o.name.startswith("Fin")])
        for s2 in (1, -1):
            frame = PORT if s2 > 0 else STARBOARD
            flash(ft, (-6.02, sg * 3.3 + s2 * .5, 2.62), frame, 1 if s2 < 0 else -1, .9)
        tube("FinBrace", [(-6.2, sg * .3, 1.95), (-6.0, sg * 2.2, tpz - .07)], .03, "primary_flat", seg=8, flat=((1, 0, 0), .6))
    fin(0, 2.42, 4.02, -5.62, 1.55)
    lathe("Beacon", [(.07, 0), (.07, .02), (.055, .1), (.02, .13)], "redlamp", loc=(-2.6, 0, 2.68), seg=14)

    # Windscreen and cockpit side windows
    for sg in (1, -1):
        window("Screen", body, rounded([(sg * .05, -.24), (sg * .50, -.21), (sg * .47, .20), (sg * .05, .24)], .06), (4.55 + .62 * 3, 0, 2.46 + .78 * 3), (0, 1, 0), (-.78, 0, .62), .03, .07)
        tube("ScreenWiper", [(4.74, sg * .2, 2.31), (4.52, sg * .32, 2.50)], .011, "black", seg=5)

    def side(sg, frame, f):
        u, v = frame
        o = lambda x, z: (x, sg * 5, z)
        P = lambda pts: [(f * x, z) for x, z in pts]
        window("Quarter", tree, rounded(P([(4.68, 2.06), (4.22, 2.04), (4.22, 2.50), (4.36, 2.50)]), .05), o(0, 0), u, v, .028, .07)
        window("SideW", tree, rounded(P([(4.12, 2.04), (3.52, 2.04), (3.52, 2.50), (4.12, 2.50)]), .06), o(0, 0), u, v, .028, .07)
        for x in (3.0, 2.0, 1.0, -.95, -2.3):
            window("CabinW", tree, rect(-.20, -.15, .20, .15, .06), o(x, 1.80), u, v, .03, .1)
        # blue cheatline from nose to tail, broken by the windows as on the real aircraft
        z = lambda x: float(np.interp(x, [-7.0, -2.5, 3, 5.0, 6.1], [2.16, 2.03, 2.03, 1.90, 1.64]))
        xs = np.linspace(-6.9, 6.05, 60)
        patch("Cheat", tree, ([(f * x, z(x) + .045) for x in xs] + [(f * x, z(x) - .045) for x in xs],
                              [(i, i + 1, 61 + i, 60 + i) for i in range(59)]), o(0, 0), u, v, "second", .012, .6)
        # cabin door, cargo door, panels
        for x0, x1, z0, z1 in ((-2.05, -1.25, 1.0, 2.36),) if sg > 0 else ((-2.05, -1.25, 1.0, 2.36), (4.05, 4.45, .95, 1.75)):
            pl = rounded([(x0, z0), (x1, z0), (x1, z1), (x0, z1)], .1, 3)
            line = []
            for i in range(len(pl)):
                a, b = Vector(pl[i - 1]), Vector(pl[i])
                n = max(1, int((b - a).length / .12))
                for k in range(1, n + 1):
                    c = a.lerp(b, k / n)
                    hit = tree.ray_cast(Vector((c.x, sg * 5, c.y)), Vector((0, -sg, 0)))[0]
                    line.append(hit)
            tube("DoorSeal", line + line[:1], .010, "dark", seg=5)
        patch("Handle", tree, rect(-.09, -.02, .09, .02, .015), o(-1.42, 1.55), u, v, "steel", .02, .1, rim=.02)
        for x, zz, w, h in ((.1, 1.25, .28, .16), (2.4, 1.2, .24, .2), (-3.4, 1.7, .2, .14), (5.35, 1.35, .2, .15)):
            patch("Access", tree, rect(-w, -h, w, h, .04), o(x, zz), u, v, "primary_flat", .010, .12, rim=.012)
        # markings
        sun(tree, o(-3.55, 1.80), u, v, .37)
        patch("Serial", tree, flat_text("FM1064", .36, .006), o(-4.95, 1.76), u, v, "black", .012, .1)
    on_sides(side)

    wt = tree_of([ob for ob in bpy.data.objects if ob.name.startswith("Wing")])
    for sg in (1, -1):  # sun squares above and below the wing
        sun(wt, (LE - 1.15, sg * 8.75, 6), (0, -1, 0), (1, 0, 0), .72)
        sun(wt, (LE - 1.15, sg * 8.75, 0), (0, 1, 0), (1, 0, 0), .72)
    # aerials
    tube("Mast", [(2.9, 0, 2.7), (2.8, 0, 3.12)], [.04, .02], "dark", seg=8, flat=((1, 0, 0), .5))
    tube("AerialWire", [(2.8, 0, 3.1), (-5.95, 0, 3.98)], .007, "black", seg=4)
    lathe("Loop", [(.16, 0), (.18, .06), (.12, .16), (.02, .19)], "offwhite", loc=(.0, 0, 2.90), seg=20)
    tube("Pitot", [(5.7, .28, 1.08), (5.75, .30, .92), (6.05, .30, .92)], .016, "alloy", seg=6)
    for x in (3.4, -.6):
        tube("Blade", [(x, 0, .76), (x - .12, 0, .52)], [.05, .025], "dark", seg=8, flat=((1, 0, 0), .3))


def sun(tree, o, u, v, s):
    """Blue square with the gold 14-point sun carried by the air force in the 1960s."""
    patch("SunEdge", tree, rect(-s * 1.07, -s * 1.07, s * 1.07, s * 1.07, .02), o, u, v, "blue", .012, .15)
    patch("SunField", tree, rect(-s, -s, s, s, .02), o, u, v, "skyblue", .019, .15)
    patch("Sun", tree, fan(star(0, 0, s * .88, s * .40), (0, 0)), o, u, v, "yellow", .027, .15)


def flash(tree, o, frame, f, s):
    for i, c in enumerate(("skyblue", "blue", "yellow")):
        a = (-.24 + .16 * i) * s
        x0, x1 = sorted((-f * a, -f * (a + .16 * s)))
        patch("Flash", tree, [(x0, -.24 * s), (x1, -.24 * s), (x1, .24 * s), (x0, .24 * s)], o, *frame, c, .014, .1)


def propeller(part):
    c = Vector(PIVOTS[part])
    lathe("PropHub", [(.10, -.10), (.13, -.06), (.13, .08), (.09, .14), (.085, .26), (.05, .31), (.01, .32)], "steel", part, 20, "X", c)
    for i in range(3):
        prof = [(.10, .10, 62), (.22, .11, 58), (.38, .19, 46), (.62, .25, 36), (.95, .26, 28), (1.22, .22, 24), (1.32, .19, 23)]
        tip = [(1.32, .19, 23), (1.42, .14, 22), (1.46, .06, 22)]
        for stn, paint in ((prof, "steel"), (tip, "yellow")):
            rs = []
            for r, ch, tw in stn:
                a = math.radians(tw)
                ring = []
                for q, t in ((-.5, 0), (-.25, .07), (.1, .10), (.35, .06), (.5, 0), (.35, -.02), (.1, -.03), (-.25, -.02)):
                    w, h = q * ch, t * ch * (2.2 if r < .3 else 1)
                    ring.append((w * math.sin(a) + h * math.cos(a), w * math.cos(a) - h * math.sin(a), r))
                rs.append(ring)
            b = rings("PropBlade", rs, paint, part, smooth=50)
            move(b, c, (120 * i, 0, 0))


if __name__ == "__main__":
    import sys
    reset()
    build()
    t = triangles()
    print("triangles", sum(t.values()))
    out, which = sys.argv[-2:]
    V = {"a": ((17, 17, 6), (-.5, .5, 2), 45), "b": ((-15, 16, 7), (-1.5, 0, 2), 42), "c": ((11, 6.5, 2.6), (2.8, .8, 2), 45), "d": ((3, 15, .4), (-.6, 1, 2.2), 40)}
    preview(f"{out}/twin_{which}.png", *V[which], samples=16, skin=("C4C8CC", "223A78"))
