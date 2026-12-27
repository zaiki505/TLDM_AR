"""Renders a built vehicle with a skin, using the same formula as the Unreal material.

    python3 preview_skins.py <Name> <build folder> <picture.png> <view> <primary hex> <secondary hex> [camouflage 0-1] [metal 0-1]
"""
import sys
import bpy
import vehicle_lib as lib
from build_vehicles import lin

VIEWS = {"PatrolVessel": {"front": ((30, 26, 14), (0, 0, 2.2), 50), "close": ((17, 14, 9), (4, 0, 3.6), 55), "back": ((-24, 24, 13), (-2, 0, 2.5), 42)},
         "Wasp": {"front": ((9, 8.5, 4), (-1.2, 0, 1.4), 50), "close": ((5.5, 3.6, 2.2), (.7, 0, 1.35), 50), "back": ((-10, -8.5, 4.2), (-1.6, 0, 1.4), 45)},
         "TwinPioneer": {"front": ((17, 17, 6), (-.5, .5, 2), 40), "close": ((11, 6.5, 2.6), (2.8, .8, 2), 45), "back": ((-15, 16, 7), (-1.5, 0, 2), 40)}}


def main(name, folder, path, view, primary, secondary, camo=0.0, metal=0.0):
    bpy.ops.wm.open_mainfile(filepath=f"{folder}/{name}.blend")
    mat = bpy.data.materials["M_" + name]
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()
    new, link = t.nodes.new, t.links.new
    tex = {}
    for k in "DMN":
        n = new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(f"{folder}/T_{name}_{k}.png")
        n.image.colorspace_settings.name = "sRGB" if k == "D" else "Non-Color"
        n.image.alpha_mode = "CHANNEL_PACKED"
        tex[k] = n
    sep = new("ShaderNodeSeparateColor")
    link(tex["M"].outputs[0], sep.inputs[0])

    def mix(f, a, b, kind="MIX"):
        n = new("ShaderNodeMix")
        n.data_type, n.blend_type = "RGBA", kind
        for sock, v in ((n.inputs[0], f), (n.inputs[6], a), (n.inputs[7], b)):
            if hasattr(v, "links"):
                link(v, sock)
            else:
                sock.default_value = v
        return n.outputs[2]
    p, s = lin(primary) + [1], lin(secondary) + [1]
    m = new("ShaderNodeMath")
    m.operation = "MULTIPLY"
    link(tex["D"].outputs[1], m.inputs[0])
    m.inputs[1].default_value = camo
    main_colour = mix(m.outputs[0], p, s)
    tint = mix(sep.outputs[2], (1, 1, 1, 1), main_colour)
    tint = mix(tex["M"].outputs[1], tint, mix(camo, s, mix(tex["D"].outputs[1], p, s)))
    b = new("ShaderNodeBsdfPrincipled")
    link(mix(1.0, tex["D"].outputs[0], tint, "MULTIPLY"), b.inputs["Base Color"])
    link(sep.outputs[0], b.inputs["Roughness"])
    link(sep.outputs[1], b.inputs["Metallic"])
    inv = new("ShaderNodeSeparateColor")  # DirectX normal map: flip green back for Blender
    link(tex["N"].outputs[0], inv.inputs[0])
    g = new("ShaderNodeMath")
    g.operation = "SUBTRACT"
    g.inputs[0].default_value = 1
    link(inv.outputs[1], g.inputs[1])
    j = new("ShaderNodeCombineColor")
    link(inv.outputs[0], j.inputs[0]); link(g.outputs[0], j.inputs[1]); link(inv.outputs[2], j.inputs[2])
    nm = new("ShaderNodeNormalMap")
    link(j.outputs[0], nm.inputs["Color"])
    link(nm.outputs[0], b.inputs["Normal"])
    o = new("ShaderNodeOutputMaterial")
    link(b.outputs[0], o.inputs[0])
    lib.render(path, *VIEWS[name][view], res=(1400, 900), samples=20)


if __name__ == "__main__":
    a = sys.argv[1:]
    main(*a[:6], *[float(v) for v in a[6:8]])
