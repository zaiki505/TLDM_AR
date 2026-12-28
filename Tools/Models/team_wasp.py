"""The team's own Westland Wasp, prepared for the app and marked as M499-07, the example in Melaka.

The source file is not in the repository. Give its path in the variable TEAM_WASP.
"""
import os

import bmesh

import team_models as team
from vehicle_lib import *
from westland_wasp import flash

SEAM = 0.013
ORIGIN = (.201, .576, .042)  # rotor mast, ground
PIVOTS = {"Rotor": (0, 0, 2.669), "TailRotor": (-6.32, .272, 2.44)}
PAINTED = ("wasp_paint_side", "wasp_paint_top", "wasp_paint_bottom")
TAIL = -5.11  # the tail pylon behind the fold takes the second skin colour


def is_old_marking(p):
    side = abs(p.lo[1]) > .55 or abs(p.hi[1]) > .55
    if p.tags == {21, 29}:
        return True  # roundel
    if p.tags == {7} and p.lo[2] > .6:
        return True  # letters and numbers
    if p.tags == {4} and p.inside((-1.4, -1, 1.5), (-1.1, 1, 1.7)):
        return True  # white patch
    # squadron badge on the cabin blister
    return side and p.tags <= {4, 7, 22, 23, 24} and p.inside((.5, -1.2, 1.0), (.85, 1.2, 1.46)) and max(abs(p.lo[1]), abs(p.hi[1])) > .98


def build():
    pieces, palettes = team.read(os.environ["TEAM_WASP"], ORIGIN)
    team.paint_textures(None, "w", PAINTED, os.path.join(os.environ.get("TEAM_WORK", "/tmp"), "wasp"))
    team.palette_paints("w", palettes, glass=(5, 30))
    reset()
    old = [p for p in pieces if is_old_marking(p)]
    print("old markings taken off:", len(old))
    pieces = [p for p in pieces if p not in old]
    groups = {"Body": [p for p in pieces if p.ob == "Body"], "Rotor": [p for p in pieces if p.ob == "Propellor"],
              "TailRotor": [p for p in pieces if p.ob == "Tail Propellor"]}
    body = team.look(groups["Body"])

    def paint(p, tag):
        if isinstance(tag, str):
            return tag
        if tag in (5, 30):
            return "glass"
        if tag == 3:  # red frames and fittings follow the body, the plugs in the exhausts become black openings
            if p.hi[0] < -2.1 and p.lo[2] > 2.0 and p.hi[0] - p.lo[0] < .3 and p.lo[0] > -2.6:
                return "black"
            return "primary_flat"
        return "w%d" % tag
    skin = [p for p in body if p.tags & set(PAINTED)]
    rest = [p for p in body if not p.tags & set(PAINTED)]
    small = [p for p in rest if len(p.faces) < 60]
    big = [p for p in rest if len(p.faces) >= 60]
    n = lambda ps: sum(len(p.faces) for p in ps)
    room = 45000 - n(small)
    ratio = min(1, room / (n(skin) + n(big)))
    print("visible faces: painted", n(skin), "fittings", n(big), "small", n(small), "keep", round(ratio, 2))
    shell = team.place(skin, "Shell", "Body", paint, ratio)
    team.place(big, "Fittings", "Body", paint, ratio)
    team.place(small, "Small", "Body", paint)
    rotor = team.look(groups["Rotor"])
    team.place(rotor, "Rotor", "Rotor", paint, min(1, 3500 / n(rotor)))
    tail = team.look(groups["TailRotor"])
    team.place(tail, "TailRotor", "TailRotor", paint, min(1, 2000 / n(tail)))

    tree = tree_of(shell)

    def side(sg, frame, f):
        u, v = frame
        o = lambda x, z: (x, sg * 5, z)
        patch("Navy", tree, flat_text("TLDM", .30, .006), o(-.85, 1.27), u, v, "white", .013, .08)
        patch("Serial", tree, flat_text("M499-07", .22, .004), o(-3.05, 1.57), u, v, "white", .013, .08)
        flash(tree, sg, o(-1.86, 1.42), u, v, f)
    on_sides(side)

    # tail pylon in the second colour
    me = shell.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(TAIL, 0, 0), plane_no=(1, 0, 0))
    second = {}
    for name in PAINTED:
        SOURCE_TEXTURES[name + "_tail"] = SOURCE_TEXTURES[name]
        PAINTS[name + "_tail"] = PAINTS[name][:3] + (2, 0)
    for f in bm.faces:
        if f.calc_center_median().x < TAIL:
            name = me.materials[f.material_index].name
            if name in PAINTED:
                if name not in second:
                    me.materials.append(material(name + "_tail"))
                    second[name] = len(me.materials) - 1
                f.material_index = second[name]
    bm.to_mesh(me)
    bm.free()
