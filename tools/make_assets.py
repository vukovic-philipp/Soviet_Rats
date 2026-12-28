# Generates every model in assets/models. Run:
#   blender --background --factory-startup --python tools/make_assets.py
#
# Everything here is written in GAME space (metres, Y up, a rat faces -Z) and converted to Blender's
# Z-up on the way in; the glTF exporter converts it back.
import math
import os
import random

import bpy
from mathutils import Vector

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "models")
random.seed(7)

# --- palette (sRGB hex) ------------------------------------------------------------------------
C = {
    "concrete": "#a9a8a2", "concrete_dark": "#8d8c87", "concrete_wet": "#74746f", "mortar": "#c6c3b8",
    "ground": "#b49a6c", "ground_dark": "#a1875b", "sand": "#e6c36a", "gravel": "#8f8b86", "gravel2": "#a9a49c",
    "paper": "#d8b98a", "red": "#c8463a", "mustard": "#e0a526", "blue": "#3f6f9e", "water": "#5fb4e6",
    "metal": "#79838c", "metal_dark": "#4b5258", "rust": "#a65a32", "wood": "#9a6a3c", "white": "#f2efe6",
    "fur": "#9a8577", "fur_light": "#d9cbbb", "pink": "#e89a9a", "black": "#241d1d", "green": "#5b8c4a",
    "glass": "#9fd0e8", "onion": "#d9a441", "onion_dark": "#b97f2c", "overall": "#4f6d8a",
}


def linear(hex_color):
    def channel(i):
        v = int(hex_color[i:i + 2], 16) / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return (channel(1), channel(3), channel(5), 1.0)


def material(name):
    m = bpy.data.materials.get(name)
    if not m:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = linear(C[name])
        bsdf.inputs["Roughness"].default_value = 0.9
    return m


parts = []


def to_bl(p):
    return Vector((p[0], -p[2], p[1]))


def finish(obj, color, rot=(0, 0, 0)):
    # game rotation (x, y, z) -> Blender (x, -z, y)
    obj.rotation_euler = (rot[0], -rot[2], rot[1])
    obj.data.materials.clear()
    obj.data.materials.append(material(color))
    parts.append(obj)
    return obj


def box(center, size, color, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=to_bl(center))
    o = bpy.context.object
    o.scale = (size[0], size[2], size[1])
    return finish(o, color, rot)


def cylinder(center, radius, height, color, rot=(0, 0, 0), sides=12, top=None):
    """Upright (game Y) cylinder or, with `top`, a truncated cone."""
    if top is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=height, location=to_bl(center))
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=top, depth=height, location=to_bl(center))
    return finish(bpy.context.object, color, rot)


def ball(center, size, color, rot=(0, 0, 0), detail=2):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=detail, radius=0.5, location=to_bl(center))
    o = bpy.context.object
    o.scale = (size[0], size[2], size[1])
    return finish(o, color, rot)


def rod(a, b, radius, color, sides=8):
    a, b = to_bl(a), to_bl(b)
    d = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=d.length, location=(a + b) / 2)
    o = bpy.context.object
    o.rotation_euler = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_euler()
    o.data.materials.append(material(color))
    parts.append(o)
    return o


def export(name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.object.join()
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format="GLB",
                              use_selection=True, export_yup=True, export_apply=True,
                              export_materials="EXPORT", export_texcoords=False, export_animations=False)
    bpy.ops.object.delete()
    parts.clear()


def onion(center, s):
    x, y, z = center
    ball((x, y, z), (s, s * 0.85, s * 0.6), "onion")
    cylinder((x, y + s * 0.52, z), s * 0.14, s * 0.3, "onion_dark", top=0.0, sides=8)
    for dx in (-0.22, 0.0, 0.22):
        box((x + dx * s, y, z - s * 0.29), (s * 0.04, s * 0.6, s * 0.04), "onion_dark", (0, 0, dx))
    for dx in (-0.12, 0.0, 0.12):
        rod((x, y - s * 0.42, z), (x + dx * s, y - s * 0.6, z), s * 0.02, "onion_dark")


# --- rat ---------------------------------------------------------------------------------------
def rat():
    # torso, origin at the feet
    ball((0, 0.38, 0.02), (0.46, 0.5, 0.42), "fur")
    ball((0, 0.34, -0.09), (0.34, 0.36, 0.26), "fur_light")
    cylinder((0, 0.27, 0.01), 0.215, 0.17, "overall", top=0.225)
    for x in (-0.1, 0.1):
        box((x, 0.44, -0.185), (0.05, 0.22, 0.04), "overall", (0.22, 0, 0))
        ball((x, 0.36, -0.215), (0.05, 0.05, 0.03), "mustard")
    export("rat_body")

    # head, origin at the neck
    ball((0, 0.13, -0.02), (0.4, 0.34, 0.36), "fur")
    cylinder((0, 0.09, -0.24), 0.11, 0.22, "fur_light", (-math.pi / 2, 0, 0), top=0.035, sides=10)
    ball((0, 0.09, -0.36), (0.08, 0.07, 0.06), "pink")
    for x in (-0.085, 0.085):
        ball((x, 0.18, -0.165), (0.085, 0.1, 0.06), "white")
        ball((x, 0.18, -0.2), (0.042, 0.052, 0.025), "black")
    for x in (-0.022, 0.022):
        box((x, 0.015, -0.265), (0.036, 0.07, 0.015), "white")
    for side in (-1, 1):
        ball((side * 0.22, 0.27, 0.02), (0.17, 0.19, 0.05), "fur", (0, -side * 0.35, -side * 0.35))
        ball((side * 0.22, 0.27, -0.005), (0.11, 0.13, 0.03), "pink", (0, -side * 0.35, -side * 0.35))
        for dy in (-0.025, 0.025):
            rod((side * 0.06, 0.08, -0.29), (side * 0.27, 0.08 + dy * 2.2, -0.24), 0.004, "black", 4)
    export("rat_head")

    # hard hat, same origin as the head; white so the player colour can tint it
    ball((0, 0.3, 0.0), (0.36, 0.26, 0.36), "white")
    cylinder((0, 0.29, -0.01), 0.23, 0.03, "white", sides=14)
    box((0, 0.42, 0.0), (0.05, 0.04, 0.3), "white")
    ball((0, 0.36, -0.175), (0.07, 0.065, 0.03), "onion")
    cylinder((0, 0.4, -0.175), 0.012, 0.03, "onion_dark", top=0.0, sides=6)
    export("rat_hat")

    # arm, origin at the shoulder, hanging down
    rod((0, 0, 0), (0, -0.2, -0.01), 0.045, "fur")
    ball((0, -0.23, -0.015), (0.1, 0.09, 0.1), "pink")
    export("rat_arm")

    # leg, origin at the hip
    rod((0, 0, 0), (0, -0.14, 0.0), 0.055, "fur")
    ball((0, -0.15, -0.05), (0.13, 0.08, 0.2), "pink")
    export("rat_leg")

    # tail segment along +Z
    rod((0, 0, 0), (0, 0, 0.15), 0.034, "pink", 6)
    ball((0, 0, 0.15), (0.066, 0.066, 0.066), "pink", detail=1)
    export("rat_tail")


# --- carried things, origin at the centre ------------------------------------------------------
def items():
    box((0, 0, 0), (0.56, 0.26, 0.38), "paper")
    box((0, 0.0, 0), (0.18, 0.268, 0.386), "red")
    for x in (-0.29, 0.29):
        box((x, 0, 0), (0.04, 0.2, 0.32), "paper")
    onion((0, 0.0, -0.2), 0.12)
    export("sack")

    ball((0, -0.03, 0), (0.38, 0.28, 0.38), "sand", detail=1)
    ball((0.08, 0.07, 0.04), (0.2, 0.18, 0.2), "sand", detail=1)
    ball((-0.09, 0.05, -0.06), (0.17, 0.15, 0.17), "sand", detail=1)
    export("sand")

    for i in range(9):
        p = (random.uniform(-0.1, 0.1), random.uniform(-0.09, 0.08), random.uniform(-0.1, 0.1))
        s = random.uniform(0.13, 0.2)
        ball(p, (s, s * 0.85, s), "gravel" if i % 2 else "gravel2", (p[0] * 9, p[2] * 9, 0), detail=1)
    export("gravel")

    cylinder((0, -0.02, 0), 0.17, 0.34, "metal", top=0.22)
    cylinder((0, 0.15, 0), 0.232, 0.04, "metal_dark")
    cylinder((0, 0.165, 0), 0.19, 0.02, "black")
    rod((-0.22, 0.15, 0), (-0.14, 0.3, 0), 0.014, "metal_dark")
    rod((-0.14, 0.3, 0), (0.14, 0.3, 0), 0.014, "metal_dark")
    rod((0.14, 0.3, 0), (0.22, 0.15, 0), 0.014, "metal_dark")
    export("bucket")

    cylinder((0, 0.178, 0), 0.19, 0.02, "water")
    export("bucket_water")

    cylinder((0, 0.18, 0), 0.19, 0.03, "concrete_wet")
    ball((0.04, 0.19, 0.02), (0.22, 0.1, 0.2), "concrete_wet", detail=1)
    export("bucket_concrete")

    for y, z in ((-0.04, -0.07), (-0.04, 0.07), (-0.04, 0.0), (0.045, -0.035), (0.045, 0.035)):
        rod((-0.8, y, z), (0.8, y, z), 0.024, "rust", 6)
    for x in (-0.45, 0.45):
        box((x, 0, 0), (0.06, 0.15, 0.2), "metal_dark")
    export("rebar")

    rod((0, 0, 0.26), (0, 0, 0.1), 0.035, "wood")
    rod((0, 0, 0.1), (0, -0.04, 0.04), 0.015, "metal_dark")
    cylinder((0, -0.04, -0.1), 0.15, 0.025, "metal", (0, 0, 0), sides=3)
    ball((0, -0.015, -0.1), (0.14, 0.05, 0.12), "mortar", detail=1)
    export("trowel")


# --- panels, origin at the centre; openings match game/sim/shapes.cpp ---------------------------
def seams(x0, x1, y0, y1, t):
    for z in (-t / 2 - 0.004, t / 2 + 0.004):
        for y in (y0 + 0.06, y1 - 0.06):
            box(((x0 + x1) / 2, y, z), (x1 - x0 - 0.08, 0.025, 0.006), "concrete_dark")


def panels():
    w, h, t = 2.4, 2.0, 0.24
    box((0, 0, 0), (w, h, t), "concrete")
    seams(-1.2, 1.2, -1.0, 1.0, t)
    for x in (-0.8, 0.8):
        for z in (-0.125, 0.125):
            ball((x, 0.72, z), (0.09, 0.09, 0.03), "metal_dark")
    export("panel_wall")

    # door: opening 1.0 x 1.55
    for x in (-0.85, 0.85):
        box((x, 0, 0), (0.7, h, t), "concrete")
    box((0, 0.775, 0), (1.0, 0.45, t), "concrete")
    for x in (-0.47, 0.47):
        box((x, -0.225, 0), (0.06, 1.55, t + 0.04), "wood")
    box((0, 0.52, 0), (1.0, 0.06, t + 0.04), "wood")
    seams(-1.2, 1.2, 0.55, 1.0, t)
    export("panel_door")

    # window: opening 1.1 x 0.8, sill 0.7 above the bottom
    for x in (-0.875, 0.875):
        box((x, 0, 0), (0.65, h, t), "concrete")
    box((0, -0.65, 0), (1.1, 0.7, t), "concrete")
    box((0, 0.75, 0), (1.1, 0.5, t), "concrete")
    for x in (-0.53, 0.53):
        box((x, 0.1, 0), (0.05, 0.8, t * 0.6), "white")
    for y in (-0.275, 0.475):
        box((0, y, 0), (1.1, 0.05, t * 0.6), "white")
    box((0, 0.1, 0), (0.04, 0.8, t * 0.4), "white")
    box((0, -0.32, 0), (1.2, 0.05, t + 0.1), "white")
    seams(-1.2, 1.2, -1.0, 1.0, t)
    export("panel_window")

    box((0, 0, 0), (2.64, 0.2, 2.64), "concrete")
    for z in (-0.66, 0.0, 0.66):
        box((0, 0.103, z), (2.5, 0.008, 0.03), "concrete_dark")
    for x in (-1.0, 1.0):
        for z in (-1.0, 1.0):
            ball((x, 0.1, z), (0.12, 0.05, 0.12), "metal_dark")
    export("panel_slab")

    box((0, 0, 0), (0.24, 2.0, 0.24), "mortar")
    export("mortar_post")


# --- stations, origin on the ground ------------------------------------------------------------
def mixer():
    for x in (-0.55, 0.55):
        rod((x, 0.0, -0.45), (x * 0.9, 1.0, 0.0), 0.07, "metal_dark")
        rod((x, 0.0, 0.45), (x * 0.9, 1.0, 0.0), 0.07, "metal_dark")
        cylinder((x * 1.15, 0.18, 0.45), 0.18, 0.1, "black", (0, 0, math.pi / 2))
    rod((-0.55, 0.25, -0.33), (0.55, 0.25, -0.33), 0.04, "metal_dark")
    box((0.72, 0.7, 0), (0.34, 0.46, 0.5), "mustard")
    cylinder((0.72, 1.0, 0.1), 0.05, 0.18, "metal_dark")
    box((0, 0.55, -0.66), (0.4, 0.08, 0.5), "metal", (-0.35, 0, 0))
    export("mixer_base")

    # drum, origin at its axle; rotates around its own (tilted) Y axis
    cylinder((0, -0.14, 0), 0.34, 0.34, "mustard", top=0.55, sides=14)
    cylinder((0, 0.17, 0), 0.55, 0.28, "mustard", sides=14)
    cylinder((0, 0.44, 0), 0.55, 0.26, "mustard", top=0.36, sides=14)
    cylinder((0, 0.585, 0), 0.3, 0.04, "black", sides=14)
    for i in range(3):
        a = i * math.tau / 3
        box((math.cos(a) * 0.545, 0.17, math.sin(a) * 0.545), (0.09, 0.3, 0.09), "red", (0, -a, 0))
    cylinder((0, 0.03, 0), 0.565, 0.06, "metal_dark", sides=14)
    export("mixer_drum")

    rod((0, 0, 0), (0, 0.55, 0), 0.035, "metal_dark")
    ball((0, 0.58, 0), (0.16, 0.16, 0.16), "red")
    export("lever")

    box((0, 0.05, 0), (0.3, 0.1, 0.3), "metal_dark")
    export("lever_base")


def yard_sources():
    for z in (-0.5, 0.0, 0.5):
        box((0, 0.05, z), (1.5, 0.1, 0.22), "wood")
    for x in (-0.6, -0.2, 0.2, 0.6):
        box((x, 0.14, 0), (0.28, 0.05, 1.3), "wood")
    for layer in range(3):
        for i in range(2 if layer < 2 else 1):
            x = (i - 0.5) * 0.62 if layer < 2 else 0.0
            box((x, 0.3 + layer * 0.27, 0.0), (0.56, 0.25, 0.9), "paper", (0, random.uniform(-0.08, 0.08), 0))
            box((x, 0.3 + layer * 0.27, 0.0), (0.18, 0.256, 0.91), "red")
    export("pile_cement")

    cylinder((0, 0.42, 0), 1.15, 0.84, "sand", top=0.1, sides=11)
    ball((0.6, 0.08, 0.35), (0.7, 0.3, 0.7), "sand", detail=1)
    rod((-0.55, 0.2, -0.55), (-0.85, 1.1, -0.85), 0.035, "wood")
    box((-0.5, 0.16, -0.5), (0.26, 0.04, 0.32), "metal", (0.6, 0.78, 0))
    export("pile_sand")

    cylinder((0, 0.34, 0), 1.05, 0.68, "gravel", top=0.25, sides=9)
    for _ in range(40):
        a, r = random.uniform(0, math.tau), random.uniform(0.15, 1.15)
        s = random.uniform(0.13, 0.28)
        ball((math.cos(a) * r, max(0.06, 0.68 - r * 0.56), math.sin(a) * r), (s, s, s),
             random.choice(("gravel", "gravel2")), detail=1)
    export("pile_gravel")

    for x in (-0.6, 0.6):
        for z in (-0.3, 0.3):
            box((x, 0.35, z), (0.1, 0.7, 0.1), "wood")
        box((x, 0.55, 0), (0.1, 0.08, 0.7), "wood")
    for i in range(9):
        z = -0.24 + i * 0.06
        rod((-0.85, 0.63 + (i % 2) * 0.04, z), (0.85, 0.63 + (i % 2) * 0.04, z), 0.022, "rust", 6)
    export("rebar_rack")

    cylinder((0, 0.02, -0.25), 0.55, 0.04, "water", sides=10)
    rod((0, 0, 0.1), (0, 1.15, 0.1), 0.07, "metal")
    rod((0, 1.05, 0.1), (0, 1.05, -0.25), 0.055, "metal")
    rod((0, 1.05, -0.25), (0, 0.92, -0.25), 0.055, "metal")
    cylinder((0, 1.2, 0.1), 0.12, 0.05, "red", sides=8)
    export("tap")

    box((0, 0.04, 0), (1.5, 0.08, 0.6), "wood")
    for x in (-0.72, 0.72):
        box((x, 0.25, 0.26), (0.06, 0.45, 0.06), "wood")
    box((0, 0.46, 0.26), (1.5, 0.08, 0.05), "wood")
    export("bucket_stand")


def mold_and_crane():
    box((0, 0.04, 0), (2.9, 0.08, 2.9), "metal_dark")
    for s in (-1.4, 1.4):
        box((s, 0.14, 0), (0.1, 0.14, 2.9), "metal")
        box((0, 0.14, s), (2.7, 0.14, 0.1), "metal")
        for k in (-1.0, 0.0, 1.0):
            box((s * 1.05, 0.12, k), (0.08, 0.2, 0.14), "mustard")
    export("mold")

    for i in range(5):
        rod((-1.05 + i * 0.525, 0, -0.95), (-1.05 + i * 0.525, 0, 0.95), 0.025, "rust", 6)
        rod((-1.1, 0.02, -0.95 + i * 0.475), (1.1, 0.02, -0.95 + i * 0.475), 0.025, "rust", 6)
    export("rebar_grid")

    box((0, 0, 0), (1.0, 1.0, 1.0), "concrete_wet")
    export("concrete_fill")

    box((0, 0.1, 0), (0.5, 0.2, 0.5), "concrete_dark")
    rod((0, 0.2, 0), (0, 0.85, 0), 0.08, "metal")
    rod((0, 0.6, 0), (0.45, 0.6, 0), 0.06, "metal")
    export("steam_pipe")

    for i in range(10):
        a, b = i * math.tau / 10, (i + 1) * math.tau / 10
        rod((math.cos(a) * 0.22, 0, math.sin(a) * 0.22), (math.cos(b) * 0.22, 0, math.sin(b) * 0.22), 0.035, "red", 6)
    for i in range(2):
        a = i * math.pi / 2
        rod((math.cos(a) * 0.22, 0, math.sin(a) * 0.22), (-math.cos(a) * 0.22, 0, -math.sin(a) * 0.22), 0.022, "red", 6)
    export("valve_wheel")

    # gantry: fixed runway posts and rails along X at z = +-6, height 7.2
    for z in (-6.0, 6.0):
        for x in (-6.0, 6.0):
            box((x, 3.55, z), (0.28, 7.1, 0.28), "mustard")
            box((x, 0.08, z), (0.7, 0.16, 0.7), "concrete_dark")
            for k in range(4):
                rod((x - 0.14, 0.4 + k * 1.6, z), (x + 0.14, 1.7 + k * 1.6, z), 0.03, "black", 4)
        box((0, 7.2, z), (12.6, 0.2, 0.24), "metal_dark")
    export("crane_runway")

    for x in (-0.18, 0.18):
        box((x, 0, 0), (0.12, 0.3, 12.4), "mustard")
    for k in range(-5, 6):
        box((0, 0, k * 1.1), (0.3, 0.06, 0.08), "black")
    export("crane_bridge")

    box((0, 0, 0), (0.75, 0.24, 0.6), "red")
    for x in (-0.26, 0.26):
        for z in (-0.22, 0.22):
            cylinder((x, 0.14, z), 0.1, 0.08, "black", (math.pi / 2, 0, 0), sides=10)
    export("crane_trolley")

    # cable: unit length downwards from the origin (stretched at run time)
    rod((0, 0, 0), (0, -1, 0), 0.025, "black", 6)
    export("crane_cable")

    box((0, 0.1, 0), (0.3, 0.2, 0.3), "mustard")
    for i in range(6):
        a, b = math.pi * (0.1 + i * 0.28), math.pi * (0.1 + (i + 1) * 0.28)
        rod((math.sin(a) * 0.13, -0.12 + math.cos(a) * 0.13, 0), (math.sin(b) * 0.13, -0.12 + math.cos(b) * 0.13, 0),
            0.035, "metal_dark", 6)
    export("crane_hook")

    box((0, 0.4, 0), (0.45, 0.8, 0.35), "metal")
    box((0, 0.85, -0.02), (0.6, 0.14, 0.45), "mustard", (-0.3, 0, 0))
    for x, c in ((-0.17, "red"), (0.0, "green"), (0.17, "black")):
        rod((x, 0.9, -0.04), (x, 1.05, -0.09), 0.02, "metal_dark", 6)
        ball((x, 1.06, -0.095), (0.08, 0.08, 0.08), c)
    export("crane_console")


def scenery():
    box((0, -0.25, 0), (60, 0.5, 60), "ground")
    for _ in range(90):
        x, z = random.uniform(-28, 28), random.uniform(-28, 28)
        s = random.uniform(0.5, 2.6)
        cylinder((x, 0.002 + random.random() * 0.004, z), s, 0.004, "ground_dark", sides=7)
    export("ground")

    box((0, 0.1, 0), (7.2, 0.2, 4.2), "concrete_dark")
    for x in (-3.6, 3.6):
        for z in (-2.1, 2.1):
            box((x, 0.13, z), (0.28, 0.26, 0.28), "mustard")
    export("foundation")

    for x in (-0.95, -0.32, 0.32, 0.95):
        box((x, 0.6, 0), (0.55, 1.2, 0.08), "wood", (0, 0, random.uniform(-0.03, 0.03)))
    for y in (0.3, 0.9):
        box((0, y, 0.07), (2.5, 0.1, 0.06), "wood")
    export("fence")

    box((0, 0.05, 0), (1.6, 0.1, 1.2), "metal_dark")
    for z in (-0.56, 0.56):
        box((0, 0.3, z), (1.6, 0.6, 0.08), "green")
    for x in (-0.76, 0.76):
        box((x, 0.3, 0), (0.08, 0.6, 1.2), "green")
    box((0, 0.34, -0.61), (0.6, 0.22, 0.02), "white")
    export("scrap_bin")

    rod((0, 0, 0), (0, 3.2, 0), 0.06, "metal_dark")
    box((0.62, 2.55, 0), (1.15, 1.2, 0.05), "red")
    box((0.62, 1.9, 0), (1.15, 0.12, 0.055), "mustard")
    onion((0.62, 2.55, -0.05), 0.55)
    export("banner")

    for x in (-1.2, 1.2):
        for z in (-0.7, 0.7):
            box((x, 0.9, z), (0.12, 1.8, 0.12), "wood")
    box((0, 1.95, 0), (2.9, 0.14, 1.9), "red", (0.1, 0, 0))
    box((0, 1.15, 0.72), (2.3, 1.1, 0.08), "wood")
    for x in (-0.7, 0.0, 0.7):
        box((x, 1.2, 0.665), (0.5, 0.65, 0.02), "white", (0, 0, random.uniform(-0.05, 0.05)))
        for k in range(4):
            box((x, 1.38 - k * 0.12, 0.652), (0.34, 0.03, 0.006), "black")
    onion((0, 2.45, -0.3), 0.7)
    export("hut")

    # a finished five storey block for the horizon
    box((0, 4.0, 0), (12, 8.0, 3), "concrete")
    box((0, 8.12, 0), (12.3, 0.24, 3.3), "concrete_dark")
    for floor in range(5):
        y = 0.95 + floor * 1.55
        for i in range(7):
            x = -4.8 + i * 1.6
            if floor == 0 and i % 3 == 1:
                box((x, 0.55, -1.52), (0.7, 1.1, 0.05), "wood")
                continue
            box((x, y, -1.52), (0.75, 0.7, 0.05), "white")
            box((x, y, -1.55), (0.63, 0.58, 0.03), "mustard" if random.random() < 0.15 else "glass")
            if (i + floor) % 4 == 2:
                box((x, y - 0.45, -1.7), (1.0, 0.3, 0.35), "red" if i % 2 else "blue")
        box((0, y - 0.7, -1.51), (12.0, 0.04, 0.02), "concrete_dark")
    for x in (-3.2, 0.0, 3.2):
        box((x, 4.0, -1.51), (0.04, 8.0, 0.02), "concrete_dark")
    export("block")


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rat()
    items()
    panels()
    mixer()
    yard_sources()
    mold_and_crane()
    scenery()
    print("models written:", len([f for f in os.listdir(OUT) if f.endswith(".glb")]))


main()
