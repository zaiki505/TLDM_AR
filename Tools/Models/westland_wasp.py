"""Westland Wasp HAS.1 M499-07, the example displayed in Melaka. Z = 0 is the ground, X = 0 the rotor mast.
Fuselage 9.24 m, main rotor 9.83 m. Pivots: main rotor and tail rotor."""
import math
import bpy
import numpy as np
from mathutils import Vector
from vehicle_lib import *

SEAM = 0.013  # half width of the panel seams, about one texture pixel
PIVOTS = {"Rotor": (0, 0, 2.70), "TailRotor": (-6.05, .33, 2.42)}


def build():
    # Cabin and centre body
    body = fuselage("Body", [
        # x, half width, bottom, top, exponent, widest point
        (2.55, .05, 1.08, 1.18, 2.0, .5), (2.50, .30, .90, 1.32, 2.2, .5), (2.36, .52, .76, 1.43, 2.4, .5),
        (2.12, .66, .67, 1.50, 2.7, .5), (1.98, .71, .65, 1.56, 2.8, .5), (1.62, .78, .62, 1.86, 2.9, .47), (1.26, .82, .61, 2.12, 3.1, .44),
        (1.05, .83, .61, 2.18, 3.3, .44), (.7, .85, .61, 2.21, 3.4, .44), (.25, .85, .61, 2.19, 3.4, .44), (.10, .84, .61, 2.10, 3.4, .44),
        (.0, .83, .61, 1.75, 3.6, .5), (-.6, .78, .62, 1.70, 3.6, .5), (-1.3, .62, .68, 1.70, 3.4, .52),
        (-1.9, .43, .80, 1.70, 3.0, .54), (-2.3, .36, .92, 1.70, 2.8, .55)], "primary", cuts=70, seg=56,
        power=[(2.55, -.6)])
    # Tail boom and swept pylon in one piece: x, z, half width, half height, exponent
    path = np.array([(-2.2, 1.30, .37, .40, 2.8), (-3.2, 1.405, .27, .305, 2.6), (-4.2, 1.50, .20, .225, 2.4), (-4.8, 1.57, .165, .20, 2.3),
                     (-5.1, 1.69, .15, .19, 2.2), (-5.45, 1.95, .13, .18, 2.1), (-5.85, 2.29, .11, .16, 2.0), (-6.12, 2.52, .09, .13, 2.0), (-6.18, 2.57, .04, .06, 2.0)])
    k = np.arange(len(path))
    t = np.linspace(0, len(path) - 1, 49)
    P = np.stack([pchip(k, path[:, c], t) for c in range(5)], 1)
    rs = []
    for i, (x, z, w, h, n) in enumerate(P):
        q0, q1 = P[max(i - 1, 0)], P[min(i + 1, len(P) - 1)]
        d = Vector((q1[0] - q0[0], 0, q1[1] - q0[1])).normalized()
        up = Vector((d.z, 0, -d.x))
        ring = []
        for j in range(36):
            an = 2 * math.pi * j / 36
            c, sn = math.cos(an), math.sin(an)
            ring.append(Vector((x, w * math.copysign(abs(c)**(2 / n), c), z)) + up * (h * math.copysign(abs(sn)**(2 / n), sn)))
        rs.append(ring)
    boom = rings("Boom", rs, "primary")
    wing("Stabiliser", [(-.05, -5.62, .62, 2.40), (-.6, -5.68, .55, 2.42), (-1.12, -5.75, .46, 2.44), (-1.18, -5.82, .3, 2.44)],
         "primary_wing", thick=.11)
    tube("TailSkid", [(-4.9, 0, 1.4), (-5.25, 0, 1.12), (-5.5, 0, 1.08)], .03, "dark", seg=8)
    G = PIVOTS["TailRotor"]
    lathe("Gearbox", [(.05, -.12), (.14, -.08), (.15, .1), (.09, .16), (.06, .3)], "dark", axis="Y", loc=(G[0], 0, G[2]), seg=18)
    tube("DriveShaft", [(-2.0, 0, 1.76), (-5.0, 0, 1.80)], .045, "dark", seg=10)
    tube("DriveShaft2", [(-5.0, 0, 1.80), (-6.0, 0, 2.52)], .04, "dark", seg=10)
    for x in (-2.7, -3.5, -4.3):
        box("ShaftBearing", (.1, .14, .12), (x, 0, 1.75), "dark", bevel=.02)

    # Glazing
    for sg in (1, -1):  # windscreen, two panes and a centre post
        y = lambda a: sg * a
        window("Screen", body, rounded([(y(.045), -.45), (y(.60), -.42), (y(.66), -.25), (y(.66), .30), (y(.56), .43), (y(.045), .46)], .08),
               Vector((1.64 + .66 * 3, 0, 1.84 + .75 * 3)), (0, 1, 0), (-.75, 0, .66), .028, .07)
        window("Chin", body, rounded([(y(.30), -.17), (y(.50), -.15), (y(.52), .13), (y(.33), .16)], .07), (5, 0, 1.10), (0, 1, 0), (0, 0, 1), .022, .06)
        window("Roof", body, rounded([(.98, y(.10)), (.98, y(.58)), (.48, y(.62)), (.48, y(.10))], .08), (0, 0, 5), (1, 0, 0), (0, 1, 0), .022, .08)
        tube("ScreenWiper", [(2.03, sg * .25, 1.56), (1.72, sg * .34, 1.86)], .011, "black", seg=5)
    tree = tree_of(body)

    def side(sg, frame, f):
        u, v = frame
        o = lambda x, z: (x, sg * 4, z)
        P = lambda pts: [(f * x, z) for x, z in pts]
        window("DoorW", tree, rounded(P([(1.02, 1.36), (1.60, 1.36), (1.46, 1.68), (1.16, 1.98), (1.02, 1.98)]), .06), o(0, 0), u, v, .03, .08)
        window("Quarter", tree, rounded(P([(1.70, 1.34), (1.90, 1.34), (1.70, 1.56)]), .03), o(0, 0), u, v, .018, .05)
        window("NoseW", tree, rounded(P([(1.62, .92), (2.06, .92), (2.02, 1.18), (1.58, 1.22)]), .07), o(0, 0), u, v, .025, .08)
        window("RearW", tree, rounded(P([(.20, 1.40), (.88, 1.36), (.88, 1.98), (.30, 1.98)]), .07), o(0, 0), u, v, .03, .08)
        # door outlines, hinges, handles
        for pts in ([(.96, .78), (1.52, .78), (1.56, 1.30), (1.66, 1.34), (1.52, 1.70), (1.20, 2.04), (.96, 2.04)],
                    [(.12, .78), (.92, .78), (.92, 2.04), (.24, 2.04), (.12, 1.7)]):
            pl = rounded(P(pts), .05, 3)
            line = []
            for i in range(len(pl)):
                a, b = Vector((f * pl[i - 1][0], pl[i - 1][1])), Vector((f * pl[i][0], pl[i][1]))
                n = max(1, int((b - a).length / .08))
                for k in range(1, n + 1):
                    c = a.lerp(b, k / n)
                    hit = tree.ray_cast(Vector((c.x, sg * 4, c.y)), Vector((0, -sg, 0)))
                    line.append(hit[0] + hit[1] * .003 * (1 if hit[1].y * sg > 0 else -1))
            tube("DoorSeal", line + line[:1], .009, "dark", seg=5)
        for x, z in ((1.02, 1.22), (.86, 1.22)):
            patch("Handle", tree, rect(-.07, -.018, .07, .018, .015), o(x, z), u, v, "yellow", .02, .05, rim=.02)
        # blister on the cabin side
        pts = []
        for i in range(9):
            t = i / 8 * math.pi / 2
            r, d = math.cos(t)**.55, .17 * math.sin(t)
            pts.append([(.52 + .32 * r * math.copysign(abs(math.cos(a))**.7, math.cos(a)), sg * (.80 + d),
                         1.06 + .20 * r * math.copysign(abs(math.sin(a))**.7, math.sin(a))) for a in np.linspace(0, 2 * math.pi, 24, endpoint=False)])
        rings("Blister", pts, "primary_flat", caps=True)
        # vents, panels, step, markings
        for k in range(4):
            patch("Louvre", tree, rect(-.2, -.012, .2, .012, .005), o(-.45, .95 + k * .06), u, v, "dark", .012, .1, rim=.012)
        patch("Panel", tree, rect(-.26, -.17, .26, .17, .03), o(-.95, 1.05), u, v, "primary_flat", .012, .1, rim=.012)
        tube("Step", [(1.15, sg * .72, .66), (1.15, sg * .80, .44), (.85, sg * .80, .44), (.85, sg * .72, .66)], .016, "dark", seg=6)
        patch("Navy", tree, flat_text("TLDM", .30, .006), o(-.75, 1.42), u, v, "white", .012, .08)
        bt = tree_of(boom)
        patch("Serial", bt, flat_text("M499-07", .25, .004), o(-3.35, 1.42), u, v, "white", .012, .08)
        flash(bt, sg, o(-4.55, 1.52), u, v, f)
        patch("Warn", bt, rect(-.03, -.2, .03, .2, .01), o(-4.15, 1.5), u, v, "red", .012, .08)
    on_sides(side)

    # Mast fairing legs and rotor head support
    top = Vector((0, 0, 2.52))
    for x, y in ((.12, .34), (.12, -.34), (-.62, .32), (-.62, -.32)):
        tube("MastLeg", [(x, y, 1.72), (x * .15, y * .22, 2.45)], .035, "dark", seg=8)
    lathe("MastTube", [(.30, 1.70), (.30, 1.86), (.2, 1.95), (.15, 2.3), (.19, 2.36), (.19, 2.44), (.1, 2.52), (.07, 2.62)], "dark", seg=24, loc=(0, 0, 0))
    lathe("Swash", [(.23, 2.36), (.25, 2.38), (.25, 2.42), (.22, 2.44)], "steel", seg=24)
    lathe("RotorBrake", [(.26, 1.98), (.26, 2.0)], "steel", seg=24)

    # Exposed Nimbus engine on the deck behind the mast
    ez = 2.06
    lathe("Intake", [(.12, -.42), (.24, -.44), (.27, -.52), (.24, -.60), (.20, -.62)], "steel", axis="X", loc=(0, 0, ez), seg=28)
    lathe("Compressor", [(.20, -.62), (.23, -.66), (.23, -.86), (.27, -.9), (.27, -.98), (.21, -1.02), (.21, -1.18), (.25, -1.2), (.25, -1.32), (.19, -1.36)],
          "alloy", axis="X", loc=(0, 0, ez), seg=28)
    lathe("HotSection", [(.19, -1.36), (.24, -1.42), (.25, -1.7), (.2, -1.76)], "burnt", axis="X", loc=(0, 0, ez), seg=28)
    lathe("JetPipe", [(.2, -1.74), (.19, -1.9), (.21, -2.3), (.225, -2.42), (.195, -2.42), (.17, -2.1), (.05, -2.0)], "burnt", axis="X", loc=(0, 0, ez + .03), seg=28)
    for a in range(0, 360, 30):  # fuel burners around the combustion chamber
        t = math.radians(a)
        tube("Burner", [(-1.24, .25 * math.cos(t), ez + .25 * math.sin(t)), (-1.36, .28 * math.cos(t), ez + .28 * math.sin(t)),
                        (-1.5, .25 * math.cos(t), ez + .25 * math.sin(t))], .014, "steel", seg=6)
    for x in (-.88, -1.33, -1.72):
        torus("Flange", .262 if x > -1.6 else .225, .012, (x, 0, ez), "steel", axis="X", seg=28, sec=6)
    for sg in (1, -1):
        for x in (-.75, -1.6):
            tube("EngMount", [(x, sg * .36, 1.68), (x, sg * .2, ez - .1)], .025, "dark", seg=6)
            tube("EngMount", [(x - .25, sg * .36, 1.68), (x, sg * .2, ez - .1)], .02, "dark", seg=6)
        box("Accessory", (.26, .13, .2), (-.8, sg * .29, ez - .06), "dark", bevel=.02)
        lathe("Pump", [(.06, 0), (.07, .02), (.07, .2), (.04, .24)], "steel", axis="X", loc=(-1.15, sg * .29, ez - .1), seg=14)
        lathe("OilTank", [(.02, -.2), (.09, -.16), (.1, 0), (.09, .16), (.02, .2)], "alloy", axis="X", loc=(-.35, sg * .36, 1.86), seg=16)
        for k, (a, b, c) in enumerate((((-.7, .24, .12), (-1.0, .3, .02), (-1.3, .24, .1)), ((-.6, .2, -.16), (-.95, .31, -.2), (-1.5, .22, -.12)),
                                       ((-.68, .12, .22), (-1.05, .16, .26), (-1.42, .1, .22)))):
            tube("Pipe", [(q[0], sg * q[1], ez + q[2]) for q in (a, b, c)], .013 + .004 * k, "rubber" if k == 1 else "steel", seg=6)
    box("EngineTray", (1.75, .74, .05), (-1.05, 0, 1.70), "dark", bevel=.015)

    # Undercarriage: four castoring wheels on splayed legs
    for sx, ax in ((1.18, 1.0), (-1.30, -1.0)):
        for sg in (1, -1):
            hub = Vector((sx, sg * 1.30, .22))
            knee = Vector((sx + .02 * ax, sg * 1.28, .66))
            y0 = .74 if sx > 0 else .56
            tube("LegA", [(sx + .42, sg * y0, .74), knee], .032, "dark", seg=8)
            tube("LegB", [(sx - .42, sg * (y0 if sx > 0 else y0 - .06), .74), knee], .032, "dark", seg=8)
            tube("Oleo", [(sx, sg * (y0 + .05), 1.18), Vector((sx, sg * (y0 + .05), 1.18)).lerp(knee, .55)], .042, "dark", seg=10)
            tube("OleoRod", [Vector((sx, sg * (y0 + .05), 1.18)).lerp(knee, .5), knee], .024, "alloy", seg=8)
            lathe("Pivot", [(.05, -.12), (.055, .1), (.03, .13)], "dark", loc=knee, seg=12)
            tube("Fork", [knee + Vector((0, 0, -.08)), hub + Vector((.06, sg * .0, .26)), hub + Vector((.02, sg * .09, .16)), hub + Vector((0, sg * .09, 0))],
                 .024, "dark", seg=8)
            tube("Axle", [hub + Vector((0, -.06, 0)), hub + Vector((0, sg * .1, 0))], .025, "steel", seg=8)
            wheel("Wheel", .22, .13, hub, hub="alloy")

    # Emergency flotation canisters at roof height
    for sg in (1, -1):
        c = Vector((.35, sg * 1.02, 2.16))
        lathe("Float", [(.02, -.70), (.10, -.68), (.155, -.6), (.165, -.5), (.165, .5), (.155, .6), (.10, .68), (.02, .70)], "dark", axis="X", loc=c, seg=24)
        for x in np.linspace(-.5, .5, 7):
            torus("FloatRib", .166, .009, c + Vector((x, 0, 0)), "black", axis="X", seg=24, sec=5)
        for x in (-.32, .32):
            tube("FloatArm", [c + Vector((x, 0, -.1)), (c.x + x, sg * .76, 1.95)], .024, "dark", seg=6)
            tube("FloatArm", [c + Vector((x, -sg * .1, 0)), (c.x + x, sg * .55, 2.13)], .02, "dark", seg=6)

    # Torpedo on the ventral station with its crutches
    t = Vector((-.05, 0, .42))
    lathe("Torpedo", [(.02, 1.24), (.09, 1.20), (.14, 1.08), (.162, .9), (.162, -.8), (.13, -1.02), (.07, -1.2), (.05, -1.22)], "second", axis="X", loc=t, seg=28)
    lathe("TorpNose", [(.02, 1.245), (.094, 1.203), (.145, 1.08), (.166, .9), (.166, .78)], "orange", axis="X", loc=t, seg=28)
    for x in (.45, -.35):
        torus("TorpBand", .165, .012, t + Vector((x, 0, 0)), "dark", axis="X", seg=28, sec=5)
    for a in range(4):
        f = rings("TorpFin", [[(x, o, r) for x, r in ((-.95, .1), (-1.2, .06), (-1.24, .2), (-1.08, .2))] for o in (-.008, .008)], "dark")
        move(f, t, (45 + 90 * a, 0, 0))
    lathe("TorpProp", [(.16, -1.25), (.17, -1.25), (.17, -1.30), (.16, -1.30)], "steel", axis="X", loc=t, seg=20)
    for x in (.45, -.35):
        for sg in (1, -1):
            tube("Crutch", [(x, sg * .3, .64), (x, sg * .13, .53)], .022, "dark", seg=6)
        box("Rack", (.1, .16, .1), (x, 0, .62), "dark", bevel=.015)

    # Small fittings
    lathe("Beacon", [(.06, 0), (.06, .02), (.05, .1), (.02, .13)], "redlamp", loc=(-6.1, 0, 2.58), seg=14)
    lathe("LandLight", [(.09, .0), (.1, -.05), (.06, -.12)], "offwhite", loc=(1.75, 0, .66), seg=16)
    tube("Pitot", [(2.25, .18, 1.42), (2.33, .18, 1.52), (2.72, .18, 1.52)], .012, "alloy", seg=6)
    for sg in (1, -1):
        tube("Mirror", [(2.0, sg * .66, 1.36), (2.2, sg * .86, 1.46)], .01, "dark", seg=5)
        lathe("NavLamp", [(.03, -.05), (.035, 0), (.02, .06)], "redlamp" if sg > 0 else "greenlamp", axis="X", loc=(.3, sg * .87, 1.3), seg=10)
    tube("Whip", [(-2.9, 0, 1.12), (-3.05, 0, .72)], [.02, .008], "black", seg=6)
    tube("WireAerial", [(-1.0, -.55, 1.15), (-2.6, -.6, 1.3), (-4.6, -.38, 1.5)], .006, "black", seg=4)
    lathe("Winch", [(.05, -.12), (.08, -.1), (.08, .1), (.05, .12)], "steel", axis="X", loc=(.75, -.72, 2.22), seg=14)
    tube("WinchArm", [(.75, -.45, 2.12), (.75, -.72, 2.22), (.75, -.98, 2.32)], .03, "dark", seg=8)

    rotor()
    tail_rotor()


def flash(tree, sg, o, u, v, f):
    """Small Malaysian flag."""
    w, h = .36, .20
    X = lambda x: -f * x  # the canton leads
    for i in range(14):
        y0 = h / 2 - (i + 1) * h / 14
        a, b = sorted((X(-w / 2), X(w / 2)))
        patch("FlashStripe", tree, [(a, y0), (b, y0), (b, y0 + h / 14), (a, y0 + h / 14)], o, u, v, "red" if i % 2 == 0 else "white", .010, .12)
    a, b = sorted((X(-w / 2), X(0)))
    patch("Canton", tree, [(a, h / 2 - 8 * h / 14), (b, h / 2 - 8 * h / 14), (b, h / 2), (a, h / 2)], o, u, v, "blue", .014, .1)
    patch("CantonStar", tree, fan(star(X(-.07), h / 2 - 4 * h / 14, .032, .015), (X(-.07), h / 2 - 4 * h / 14)), o, u, v, "yellow", .017, .1)
    c = X(-.12)
    outer = [(c + .042 * math.cos(t), h / 2 - 4 * h / 14 + .042 * math.sin(t)) for t in np.linspace(.6, 2 * math.pi - .6, 14)]
    inner = [(c + .012 + .034 * math.cos(t), h / 2 - 4 * h / 14 + .034 * math.sin(t)) for t in np.linspace(.8, 2 * math.pi - .8, 14)]
    pts = outer + inner
    if f < 0:
        pts = [(2 * c - x, y) for x, y in pts]
    patch("Crescent", tree, (pts, [(j, j + 1, 15 + j, 14 + j) for j in range(13)]), o, u, v, "yellow", .017, .1)


def rotor():
    c = Vector(PIVOTS["Rotor"])
    lathe("Hub", [(.08, -.12), (.17, -.08), (.19, 0), (.17, .07), (.08, .1), (.07, .18), (.02, .2)], "dark", "Rotor", 24, loc=c)
    for i in range(4):
        parts = [
            rings("Cuff", [[(x, y * w, z * h) for y, z in ((1, 0), (.7, .7), (0, 1), (-.7, .7), (-1, 0), (-.7, -.7), (0, -1), (.7, -.7))]
                           for x, w, h in ((.12, .08, .06), (.4, .07, .055), (.62, .075, .05), (.78, .12, .035), (.92, .13, .02))], "dark", "Rotor"),
            wing("Blade", [(.85, .05, .14, 0), (1.05, .075, .27, .002), (2.5, .075, .27, -.004), (4.45, .075, .27, -.035)], "dark", "Rotor", .11, n=9),
            wing("BladeTip", [(4.45, .075, .27, -.035), (4.85, .075, .27, -.045), (4.915, .06, .22, -.047)], "yellow", "Rotor", .11, n=9),
            tube("Damper", [(.2, .13, .02), (.55, .15, .02)], .025, "steel", "Rotor", 8),
            tube("PitchLink", [(.3, -.1, -.24), (.32, -.12, .0)], .014, "steel", "Rotor", 6),
            lathe("Bolt", [(.035, -.075), (.035, .075)], "steel", "Rotor", 10, loc=(.45, 0, 0)),
            lathe("Bolt", [(.03, -.05), (.03, .05)], "steel", "Rotor", 10, loc=(.7, .05, 0)),
        ]
        for k in (1, 2):  # wing() spans along Y, turn it to run along X
            move(parts[k], rot=(0, 0, -90))
        for p in parts:
            move(p, c, (0, 0, 45 + 90 * i))


def tail_rotor():
    c = Vector(PIVOTS["TailRotor"])
    lathe("TailHub", [(.04, -.08), (.085, -.05), (.085, .04), (.03, .07)], "dark", "TailRotor", 16, "Y", c)
    for i in range(4):
        R = [(.10, .06), (.2, .13), (.42, .15), (.6, .15), (.78, .15), (.96, .15), (1.1, .15), (1.145, .12)]
        cols = ["black", "black", "white", "black", "white", "black", "red"]
        for k in range(7):
            (r0, c0), (r1, c1) = R[k], R[k + 1]
            b = wing("TailBlade", [(r0, c0 * .3, c0, 0), (r1, c1 * .3, c1, 0)], cols[k], "TailRotor", .13, vertical=True, n=7)
            move(b, c, (0, 90 * i, 0))


if __name__ == "__main__":
    import sys
    reset()
    build()
    t = triangles()
    print("triangles", sum(t.values()))
    out, which = sys.argv[-2:]
    V = {"a": ((9, 8.5, 4), (-1.2, 0, 1.4), 50), "b": ((-7, -9.5, 4.2), (-1.2, 0, 1.4), 45), "c": ((5.5, 3.6, 2.2), (.7, 0, 1.35), 50), "d": ((-1, 14, 2), (-1.6, 0, 1.4), 45)}
    preview(f"{out}/wasp_{which}.png", *V[which], samples=16)
