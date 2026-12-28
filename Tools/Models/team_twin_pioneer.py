"""The team's own Twin Pioneer, prepared for the app and marked as FM1064, the example in Melaka.

The source file is not in the repository. Give its path in the variable TEAM_TWIN.
"""
import os

import numpy as np

import team_models as team
from vehicle_lib import *
from twin_pioneer import sun, flash

SEAM = 0.024
ORIGIN = (0, -.6, -.367)  # middle of the aircraft, under the main wheels
PIVOTS = {"PropL": (3.81, 2.8, 3.019), "PropR": (3.813, -2.8, 3.018), "Flaps": (.031, 0, 3.54)}
PAINTED = tuple(f"tp_{a}_paint_{b}" for a in ("fus", "nac", "wing") for b in ("side", "top", "bottom"))


def build():
    pieces, palettes = team.read(os.environ["TEAM_TWIN"], ORIGIN)
    team.paint_textures(None, "t", PAINTED, os.path.join(os.environ.get("TEAM_WORK", "/tmp"), "twin"))
    team.palette_paints("t", palettes, glass=(2,))
    reset()
    old = [p for p in pieces if 9 in p.tags and p.ob == "Body"]  # white letters, roundels and fin flashes
    print("old markings taken off:", len(old))
    pieces = [p for p in pieces if p not in old]
    for p in pieces:  # three propeller tips were left in the body
        if p.ob == "Body" and p.tags <= {7, 17} and p.inside((3.4, -5, 1.4), (4.2, 5, 4.2)) and max(abs(p.lo[1]), abs(p.hi[1])) > 1.3:
            p.ob = "L_propellor" if p.lo[1] > 0 else "R_propellor"
            print("propeller tip moved to", p.ob)
    part = {"L_propellor": "PropL", "R_propellor": "PropR", "L_wingflap_1": "Flaps", "R_wingflap_1": "Flaps"}
    groups = {}
    for p in pieces:
        groups.setdefault(part.get(p.ob, "Body"), []).append(p)
    body = team.look(groups["Body"])

    def paint(p, tag):
        if isinstance(tag, str):
            return tag
        return "glass" if tag == 2 else "t%d" % tag
    n = lambda ps: sum(len(p.faces) for p in ps)
    skin = [p for p in body if p.tags & set(PAINTED)]
    rest = [p for p in body if not p.tags & set(PAINTED)]
    small = [p for p in rest if len(p.faces) < 60]
    big = [p for p in rest if len(p.faces) >= 60]
    ratio = min(1, (45000 - n(small)) / (n(skin) + n(big)))
    print("visible faces: painted", n(skin), "fittings", n(big), "small", n(small), "keep", round(ratio, 2))
    fus = [p for p in skin if p.hi[1] < 1.2 and p.lo[1] > -1.2 and p.hi[0] - p.lo[0] > 10]
    fins = [p for p in skin if p.hi[2] - p.lo[2] > 1.9 and p.hi[0] < -4 and p not in fus]
    others = [p for p in skin if p not in fus and p not in fins]
    fuselage = team.place(fus, "Fuselage", "Body", paint, ratio)
    fin = team.place(fins, "Fins", "Body", paint, ratio)
    wing_ob = team.place(others, "WingAndMore", "Body", paint, ratio)
    team.place(big, "Fittings", "Body", paint, ratio)
    team.place(small, "Small", "Body", paint)
    for name, room in (("PropL", 1800), ("PropR", 1800), ("Flaps", 2600)):
        g = team.look(groups[name])
        team.place(g, name, name, paint, min(1, room / n(g)))

    tree, wt, ft = tree_of(fuselage), tree_of(wing_ob), tree_of(fin)

    def side(sg, frame, f):
        u, v = frame
        o = lambda x, z: (x, sg * 6, z)
        # blue cheatline from nose to tail, above the cabin windows
        z = lambda x: float(np.interp(x, [-7.2, -2.5, 3, 4.6, 5.9], [2.78, 2.60, 2.60, 2.50, 2.10]))
        xs = np.linspace(-7.0, 5.85, 60)
        patch("Cheat", tree, ([(f * x, z(x) + .05) for x in xs] + [(f * x, z(x) - .05) for x in xs],
                              [(i, i + 1, 61 + i, 60 + i) for i in range(59)]), o(0, 0), u, v, "second", .008, .6)
        sun(tree, o(-3.05, 2.10), u, v, .36)
        patch("Serial", tree, flat_text("FM1064", .36, .001), o(-4.35, 2.27), u, v, "black", .016, .1)
        for fin_side in (1, -1):  # both faces of the outer fins
            flash(ft, (-6.29, fin_side * 3.8 + sg * .5, 3.78), frame, 1 if sg < 0 else -1, 1.2)
    on_sides(side)
    for sg in (1, -1):  # sun squares above and below the wing
        sun(wt, (.80, sg * 8.8, 7), (0, -1, 0), (1, 0, 0), .66)
        sun(wt, (.80, sg * 8.8, 0), (0, 1, 0), (1, 0, 0), .66)
