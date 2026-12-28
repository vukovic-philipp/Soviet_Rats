# Generates every model in assets/models. Run:
#   blender --background --factory-startup --python tools/make_assets.py
# or only some of the sections in main(), which leaves the other files alone:
#   blender --background --factory-startup --python tools/make_assets.py -- rat items
#
# Everything here is written in GAME space (metres, Y up, a rat faces -Z) and converted to Blender's
# Z-up on the way in; the glTF exporter converts it back.
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Quaternion, Vector
from mathutils.bvhtree import BVHTree

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "models")
random.seed(7)

# --- palette (sRGB hex) ------------------------------------------------------------------------
C = {
    "concrete": "#a9a8a2", "concrete_dark": "#8d8c87", "concrete_wet": "#74746f", "mortar": "#c6c3b8",
    "ground": "#b49a6c", "ground_dark": "#a1875b", "sand": "#e6c36a", "gravel": "#8f8b86", "gravel2": "#a9a49c",
    "paper": "#d8b98a", "red": "#c8463a", "mustard": "#e0a526", "blue": "#3f6f9e", "water": "#5fb4e6",
    "metal": "#79838c", "metal_dark": "#4b5258", "rust": "#a65a32", "wood": "#9a6a3c", "white": "#f2efe6",
    "fur": "#9a8577", "fur_light": "#d9cbbb", "pink": "#e89a9a", "black": "#241d1d", "green": "#5b8c4a",
    "glass": "#9fd0e8", "pine": "#3f6b45", "pine_light": "#4f8052", "leaf": "#8fb04a", "bark": "#6e4a2f",
    "rubber": "#2f2d2e", "grass": "#7f9a48", "onion": "#d9a441", "onion_dark": "#b97f2c", "overall": "#4f6d8a",
    "olive": "#6b7046", "olive_dark": "#4f5434", "lamp": "#f6e7b0", "orange": "#e07b2a", "zinc": "#c9d1d6",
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


def box(center, size, color, rot=(0, 0, 0), bevel=True):
    """Boxes get a small chamfer that catches the light (ART-03)."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(size[0], size[2], size[1]), verts=bm.verts)
    width = min(0.03, 0.22 * min(size))
    if bevel and min(size) >= 0.05:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=width, segments=1, affect="EDGES")
    mesh = bpy.data.meshes.new("box")
    bm.to_mesh(mesh)
    bm.free()
    o = bpy.data.objects.new("box", mesh)
    bpy.context.collection.objects.link(o)
    o.location = to_bl(center)
    return finish(o, color, rot)


def cylinder(center, radius, height, color, rot=(0, 0, 0), sides=12, top=None):
    """Upright (game Y) cylinder or, with `top`, a truncated cone."""
    if top is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=height, location=to_bl(center))
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=top, depth=height, location=to_bl(center))
    return finish(bpy.context.object, color, rot)


def plate(outline, z, thickness, color):
    """An upright sheet: outline in (x, y), counterclockwise seen from +Z."""
    n = len(outline)
    verts = [to_bl((x, y, z + s * thickness / 2)) for s in (-1, 1) for x, y in outline]
    faces = [tuple(reversed(range(n))), tuple(range(n, 2 * n))]
    faces += [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
    mesh = bpy.data.meshes.new("plate")
    mesh.from_pydata(verts, [], faces)
    o = bpy.data.objects.new("plate", mesh)
    bpy.context.collection.objects.link(o)
    return finish(o, color)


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


floating = []


def check_connected(name):
    """Every part must touch the rest of its model (ART-07). Collects the ones that hang in the air."""
    bpy.context.view_layer.update()
    trees, lows, highs = [], [], []
    for o in parts:
        verts = [o.matrix_world @ v.co for v in o.data.vertices]
        trees.append(BVHTree.FromPolygons(verts, [tuple(p.vertices) for p in o.data.polygons]))
        lows.append([min(v[k] for v in verts) for k in range(3)])
        highs.append([max(v[k] for v in verts) for k in range(3)])

    def touch(a, b):
        if any(lows[a][k] > highs[b][k] + 0.004 or lows[b][k] > highs[a][k] + 0.004 for k in range(3)):
            return False
        if trees[a].overlap(trees[b]):
            return True
        for x, y in ((a, b), (b, a)):           # resting on it, or fully inside
            for v in parts[x].data.vertices:
                p = parts[x].matrix_world @ v.co
                near, normal, _, dist = trees[y].find_nearest(p)
                if near is not None and (dist < 0.004 or (p - near).dot(normal) < 0):
                    return True
        return False

    seen, queue = {0}, [0]
    while queue:
        a = queue.pop()
        for b in range(len(parts)):
            if b not in seen and touch(a, b):
                seen.add(b)
                queue.append(b)
    for i, o in enumerate(parts):
        if i not in seen:
            c = [(lows[i][k] + highs[i][k]) / 2 for k in range(3)]
            floating.append(f"{name}: {o.data.materials[0].name} part at ({c[0]:.2f}, {c[2]:.2f}, {-c[1]:.2f})")


written = []


def export(name):
    written.append(name)
    check_connected(name)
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
        depth = 0.285 * math.sqrt(1.0 - (dx * 2.1) ** 2)
        box((x + dx * s, y, z - s * depth), (s * 0.04, s * 0.5, s * 0.08), "onion_dark", (0, 0, dx), bevel=False)
    for dx in (-0.12, 0.0, 0.12):
        rod((x, y - s * 0.42, z), (x + dx * s, y - s * 0.6, z), s * 0.02, "onion_dark")


# --- skeletons ---------------------------------------------------------------------------------
def tube(points, radii, color, sides=8):
    """A closed hose along the points, with a ring of vertices at each: something that can bend."""
    pts = [to_bl(p) for p in points]
    verts, faces = [], []
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        turn = Vector((0, 0, 1)).rotation_difference(d)
        for k in range(sides):
            a = k * math.tau / sides
            verts.append(p + turn @ Vector((math.cos(a) * radii[i], math.sin(a) * radii[i], 0)))
    n = len(pts)
    for i in range(n - 1):
        for k in range(sides):
            m = (k + 1) % sides
            faces.append((i * sides + k, i * sides + m, (i + 1) * sides + m, (i + 1) * sides + k))
    faces += [tuple(reversed(range(sides))), tuple((n - 1) * sides + k for k in range(sides))]
    mesh = bpy.data.meshes.new("tube")
    mesh.from_pydata(verts, [], faces)
    o = bpy.data.objects.new("tube", mesh)
    bpy.context.collection.objects.link(o)
    return finish(o, color)


def weigh(obj, weights):
    """weights: a joint's name, or a function from a point in game space to {joint: weight}."""
    obj["skin"] = len(skins)
    skins.append(weights if callable(weights) else lambda p, name=weights: {name: 1.0})
    return obj


skins = []


def export_skinned(name, joints, clips):
    """joints: {name: (parent or None, position)}, parents first. clips: {name: (seconds, pose)}, where pose maps
    0..1 to {joint: [(axis, angle), ...] or ([...], offset)}: turns about the axes of the game, carried along by the parent."""
    written.append(name)
    check_connected(name)
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for o in parts:
        for v in o.data.vertices:
            for joint, w in skins[o["skin"]]((v.co.x, v.co.z, -v.co.y)).items():
                if w > 0.0:
                    (o.vertex_groups.get(joint) or o.vertex_groups.new(name=joint)).add([v.index], w, "REPLACE")
    bpy.ops.object.join()
    mesh = bpy.context.object

    rig = bpy.data.objects.new(name, bpy.data.armatures.new(name))
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for joint, (parent, at) in joints.items():
        bone = rig.data.edit_bones.new(joint)
        bone.head = to_bl(at)
        bone.tail = bone.head + Vector((0, 0, 0.05))       # all bones alike: only their heads matter
        bone.parent = rig.data.edit_bones[parent] if parent else None
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh.parent = rig
    mesh.modifiers.new("rig", "ARMATURE").object = rig

    fps = 30
    bpy.context.scene.render.fps = fps
    rig.animation_data_create()
    for clip, (seconds, pose) in clips.items():
        action = bpy.data.actions.new(clip)
        rig.animation_data.action = action
        frames = round(seconds * fps)
        for f in range(frames + 1):
            wanted = pose(f / frames)
            for joint in joints:
                turns, offset = wanted.get(joint, ()), (0, 0, 0)
                if isinstance(turns, tuple) and len(turns) == 2:
                    turns, offset = turns
                q = Quaternion()
                for axis, angle in turns:
                    q = q @ Quaternion(to_bl(axis), angle)
                bone = rig.pose.bones[joint]
                rest = rig.data.bones[joint].matrix_local.to_quaternion()
                bone.rotation_mode = "QUATERNION"
                bone.rotation_quaternion = rest.inverted() @ q @ rest
                bone.location = rest.inverted() @ to_bl(offset)
                bone.keyframe_insert("rotation_quaternion", frame=f)
                if any(offset) or joint == "hips":
                    bone.keyframe_insert("location", frame=f)
        track = rig.animation_data.nla_tracks.new()
        track.name = clip
        track.strips.new(clip, 0, action)
        rig.animation_data.action = None

    bpy.ops.object.select_all(action="DESELECT")
    mesh.select_set(True)
    rig.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format="GLB", use_selection=True, export_yup=True,
                              export_materials="EXPORT", export_texcoords=False, export_skins=True, export_animations=True,
                              export_animation_mode="NLA_TRACKS", export_force_sampling=True, export_optimize_animation_size=True)
    bpy.ops.object.delete()
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    parts.clear()
    skins.clear()


# --- rat ---------------------------------------------------------------------------------------
TAIL = 7                                  # joints
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def rat():
    # Origin at the feet. Joints that move by themselves: hips and chest, head, ears, two per arm and leg, the tail.
    joints = {"root": (None, (0, 0, 0)), "hips": ("root", (0, 0.24, 0.02)), "chest": ("hips", (0, 0.42, 0.01)), "head": ("chest", (0, 0.6, -0.01))}
    for s, x in (("L", -1), ("R", 1)):
        joints["ear." + s] = ("head", (x * 0.17, 0.81, 0.01))
        joints["arm." + s] = ("chest", (x * 0.24, 0.53, -0.02))
        joints["paw." + s] = ("arm." + s, (x * 0.24, 0.42, -0.025))
        joints["leg." + s] = ("hips", (x * 0.11, 0.19, 0.02))
        joints["foot." + s] = ("leg." + s, (x * 0.11, 0.06, 0.02))
    start, step = 0.19, 0.118
    for i in range(TAIL):
        joints[f"tail.{i}"] = (f"tail.{i - 1}" if i else "hips", (0, 0.2, start + i * step))

    def between(low, high, y0, y1):       # belongs to `low` below y0 and to `high` above y1
        def weights(p):
            t = min(1.0, max(0.0, (p[1] - y0) / (y1 - y0)))
            t = t * t * (3 - 2 * t)
            return {low: 1 - t, high: t}
        return weights

    body = between("hips", "chest", 0.24, 0.5)
    weigh(ball((0, 0.38, 0.02), (0.46, 0.5, 0.42), "fur", detail=3), body)
    weigh(ball((0, 0.34, -0.09), (0.34, 0.36, 0.26), "fur_light", detail=3), body)
    weigh(tube([(0, 0.185 + k * 0.0425, 0.01) for k in range(5)], [0.226, 0.231, 0.235, 0.237, 0.237], "overall", 12), body)
    for x in (-0.1, 0.1):
        weigh(box((x, 0.44, -0.185), (0.05, 0.22, 0.04), "overall", (0.22, 0, 0)), body)
        weigh(ball((x, 0.36, -0.215), (0.05, 0.05, 0.03), "mustard"), body)

    # head, the neck at (0, 0.6, -0.01)
    def h(x, y, z):
        return (x, y + 0.6, z - 0.01)
    weigh(ball(h(0, 0.13, -0.02), (0.4, 0.34, 0.36), "fur"), "head")
    weigh(cylinder(h(0, 0.09, -0.24), 0.11, 0.22, "fur_light", (-math.pi / 2, 0, 0), top=0.035, sides=10), "head")
    weigh(ball(h(0, 0.09, -0.36), (0.08, 0.07, 0.06), "pink"), "head")
    for x in (-0.085, 0.085):
        weigh(ball(h(x, 0.18, -0.165), (0.085, 0.1, 0.06), "white"), "head")
        weigh(ball(h(x, 0.18, -0.2), (0.042, 0.052, 0.025), "black"), "head")
    for x in (-0.022, 0.022):
        weigh(box(h(x, 0.015, -0.265), (0.036, 0.07, 0.015), "white"), "head")
    for s, side in (("L", -1), ("R", 1)):
        weigh(ball(h(side * 0.22, 0.27, 0.02), (0.17, 0.19, 0.05), "fur", (0, -side * 0.35, -side * 0.35)), "ear." + s)
        weigh(ball(h(side * 0.22, 0.27, -0.005), (0.11, 0.13, 0.03), "pink", (0, -side * 0.35, -side * 0.35)), "ear." + s)
        for dy in (-0.025, 0.025):
            weigh(rod(h(0, 0.08, -0.29), h(side * 0.27, 0.08 + dy * 2.2, -0.24), 0.004, "black", 4), "head")

        # limbs are hoses that bend at the elbow and the ankle
        x = side * 0.24
        arm = between("paw." + s, "arm." + s, 0.37, 0.47)
        weigh(tube([(x, 0.545 - 0.03 * k, -0.02 - 0.001 * k) for k in range(8)], [0.03, 0.045, 0.046, 0.045, 0.044, 0.043, 0.042, 0.04], "fur"), arm)
        weigh(ball((x, 0.3, -0.035), (0.1, 0.09, 0.1), "pink"), "paw." + s)
        x = side * 0.11
        weigh(tube([(x, 0.21 - 0.028 * k, 0.02) for k in range(6)], [0.05, 0.058, 0.057, 0.055, 0.052, 0.05], "fur"), between("foot." + s, "leg." + s, 0.05, 0.12))
        weigh(ball((x, 0.04, -0.03), (0.13, 0.08, 0.2), "pink"), "foot." + s)

    def tail(p):
        t = min(TAIL - 1.0, max(0.0, (p[2] - start) / step - 0.5))
        i = min(TAIL - 2, int(t))
        return {f"tail.{i}": 1 - (t - i), f"tail.{i + 1}": t - i}
    rings = TAIL * 3 + 1
    weigh(tube([(0, 0.2, start + k * step / 3) for k in range(rings)], [0.036 - 0.026 * k / (rings - 1) for k in range(rings)], "pink", 7), tail)

    # --- clips -------------------------------------------------------------------------------------
    def wave(t, k=1.0, shift=0.0):
        return math.sin((t * k + shift) * math.tau)

    def tail_pose(t, sway, rise=0.0, cycles=1):
        out = {}
        for i in range(TAIL):
            out[f"tail.{i}"] = [(Y, sway * wave(t, cycles, -i * 0.11)), (X, (0.42 if i == 0 else -0.13 if i > 2 else -0.05) - rise * 0.12)]
        return out

    def both(joint, left, right):
        return {joint + ".L": left, joint + ".R": right}

    def out(side, angle):                 # away from the body
        return (Z, side * angle)

    def idle(t):
        breath = wave(t)
        return {"hips": ([(Z, 0.02 * wave(t, 1, 0.2))], (0, 0.004 * breath, 0)), "chest": [(X, 0.02 * breath)],
                "head": [(Y, 0.1 * wave(t, 1, 0.1)), (X, -0.02 * breath)],
                **both("arm", [(X, 0.08 + 0.03 * breath), out(-1, 0.16)], [(X, 0.08 + 0.03 * breath), out(1, 0.16)]),
                **both("paw", [(X, 0.25)], [(X, 0.25)]),
                "ear.L": [(Z, 0.35 * max(0.0, wave(t, 1, 0.6)) ** 24)], **tail_pose(t, 0.16)}

    def stride(leg, arm, elbow, bob, lean, sway):
        def pose(t):
            s, c = wave(t), wave(t, 1, 0.25)
            return {"hips": ([(X, -lean * 0.4), (Y, -sway * s), (Z, 0.06 * s)], (0, bob * abs(s) - bob * 0.3, 0)),
                    "chest": [(X, -lean * 0.6), (Y, sway * 1.8 * s)], "head": [(X, lean * 0.8), (Y, -sway * 0.8 * s)],
                    **both("arm", [(X, arm * s), out(-1, 0.14)], [(X, -arm * s), out(1, 0.14)]),
                    **both("paw", [(X, elbow * (1 + 0.5 * s))], [(X, elbow * (1 - 0.5 * s))]),
                    **both("leg", [(X, -leg * s)], [(X, leg * s)]),
                    # toes up while the leg comes forward, down when it pushes off
                    **both("foot", [(X, 0.5 * leg * c)], [(X, -0.5 * leg * c)]),
                    **both("ear", [(X, lean * 0.7 + 0.1 * c)], [(X, lean * 0.7 - 0.1 * c)]), **tail_pose(t, 0.22 + sway, lean)}
        return pose

    def air(t):
        s = wave(t)
        return {"chest": [(X, 0.1)], "head": [(X, 0.1)], **both("arm", [(X, 2.3 + 0.25 * s), out(-1, 0.5)], [(X, 2.3 - 0.25 * s), out(1, 0.5)]),
                **both("paw", [(X, 0.3)], [(X, 0.3)]), **both("leg", [(X, 0.65 + 0.2 * s)], [(X, 0.25 - 0.2 * s)]),
                **both("foot", [(X, -0.4)], [(X, -0.4)]), **both("ear", [(X, -0.4)], [(X, -0.4)]), **tail_pose(t, 0.15, 1.6)}

    def carry(t):
        s = 0.03 * wave(t)
        return {"chest": [(X, 0.06 + s * 0.5)], **both("arm", [(X, 1.3 + s), out(-1, 0.02)], [(X, 1.3 + s), out(1, 0.02)]), **both("paw", [(X, 0.3)], [(X, 0.3)])}

    def work(t):                          # typing, turning a valve
        s = wave(t)
        return {"chest": [(X, -0.08), (Y, 0.05 * s)], **both("arm", [(X, 1.0 + 0.22 * s), out(-1, 0.05)], [(X, 1.0 - 0.22 * s), out(1, 0.05)]),
                **both("paw", [(X, 0.45 - 0.3 * s)], [(X, 0.45 + 0.3 * s)])}

    def sit(t):
        s = wave(t)
        return {"chest": [(X, 0.02 * s)], **both("arm", [(X, 1.25), out(-1, 0.05)], [(X, 1.25), out(1, 0.05)]), **both("paw", [(X, 0.3)], [(X, 0.3)]),
                **both("leg", [(X, 1.4), out(-1, 0.12)], [(X, 1.4), out(1, 0.12)]), **tail_pose(t, 0.1, 1.0)}

    def lie(t):                           # flat on the back; the game lays the root down
        s = wave(t)
        return {"head": [(Z, 0.2)], **both("arm", [(X, 0.5), out(-1, 1.1)], [(X, 0.2), out(1, 1.5)]), **both("paw", [(X, 0.5 + 0.1 * s)], [(X, 0.3)]),
                **both("leg", [(X, 0.5), out(-1, 0.35)], [(X, 0.15 + 0.06 * s), out(1, 0.3)]), **tail_pose(t, 0.12, -0.6)}

    def cheer(t):
        s, up = wave(t), abs(wave(t))
        return {"hips": ([], (0, 0.13 * up, 0)), "chest": [(X, 0.12), (Z, 0.06 * s)], "head": [(X, 0.2), (Z, 0.12 * s)],
                **both("arm", [(X, 2.7), out(-1, 0.35 + 0.25 * s)], [(X, 2.7), out(1, 0.35 - 0.25 * s)]), **both("paw", [(X, 0.2)], [(X, 0.2)]),
                **both("leg", [(X, 0.35 * up)], [(X, 0.35 * up)]), **both("foot", [(X, -0.4 * up)], [(X, -0.4 * up)]), **tail_pose(t, 0.35, 0.8)}

    export_skinned("rat", joints, {
        "idle": (3.2, idle), "walk": (0.8, stride(0.7, 0.55, 0.35, 0.035, 0.08, 0.08)), "run": (0.6, stride(1.05, 1.0, 0.95, 0.06, 0.4, 0.13)),
        "air": (0.8, air), "carry": (1.6, carry), "work": (0.4, work), "sit": (2.4, sit), "lie": (2.4, lie), "cheer": (0.8, cheer)})

    # hard hat, origin at the neck; white so the player colour can tint it. It rides on the head joint.
    ball((0, 0.3, 0.0), (0.36, 0.26, 0.36), "white")
    cylinder((0, 0.29, -0.01), 0.23, 0.03, "white", sides=14)
    box((0, 0.42, 0.0), (0.05, 0.04, 0.3), "white")
    ball((0, 0.36, -0.175), (0.07, 0.065, 0.03), "onion")
    cylinder((0, 0.4, -0.175), 0.012, 0.03, "onion_dark", top=0.0, sides=6)
    export("rat_hat")

    # arm for the rat's own view, origin at the shoulder, hanging down; stretched to whatever it holds
    rod((0, 0, 0), (0, -0.2, -0.01), 0.045, "fur")
    ball((0, -0.23, -0.015), (0.1, 0.09, 0.1), "pink")
    export("rat_arm")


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
        p = tuple(k * 0.8 for k in p)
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
    rod((0, 0, 0.12), (0, -0.035, -0.06), 0.018, "metal_dark")
    cylinder((0, -0.04, -0.1), 0.17, 0.025, "metal", (0, 0, 0), sides=3)
    ball((0, -0.015, -0.1), (0.14, 0.05, 0.12), "mortar", detail=1)
    export("trowel")


# --- panels, origin at the centre; openings match game/sim/shapes.cpp ---------------------------
def seams(x0, x1, y0, y1, t):
    for z in (-t / 2 - 0.004, t / 2 + 0.004):
        for y in (y0 + 0.06, y1 - 0.06):
            box(((x0 + x1) / 2, y, z), (x1 - x0 - 0.08, 0.025, 0.006), "concrete_dark")


def panels():
    # Single ones, and wide ones over two slots (ASM-10): the same twice, with the corner between them filled.
    h, t, pitch = 2.0, 0.24, 2.64

    def wall(x, w=2.4):
        box((x, 0, 0), (w, h, t), "concrete")
        seams(x - w / 2, x + w / 2, -1.0, 1.0, t)
        for dx in (-w / 2 + 0.4, w / 2 - 0.4):
            for z in (-0.125, 0.125):
                ball((x + dx, 0.72, z), (0.09, 0.09, 0.03), "metal_dark")

    def door(at):                         # opening 1.0 x 1.55
        for x in (-0.85, 0.85):
            box((at + x, 0, 0), (0.7, h, t), "concrete")
        box((at, 0.775, 0), (1.0, 0.45, t), "concrete")
        for x in (-0.47, 0.47):
            box((at + x, -0.225, 0), (0.06, 1.55, t + 0.04), "wood")
        box((at, 0.52, 0), (1.0, 0.06, t + 0.04), "wood")
        seams(at - 1.2, at + 1.2, 0.55, 1.0, t)

    def window(at):                       # opening 1.1 x 0.8, sill 0.7 above the bottom
        for x in (-0.875, 0.875):
            box((at + x, 0, 0), (0.65, h, t), "concrete")
        box((at, -0.65, 0), (1.1, 0.7, t), "concrete")
        box((at, 0.75, 0), (1.1, 0.5, t), "concrete")
        for x in (-0.53, 0.53):
            box((at + x, 0.1, 0), (0.05, 0.8, t * 0.6), "white")
        for y in (-0.275, 0.475):
            box((at, y, 0), (1.1, 0.05, t * 0.6), "white")
        box((at, 0.1, 0), (0.04, 0.8, t * 0.4), "white")
        box((at, -0.32, 0), (1.2, 0.05, t + 0.1), "white")
        seams(at - 1.2, at + 1.2, -1.0, 1.0, t)

    for name, part in (("door", door), ("window", window)):
        part(0)
        export("panel_" + name)
        part(-pitch / 2)
        part(pitch / 2)
        box((0, 0, 0), (t, h, t), "concrete_dark")
        export("panel_" + name + "2")
    wall(0)
    export("panel_wall")
    wall(0, pitch + 2.4)
    export("panel_wall2")

    box((0, 0, 0), (2 * pitch, 0.2, pitch), "concrete")
    for z in (-0.66, 0.0, 0.66):
        box((0, 0.103, z), (2 * pitch - 0.14, 0.008, 0.03), "concrete_dark")
    for x in (-2.3, 0.0, 2.3):
        for z in (-1.0, 1.0):
            ball((x, 0.1, z), (0.12, 0.05, 0.12), "metal_dark")
    export("panel_slab2")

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
def yard_sources():
    for z in (-0.5, 0.0, 0.5):
        box((0, 0.06, z), (1.5, 0.13, 0.22), "wood")
    for x in (-0.6, -0.2, 0.2, 0.6):
        box((x, 0.14, 0), (0.28, 0.05, 1.3), "wood")
    for layer in range(3):
        for i in range(2 if layer < 2 else 1):
            x = (i - 0.5) * 0.58 if layer < 2 else 0.0
            turn = (0, random.uniform(-0.05, 0.05), 0)
            box((x, 0.29 + layer * 0.26, 0.0), (0.57, 0.27, 0.9), "paper", turn)
            box((x, 0.29 + layer * 0.26, 0.0), (0.18, 0.276, 0.91), "red", turn)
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
        rod((-0.85, 0.6 + (i % 2) * 0.01, z), (0.85, 0.6 + (i % 2) * 0.01, z), 0.026, "rust", 6)
    export("rebar_rack")

    cylinder((0, 0.02, -0.25), 0.55, 0.04, "water", sides=10)
    rod((0, 0, 0.1), (0, 1.15, 0.1), 0.07, "metal")
    rod((0, 1.05, 0.1), (0, 1.05, -0.25), 0.055, "metal")
    rod((0, 1.05, -0.25), (0, 0.92, -0.25), 0.055, "metal")
    cylinder((0, 1.17, 0.1), 0.13, 0.06, "red", sides=8)
    export("tap")

    # tool rack: hangs on the container at z = 0, front to -Z. Hooks and shelf match hook_at and bucket_spot (rules.cpp).
    for x in (-0.92, 0.92):
        box((x, 0.79, -0.03), (0.07, 1.5, 0.06), "bark")
    for y in (0.87, 1.02, 1.17, 1.32, 1.47):
        box((0, y, -0.055), (1.86, 0.14, 0.04), "wood")
    for x in (-0.35, 0.35):
        for s in (-1, 1):                            # two pegs carry the handle, the neck hangs between them
            rod((x + s * 0.034, 1.235, -0.05), (x + s * 0.034, 1.245, -0.2), 0.013, "metal_dark", 6)
            ball((x + s * 0.034, 1.25, -0.2), (0.04, 0.045, 0.04), "metal_dark", detail=1)
    box((0, 1.6, -0.05), (0.5, 0.14, 0.05), "mustard")
    ball((0, 1.6, -0.08), (0.11, 0.12, 0.04), "onion_dark", detail=1)
    for z in (-0.14, -0.3, -0.46):                   # shelf, top at 0.22
        box((0, 0.195, z), (1.86, 0.05, 0.15), "wood")
    box((0, 0.24, -0.555), (1.9, 0.1, 0.04), "bark")
    for x in (-0.92, 0.92):
        box((x, 0.14, -0.3), (0.07, 0.08, 0.54), "bark")
        box((x, 0.03, -0.51), (0.07, 0.28, 0.07), "bark")
        rod((x, 0.24, -0.52), (x, 0.8, -0.04), 0.018, "metal_dark", 6)
    export("tool_rack")


def mold_and_crane():
    # Molds on casters; origin on the ground, tray floor at 0.22. Boxes in prop_shape(Kind::Mold, Kind::MoldWide).
    for name, l in (("mold", 1.42), ("mold2", 2.74)):               # l: half the length, along Z
        box((0, 0.13, 0), (2.84, 0.18, 2 * l), "metal_dark")
        for s in (-1.37, 1.37):
            box((s, 0.3, 0), (0.1, 0.2, 2 * l), "metal")
            end = math.copysign(l - 0.05, s)
            box((0, 0.3, end), (2.66, 0.2, 0.1), "metal")
            for k in (-0.95, 0.0, 0.95):
                box((s * 1.03, 0.27, k * l / 1.42), (0.09, 0.24, 0.16), "mustard")
                box((k, 0.27, end + s * 0.03), (0.16, 0.24, 0.09), "mustard")
        for x in (-1.2, 1.2):
            for z in (-1, 0, 1) if l > 2 else (-1, 1):
                cylinder((x * 0.8, 0.11, z * l), 0.11, 0.1, "rubber", (0, 0, math.pi / 2), sides=12)
                if z:
                    ball((x * 1.1, 0.4, z * (l - 0.1)), (0.13, 0.13, 0.13), "red", detail=1)      # lifting eyes
        if l > 2:                                                    # the seam between the two halves
            box((0, 0.225, 0), (2.64, 0.012, 0.05), "mustard")
        # console on the side: lever socket and a small steam boiler
        box((-1.6, 0.17, 0), (0.42, 0.24, 1.6), "mustard")
        cylinder((-1.6, 0.31, -0.45), 0.11, 0.08, "metal_dark", sides=10)
        cylinder((-1.6, 0.53, 0.45), 0.15, 0.5, "metal", sides=12)
        ball((-1.6, 0.78, 0.45), (0.3, 0.16, 0.3), "metal")
        rod((-1.6, 0.6, 0.45), (-1.33, 0.36, 0.45), 0.045, "metal_dark")
        box((-1.6, 0.52, 0.29), (0.14, 0.14, 0.03), "white")
        export(name)

    rod((0, 0, 0), (0, 0.55, 0), 0.035, "metal_dark")
    ball((0, 0.58, 0), (0.16, 0.16, 0.16), "red")
    export("lever")

    for i in range(5):
        rod((-1.05 + i * 0.525, 0, -1.3), (-1.05 + i * 0.525, 0, 1.3), 0.025, "rust", 6)
        rod((-1.3, 0.02, -1.05 + i * 0.525), (1.3, 0.02, -1.05 + i * 0.525), 0.025, "rust", 6)
    export("rebar_grid")

    box((0, 0, 0), (1.0, 1.0, 1.0), "concrete_wet", bevel=False)
    export("concrete_fill")

    for i in range(10):
        a, b = i * math.tau / 10, (i + 1) * math.tau / 10
        rod((math.cos(a) * 0.17, 0.08, math.sin(a) * 0.17), (math.cos(b) * 0.17, 0.08, math.sin(b) * 0.17), 0.03, "red", 6)
    for i in range(2):
        a = i * math.pi / 2
        rod((math.cos(a) * 0.17, 0.08, math.sin(a) * 0.17), (-math.cos(a) * 0.17, 0.08, -math.sin(a) * 0.17), 0.02, "red", 6)
    rod((0, -0.08, 0), (0, 0.1, 0), 0.03, "metal_dark", 6)
    export("valve_wheel")

    # cable: unit length downwards from the origin (stretched at run time)
    rod((0, 0, 0), (0, -1, 0), 0.025, "black", 6)
    export("crane_cable")

    box((0, 0.1, 0), (0.3, 0.2, 0.3), "mustard")
    for i in range(6):
        a, b = math.pi * (0.1 + i * 0.28), math.pi * (0.1 + (i + 1) * 0.28)
        rod((math.sin(a) * 0.13, -0.12 + math.cos(a) * 0.13, 0), (math.sin(b) * 0.13, -0.12 + math.cos(b) * 0.13, 0),
            0.04, "metal_dark", 6)
    export("crane_hook")


def scenery():
    box((0, 0.1, 0), (7.2, 0.2, 4.2), "concrete_dark")
    for x in (-3.6, 3.6):
        for z in (-2.1, 2.1):
            box((x, 0.13, z), (0.28, 0.26, 0.28), "mustard")
    export("foundation")

    # construction site fence: a wire panel in a tube frame on heavy rubber feet, 2.5 m from post to post.
    # Neighbours share posts and feet; everything reaches into the ground because the land is not flat.
    for _ in range(5):
        random.uniform(0, 1)                         # keeps the dice of the models below as they were
    for x in (-1.25, 1.25):
        rod((x, -0.4, 0), (x, 1.72, 0), 0.028, "zinc", 8)
        box((x, -0.06, 0), (0.24, 0.4, 0.72), "rubber")
        box((x, 0.15, 0), (0.18, 0.05, 0.5), "rubber")
        box((x, 1.42, 0), (0.09, 0.07, 0.09), "metal_dark")              # clamp between two panels
    for y in (0.2, 1.7):
        rod((-1.25, y, 0), (1.25, y, 0), 0.024, "zinc", 8)
    for i in range(1, 16):
        x = -1.25 + i * 2.5 / 16
        rod((x, 0.2, 0), (x, 1.7, 0), 0.011, "zinc", 4)
    for i in range(1, 6):
        rod((-1.25, 0.2 + i * 0.25, 0.012), (1.25, 0.2 + i * 0.25, 0.012), 0.012, "zinc", 4)
    box((-0.82, 1.45, -0.02), (0.56, 0.26, 0.03), "orange")
    box((-0.75, 1.45, -0.037), (0.34, 0.16, 0.012), "white", bevel=False)
    ball((-0.99, 1.45, -0.037), (0.13, 0.15, 0.03), "onion", detail=1)
    export("fence")

    # debris container (scrap_bin): 3.3 m long, low gate at -X, sloping end at +X. sim.cpp in_container knows its inside.
    side = ((-1.55, 0.06), (1.05, 0.06), (1.75, 1.3), (-0.95, 1.3), (-1.55, 0.75))
    for z in (-0.86, 0.86):
        s = 1 if z > 0 else -1
        plate(side, z, 0.05, "orange")
        plate([(x * 0.985, y * 0.985 + 0.01) for x, y in side], z - s * 0.035, 0.03, "rust")    # worn inside
        for p, q in zip(side, side[1:] + side[:1]):
            rod((*p, z), (*q, z), 0.045, "orange", 6)
        box((0.0, 0.62, z + s * 0.08), (2.65, 0.05, 0.16), "orange")                            # ledge with ribs above it
        for x in (-0.75, 0.05, 0.85):
            box((x, 0.96, z + s * 0.06), (0.09, 0.68, 0.1), "orange")
        for x in (-0.35, 0.45):                                                                  # pins for the chains
            cylinder((x, 1.02, z + s * 0.09), 0.05, 0.16, "metal_dark", (math.pi / 2, 0, 0), sides=10)
        box((-0.35, 0.82, z + s * 0.03), (0.3, 0.18, 0.03), "white", bevel=False)
        ball((-0.35, 0.82, z + s * 0.05), (0.13, 0.14, 0.04), "onion", detail=1)
        rod((-1.55, 0.7, z), (-1.3, 0.66, z + s * 0.1), 0.025, "metal_dark", 6)                 # gate latch
        rod((-1.3, 0.66, z + s * 0.1), (-1.02, 0.66, z + s * 0.05), 0.025, "metal_dark", 6)
    box((-0.25, 0.06, 0), (2.65, 0.08, 1.7), "rust")
    slope = math.atan2(0.7, 1.24)
    box((1.4, 0.68, 0), (0.06, 1.42, 1.7), "orange", (0, 0, -slope))
    box((1.365, 0.69, 0), (0.03, 1.36, 1.64), "rust", (0, 0, -slope))
    rod((1.75, 1.3, -0.86), (1.75, 1.3, 0.86), 0.045, "orange", 6)
    box((-1.55, 0.41, 0), (0.06, 0.7, 1.68), "orange")
    box((-1.515, 0.41, 0), (0.03, 0.64, 1.6), "rust")
    for y in (0.12, 0.75):
        rod((-1.56, y, -0.86), (-1.56, y, 0.86), 0.045, "orange", 6)
    for z in (-0.45, 0.45):
        box((-1.6, 0.42, z), (0.07, 0.62, 0.08), "orange")
    rubble = random.Random(11)
    for _ in range(26):
        x, z, k = rubble.uniform(-1.3, 0.95), rubble.uniform(-0.65, 0.65), rubble.uniform(0.2, 0.36)
        ball((x, 0.13, z), (k, k * 0.8, k), rubble.choice(("gravel", "gravel2", "concrete", "concrete_dark")), detail=1)
    box((0.35, 0.24, 0.2), (0.9, 0.1, 0.5), "concrete", (0.15, 0.5, 0.2))
    box((-0.6, 0.25, -0.25), (0.7, 0.1, 0.4), "concrete_dark", (-0.2, -0.4, -0.15))
    rod((-0.5, 0.15, 0.4), (0.8, 0.4, -0.35), 0.03, "rust", 6)
    export("scrap_bin")

    rod((0, -0.5, 0), (0, 3.2, 0), 0.06, "metal_dark")
    box((0, 0.05, 0), (0.4, 0.2, 0.4), "concrete_dark")
    ball((0, 3.22, 0), (0.18, 0.18, 0.18), "mustard")
    box((0.62, 2.55, 0), (1.2, 1.2, 0.05), "red")
    box((0.62, 1.9, 0), (1.15, 0.12, 0.055), "mustard")
    onion((0.62, 2.55, -0.06), 0.55)
    export("banner")

    for _ in range(3):
        random.uniform(0, 1)                         # keeps the dice of the models below as they were

    # a finished five storey block for the horizon
    box((0, 3.75, 0), (12, 8.5, 3), "concrete", bevel=False)
    box((0, 8.12, 0), (12.3, 0.24, 3.3), "concrete_dark", bevel=False)
    for floor in range(5):
        y = 0.95 + floor * 1.55
        for i in range(7):
            x = -4.8 + i * 1.6
            if floor == 0 and i % 3 == 1:
                box((x, 0.55, -1.52), (0.7, 1.1, 0.05), "wood", bevel=False)
                continue
            box((x, y, -1.52), (0.75, 0.7, 0.05), "white", bevel=False)
            box((x, y, -1.55), (0.63, 0.58, 0.03), "mustard" if random.random() < 0.15 else "glass", bevel=False)
            if (i + floor) % 4 == 2:
                box((x, y - 0.45, -1.7), (1.0, 0.3, 0.35), "red" if i % 2 else "blue", bevel=False)
        box((0, y - 0.7, -1.51), (12.0, 0.04, 0.02), "concrete_dark", bevel=False)
    for x in (-3.2, 0.0, 3.2):
        box((x, 4.0, -1.51), (0.04, 8.0, 0.02), "concrete_dark", bevel=False)
    for x in (-3.2, 3.2):
        box((x, 8.4, 0.4), (0.8, 0.5, 0.8), "concrete_dark", bevel=False)
        rod((x, 8.6, 0.4), (x, 9.8, 0.4), 0.03, "metal_dark", 5)
        for y in (9.4, 9.65):
            rod((x - 0.4, y, 0.4), (x + 0.4, y, 0.4), 0.02, "metal_dark", 4)
    export("block")


# --- vehicles, origin on the ground between the wheels, facing -Z -------------------------------
def lamps(xs, y, z, r=0.1):
    for x in xs:
        cylinder((x, y, z), r * 1.25, 0.08, "metal_dark", (math.pi / 2, 0, 0), sides=12)
        cylinder((x, y, z - 0.04), r, 0.05, "lamp", (math.pi / 2, 0, 0), sides=12)


def seat(x, y, z):
    box((x, y, z), (0.5, 0.18, 0.48), "black")
    box((x, y + 0.27, z + 0.22), (0.5, 0.46, 0.12), "black")


def wheel_and_column(x, y, z, floor):
    rod((x, floor, z - 0.18), (x, y, z), 0.028, "metal_dark", 6)
    cylinder((x, y, z), 0.18, 0.035, "black", (0.6, 0, 0), sides=12)


def cab(color, roof=True):
    """Forward control cab on the frame: open between the pillars so the driver can be seen."""
    box((0, 0.99, -1.9), (1.72, 0.12, 1.24), "metal_dark")
    box((0, 1.22, -2.47), (1.74, 0.56, 0.1), color)
    box((0, 1.24, -1.3), (1.74, 0.6, 0.1), color)
    for x in (-0.83, 0.83):
        box((x, 1.2, -1.9), (0.08, 0.52, 1.2), color)
        for z in (-2.46, -1.32):
            rod((x, 1.3, z), (x, 2.42, z), 0.04, color, 6)
        rod((x, 2.4, -2.46), (x, 2.4, -1.32), 0.04, color, 6)
        rod((x, 1.5, -2.44), (x * 1.22, 1.62, -2.5), 0.015, "metal_dark", 5)
        box((x * 1.24, 1.72, -2.5), (0.12, 0.26, 0.04), "metal_dark")
        # wheel arch and step
        box((x * 1.08, 0.98, -1.75), (0.3, 0.07, 1.1), "metal_dark")
        box((x, 0.6, -1.08), (0.24, 0.06, 0.3), "metal_dark")
        rod((x, 0.6, -1.08), (x, 0.99, -1.32), 0.03, "metal_dark", 5)
    for z in (-2.46, -1.32):
        rod((-0.83, 2.4, z), (0.83, 2.4, z), 0.04, color, 6)
    if roof:
        box((0, 2.44, -1.89), (1.82, 0.1, 1.32), color)
        box((0, 2.52, -1.7), (0.5, 0.1, 0.2), "mustard")
    for x in (-0.4, 0.4):
        seat(x, 1.12, -1.65)
    wheel_and_column(-0.4, 1.46, -2.2, 1.02)
    lamps((-0.62, 0.62), 1.14, -2.54)
    onion((0, 1.24, -2.54), 0.28)
    box((0, 0.82, -2.56), (1.85, 0.2, 0.16), "metal_dark")
    for x in (-0.45, 0.45):
        box((x, 0.85, -2.4), (0.2, 0.2, 0.3), "metal_dark")


def chassis(front=-2.45, back=2.45, half=0.45, y=0.8, axles=(-1.75, 0.95, 1.9), r=0.42):
    for x in (-half, half):
        box((x, y, (front + back) / 2), (0.2, 0.24, back - front), "metal_dark")
    for k in range(5):
        z = front + 0.15 + k * (back - front - 0.3) / 4
        box((0, y, z), (half * 2, 0.14, 0.14), "metal_dark")
    for z in axles:                                  # springs the axles sit in
        for x in (-half, half):
            box((x, y - 0.16, z), (0.12, 0.22, 0.5), "black")


def vehicles():
    # cement truck
    chassis()
    cab("blue")
    for x in (-0.85, 0.85):
        box((x, 0.97, 1.42), (0.34, 0.06, 2.1), "metal_dark")           # fender over the rear axles
        box((x * 0.76, 0.94, 1.42), (0.3, 0.06, 0.4), "metal_dark")
    box((0, 1.12, -0.62), (0.9, 0.5, 0.5), "metal_dark")                 # drum motor
    rod((0, 1.3, -0.5), (0, 1.38, -0.28), 0.12, "metal")
    for x in (-0.38, 0.38):
        rod((x, 0.85, 1.15), (x, 1.28, 1.15), 0.08, "metal_dark", 6)     # cradle under the drum
        cylinder((x, 1.28, 1.15), 0.13, 0.2, "black", (math.pi / 2, 0, 0), sides=10)
        rod((x, 0.85, 2.3), (x * 0.78, 1.98, 2.25), 0.045, "metal_dark", 6)
    box((0, 0.86, 1.15), (0.9, 0.12, 0.2), "metal_dark")
    cylinder((0, 2.06, 2.2), 0.24, 0.36, "metal", top=0.55, sides=12)
    box((0, 0.84, 2.44), (0.96, 0.16, 0.14), "metal_dark")
    box((0, 1.05, 2.5), (0.26, 0.5, 0.2), "metal_dark")                  # chute bearing
    cylinder((-0.72, 1.05, -0.95), 0.05, 0.3, "metal_dark", sides=8)
    rod((-0.72, 0.95, -1.05), (-0.72, 2.3, -1.12), 0.05, "metal", 8)     # exhaust
    rod((-0.72, 0.95, -1.05), (-0.45, 0.85, -1.05), 0.05, "metal", 8)
    export("truck_body")

    # drum: origin at its middle, turning axis along +Y (towards the hopper)
    cylinder((0, -0.62, 0), 0.24, 0.5, "mustard", top=0.62, sides=16)
    cylinder((0, -0.12, 0), 0.62, 0.52, "mustard", sides=16)
    cylinder((0, 0.6, 0), 0.62, 0.94, "mustard", top=0.3, sides=16)
    cylinder((0, 1.08, 0), 0.32, 0.08, "metal_dark", sides=16)
    cylinder((0, 1.12, 0), 0.22, 0.06, "black", sides=16)
    cylinder((0, -0.12, 0), 0.645, 0.1, "metal_dark", sides=16)
    for i in range(4):
        a = i * math.tau / 4
        box((math.cos(a) * 0.6, -0.12, math.sin(a) * 0.6), (0.12, 0.5, 0.2), "red", (0, -a, 0))
        b = a + 0.5
        box((math.cos(b) * 0.47, 0.55, math.sin(b) * 0.47), (0.08, 0.6, 0.16), "red", (0, -b, 0.33))
    export("truck_drum")

    # chute: origin at its bearing, pours towards +Z, tip at (0, -0.4, 1.9)
    cylinder((0, 0.0, 0), 0.16, 0.16, "black", sides=12)
    box((0, -0.2, 0.95), (0.44, 0.05, 2.0), "metal", (0.2, 0, 0))
    for x in (-0.22, 0.22):
        box((x, -0.12, 0.95), (0.05, 0.2, 2.0), "metal", (0.2, 0, 0))
    box((0, -0.02, 0.05), (0.3, 0.12, 0.3), "metal_dark")
    export("truck_chute")

    # mobile crane
    chassis()
    cab("mustard", roof=False)
    box((0, 0.98, 0.9), (1.7, 0.14, 2.9), "metal_dark")
    cylinder((0, 1.08, 1.3), 0.62, 0.14, "black", sides=18)
    for x in (-1.0, 1.0):
        for z in (-0.42, 2.25):
            box((x * 0.8, 0.86, z), (0.7, 0.14, 0.18), "mustard")
            rod((x * 1.1, 0.86, z), (x * 1.1, 0.3, z), 0.05, "metal", 6)
            cylinder((x * 1.1, 0.28, z), 0.15, 0.06, "metal_dark", sides=10)
    export("crane_body")

    # turns with the boom; origin on the ground under the boom pivot (y 1.9)
    cylinder((0, 1.16, 0), 0.58, 0.14, "metal_dark", sides=18)
    box((0, 1.42, 0.3), (1.2, 0.46, 1.2), "mustard")
    box((0, 1.5, 0.98), (1.4, 0.7, 0.36), "concrete_dark")
    for x in (-0.27, 0.27):
        box((x, 1.82, 0), (0.12, 0.5, 0.5), "mustard")
        cylinder((x, 1.9, 0), 0.13, 0.16, "metal_dark", (0, 0, math.pi / 2), sides=10)
    cylinder((0, 1.7, 0.62), 0.16, 0.8, "black", (0, 0, math.pi / 2), sides=12)   # winch
    onion((0.0, 1.55, 1.17), 0.3)
    export("crane_house")

    box((0, 0, -1.9), (0.38, 0.42, 4.7), "mustard")
    for k in range(5):
        box((0, 0, -0.6 - k * 0.8), (0.395, 0.3, 0.14), "black", bevel=False)
    box((0, 0, -4.22), (0.42, 0.46, 0.12), "metal_dark")
    export("boom_outer")
    # origin at the tip, runs back along +Z
    box((0, 0, 2.5), (0.26, 0.3, 5.0), "red")
    box((0, -0.02, 0.02), (0.3, 0.3, 0.3), "metal_dark")
    cylinder((0, -0.06, -0.08), 0.19, 0.16, "black", (0, 0, math.pi / 2), sides=12)
    export("boom_inner")

    # cargo truck: long bonnet, small cab, stake bed
    chassis(front=-3.35, back=3.5, half=0.5, y=0.86, axles=(-2.7, 1.5, 2.65), r=0.5)
    box((0, 1.2, -2.72), (1.24, 0.6, 1.3), "olive")                      # engine bay
    box((0, 1.55, -2.7), (1.16, 0.2, 1.26), "olive", (-0.05, 0, 0))
    box((0, 1.66, -2.62), (0.7, 0.1, 1.1), "olive", (-0.06, 0, 0))
    for k in range(7):
        box((-0.42 + k * 0.14, 1.28, -3.38), (0.06, 0.42, 0.04), "olive_dark", bevel=False)
    for x in (-0.625, 0.625):
        for k in range(3):
            box((x, 1.32 + k * 0.06, -2.3), (0.02, 0.03, 0.3), "olive_dark", bevel=False)
    onion((0, 1.6, -3.38), 0.2)
    box((0, 0.9, -3.5), (2.3, 0.24, 0.16), "metal_dark")                 # bumper with a coil of rope
    for x in (-0.5, 0.5):
        box((x, 0.88, -3.38), (0.2, 0.2, 0.2), "metal_dark")
    for k in range(3):
        cylinder((0.0, 1.04 + k * 0.045, -3.5), 0.13 + 0.01 * k, 0.05, "paper", (0, k, 0), sides=10)
    for x in (-1, 1):
        # swept front fenders joined to the bonnet, carrying the lamps
        box((x * 0.96, 1.2, -2.72), (0.78, 0.09, 0.86), "olive")
        box((x * 0.96, 1.03, -3.22), (0.78, 0.09, 0.42), "olive", (0.95, 0, 0))
        box((x * 0.96, 1.0, -2.2), (0.78, 0.09, 0.5), "olive", (-0.95, 0, 0))
        cylinder((x * 0.88, 1.24, -3.14), 0.15, 0.22, "olive", (math.pi / 2, 0, 0), sides=12)
        cylinder((x * 0.88, 1.24, -3.26), 0.12, 0.05, "lamp", (math.pi / 2, 0, 0), sides=12)
        box((x * 1.18, 1.2, -3.0), (0.1, 0.1, 0.1), "orange")
        box((x * 0.96, 0.68, -1.5), (0.4, 0.06, 1.0), "metal_dark")      # running board
        rod((x * 0.96, 0.68, -1.2), (x * 0.5, 0.86, -1.2), 0.04, "metal_dark", 6)
        rod((x * 0.96, 0.68, -1.8), (x * 0.5, 0.86, -1.8), 0.04, "metal_dark", 6)
    # cab
    box((0, 1.0, -1.5), (1.9, 0.14, 1.2), "olive_dark")
    box((0, 1.34, -2.07), (1.9, 0.66, 0.1), "olive")
    box((0, 1.72, -0.94), (1.9, 1.5, 0.1), "olive")
    for x in (-0.92, 0.92):
        box((x, 1.32, -1.5), (0.09, 0.62, 1.2), "olive")
        box((x * 1.06, 1.45, -1.2), (0.03, 0.04, 0.16), "metal")
        rod((x, 1.6, -2.07), (x, 2.44, -1.94), 0.045, "olive", 6)
        rod((x, 1.6, -0.96), (x, 2.44, -0.96), 0.045, "olive", 6)
        rod((x, 1.55, -2.0), (x * 1.3, 1.75, -2.1), 0.018, "metal_dark", 5)
        box((x * 1.33, 1.88, -2.1), (0.16, 0.32, 0.05), "metal_dark")
    rod((0, 1.6, -2.07), (0, 2.44, -1.94), 0.025, "olive", 6)
    box((0, 2.46, -1.5), (1.98, 0.13, 1.24), "olive")
    box((0, 2.42, -2.14), (1.9, 0.06, 0.22), "olive_dark", (0.25, 0, 0))
    for x in (-0.6, 0.6):                                                # roof rack
        for z in (-1.85, -1.15):
            rod((x, 2.5, z), (x, 2.72, z), 0.025, "olive_dark", 5)
        rod((x, 2.72, -1.9), (x, 2.72, -1.1), 0.028, "olive_dark", 5)
    for k in range(5):
        rod((-0.62, 2.72, -1.86 + k * 0.18), (0.62, 2.72, -1.86 + k * 0.18), 0.022, "olive_dark", 5)
    for x in (-0.45, 0.45):
        seat(x, 1.16, -1.25)
    wheel_and_column(-0.45, 1.6, -1.78, 1.04)
    # behind the cab: tank and cans
    cylinder((-0.78, 0.82, -0.35), 0.2, 0.8, "black", (math.pi / 2, 0, 0), sides=12)
    box((0.78, 0.84, -0.35), (0.36, 0.4, 0.7), "olive_dark")
    # bed: floor top at 1.15, inside 3.04 wide
    for z in (-0.3, 0.8, 1.95, 3.1):
        box((0, 1.0, z), (2.9, 0.14, 0.16), "olive_dark")
    box((0, 1.1, 1.45), (3.2, 0.1, 4.1), "wood")
    for k in range(9):
        box((-1.4 + k * 0.35, 1.152, 1.45), (0.015, 0.006, 4.0), "bark", bevel=False)
    for x in (-1.56, 1.56):
        box((x, 1.24, 1.45), (0.08, 0.2, 4.1), "olive")
        for y in (1.45, 1.66):
            box((x, y, 1.45), (0.06, 0.13, 4.1), "olive")
        for k in range(5):
            box((x * 1.02, 1.42, -0.5 + k * 0.97), (0.07, 0.62, 0.1), "olive_dark")
    for y in (1.26, 1.5, 1.74, 1.94):
        box((0, y, -0.56), (3.16, 0.15, 0.07), "olive")
    for x in (-1.5, -0.5, 0.5, 1.5):
        box((x, 1.55, -0.56), (0.1, 0.9, 0.1), "olive_dark")
    box((0, 1.24, 3.46), (3.06, 0.22, 0.08), "olive")
    box((0, 0.6, 3.62), (1.4, 0.09, 0.32), "metal_dark")
    for x in (-0.5, 0.5):
        rod((x, 0.6, 3.6), (x, 0.9, 3.44), 0.04, "metal_dark", 6)
    for x in (-1.0, 1.0):
        box((x, 1.02, 3.44), (0.26, 0.1, 0.06), "red")
        for z in (1.5, 2.65):
            box((x * 1.3, 0.78, z + 0.55), (0.3, 0.4, 0.03), "rubber")
            rod((x * 1.3, 0.9, z + 0.55), (x * 1.3, 1.08, z + 0.5), 0.02, "metal_dark", 5)
    export("cargo_body")

    # excavator
    for x in (-0.8, 0.8):
        box((x, 0.36, 0), (0.36, 0.54, 2.2), "rubber")
        for z in (-1.1, 1.1):
            cylinder((x, 0.36, z), 0.27, 0.36, "rubber", (0, 0, math.pi / 2), sides=14)
            cylinder((x, 0.36, z), 0.16, 0.42, "metal", (0, 0, math.pi / 2), sides=10)
        for z in (-0.66, -0.22, 0.22, 0.66):
            cylinder((x, 0.3, z), 0.16, 0.42, "metal", (0, 0, math.pi / 2), sides=10)
        for k in range(9):
            box((x, 0.64, -1.0 + k * 0.25), (0.38, 0.05, 0.1), "black", bevel=False)
    box((0, 0.46, 0), (1.4, 0.32, 1.5), "metal_dark")
    cylinder((0, 0.7, 0), 0.52, 0.2, "black", sides=16)
    export("digger_tracks")

    # turns with the arm
    box((0, 0.87, 0.2), (1.5, 0.2, 1.7), "metal_dark")
    box((0.3, 1.25, 0.68), (0.9, 0.64, 0.7), "red")
    box((0, 1.2, 1.08), (1.5, 0.56, 0.24), "concrete_dark")
    box((0, 1.05, -0.5), (0.34, 0.44, 0.36), "red")
    cylinder((0.55, 1.6, 0.6), 0.05, 0.4, "metal", sides=8)
    for k in range(4):
        box((0.755, 1.12 + k * 0.09, 0.68), (0.02, 0.04, 0.4), "black", bevel=False)
    for x in (-0.73, -0.19):
        for z in (-0.6, 0.42):
            rod((x, 0.9, z), (x, 2.34, z), 0.03, "red", 6)
        rod((x, 1.3, -0.6), (x, 1.3, 0.42), 0.025, "red", 6)
    box((-0.46, 2.36, -0.09), (0.7, 0.09, 1.16), "red")
    box((-0.46, 1.08, -0.6), (0.6, 0.3, 0.06), "red")
    box((-0.46, 1.03, 0.1), (0.3, 0.16, 0.3), "metal_dark")
    seat(-0.46, 1.18, 0.1)
    for x in (-0.6, -0.32):
        rod((x, 0.92, -0.36), (x, 1.42, -0.4), 0.02, "metal_dark", 6)
        ball((x, 1.43, -0.4), (0.08, 0.08, 0.08), "black", detail=1)
    export("digger_house")

    box((0, 0.17, -0.58), (0.24, 0.28, 1.3), "red", (0.287, 0, 0))
    box((0, 0.17, -1.72), (0.22, 0.26, 1.3), "red", (-0.287, 0, 0))
    for z in (0.0, -2.3):
        cylinder((0, 0, z), 0.15, 0.32, "metal_dark", (0, 0, math.pi / 2), sides=12)
    rod((0, -0.02, -0.12), (0, 0.16, -1.2), 0.06, "metal", 6)
    export("digger_boom")
    box((0, 0, -1.0), (0.18, 0.2, 2.0), "red")
    rod((0, 0.13, -0.15), (0, 0.13, -1.3), 0.05, "metal", 6)
    box((0, 0.1, -1.3), (0.12, 0.16, 0.12), "metal_dark")
    box((0, 0.1, -0.15), (0.12, 0.16, 0.12), "metal_dark")
    cylinder((0, 0, -2.0), 0.13, 0.26, "metal_dark", (0, 0, math.pi / 2), sides=12)
    export("digger_stick")

    # bucket: origin at the middle, hangs on the stick at (0, 0.3, 0.1), teeth at the front
    box((0, -0.22, 0), (0.68, 0.06, 0.52), "metal_dark")
    box((0, 0, 0.25), (0.68, 0.46, 0.06), "metal_dark", (0.12, 0, 0))
    box((0, -0.06, -0.26), (0.68, 0.34, 0.06), "metal_dark", (-0.35, 0, 0))
    for x in (-0.32, 0.32):
        box((x, 0, 0), (0.05, 0.46, 0.54), "metal_dark")
    box((0, 0.2, 0.2), (0.66, 0.08, 0.12), "metal_dark")
    for x in (-0.17, 0.17):
        box((x, 0.26, 0.14), (0.06, 0.24, 0.2), "metal_dark")
    for x in (-0.24, -0.08, 0.08, 0.24):
        box((x, 0.08, -0.33), (0.07, 0.18, 0.06), "metal", (-0.35, 0, 0))
    export("digger_bucket")

    # wheel of radius 1 (scaled), axle along X
    cylinder((0, 0, 0), 1.0, 0.62, "rubber", (0, 0, math.pi / 2), sides=18)
    for i in range(18):
        a = i * math.tau / 18
        box((0, math.cos(a) * 0.98, math.sin(a) * 0.98), (0.6, 0.1, 0.16), "black", (a, 0, 0), bevel=False)
    cylinder((0, 0, 0), 0.58, 0.68, "metal_dark", (0, 0, math.pi / 2), sides=14)
    cylinder((0, 0, 0), 0.24, 0.8, "metal", (0, 0, math.pi / 2), sides=8)
    for i in range(6):
        a = i * math.tau / 6
        cylinder((0, math.cos(a) * 0.4, math.sin(a) * 0.4), 0.06, 0.73, "metal", (0, 0, math.pi / 2), sides=6)
    export("wheel")

    # axle between two wheels, one metre long, stretched and drawn at wheel height
    rod((-0.5, 0, 0), (0.5, 0, 0), 0.07, "black", 8)
    ball((0, 0, 0), (0.2, 0.3, 0.3), "black", detail=1)
    export("axle")


def beacon():
    # warning light, origin where it is bolted on; dome and beam are tinted by the game
    cylinder((0, 0.03, 0), 0.11, 0.08, "black", sides=12)
    export("beacon_base")
    cylinder((0, 0.15, 0), 0.09, 0.17, "orange", top=0.065, sides=12)
    export("beacon_dome")
    for s in (-1, 1):                                # two cones of light, turning about Y
        cylinder((s * 0.5, 0.16, 0), 0.22, 0.9, "lamp", (0, 0, s * math.pi / 2), sides=10, top=0.04)
    box((0, 0.16, 0), (0.12, 0.06, 0.06), "lamp")
    export("beacon_beam")


# --- the land ----------------------------------------------------------------------------------
def nature():
    cylinder((0, 0.35, 0), 0.2, 2.3, "bark", top=0.13, sides=8)
    for i, (y, r1, h) in enumerate(((1.75, 1.3, 1.4), (2.6, 1.08, 1.3), (3.4, 0.82, 1.2), (4.1, 0.52, 1.1))):
        cylinder((0, y, 0), r1, h, "pine" if i % 2 == 0 else "pine_light", (0.03 * (i % 2), i * 0.4, 0), sides=9, top=0.05)
    export("pine")

    cylinder((0, 1.2, 0), 0.15, 3.8, "white", top=0.08, sides=8)
    rod((0, 2.1, 0), (0.45, 2.8, 0.15), 0.04, "white", 5)
    rod((0, 2.2, 0), (-0.4, 2.9, -0.3), 0.04, "white", 5)
    for y, a in ((0.5, 0.2), (1.1, 2.1), (1.7, 4.0), (2.2, 1.0)):
        box((math.cos(a) * 0.09, y, math.sin(a) * 0.09), (0.12, 0.05, 0.12), "black")
    for p, k in (((0, 3.3, 0), 1.7), ((0.55, 2.8, 0.2), 1.1), ((-0.45, 2.9, -0.35), 1.15), ((0.1, 2.6, -0.5), 0.9)):
        ball(p, (k, k * 0.9, k), "leaf", detail=1)
    export("birch")

    for p, k in (((0, 0.3, 0), 0.9), ((0.4, 0.22, 0.15), 0.6), ((-0.35, 0.24, -0.2), 0.65)):
        ball(p, (k, k * 0.8, k), "green", detail=1)
    for p in ((0.1, 0.54, -0.22), (-0.35, 0.45, -0.1), (0.45, 0.42, 0.2), (0.08, 0.3, -0.38)):
        ball(p, (0.09, 0.09, 0.09), "red", detail=1)
    export("bush")

    ball((0, 0.2, 0), (1.1, 0.95, 0.95), "gravel", (0.2, 0.5, 0.1), detail=1)
    ball((0.45, 0.12, 0.3), (0.5, 0.4, 0.5), "gravel2", detail=1)
    export("rock")

    for i in range(7):
        a, d = i * math.tau / 7, 0.12
        cylinder((math.cos(a) * d, 0.17, math.sin(a) * d), 0.035, 0.4, "grass", (math.sin(a) * 0.35, 0, -math.cos(a) * 0.35), sides=4, top=0.0)
    export("grass")

    # bridge along X, deck top at 0.12, origin at water-road level in the middle
    box((0, 0.04, 0), (28, 0.1, 6.2), "bark")                 # deck, planks close together on top
    for i in range(35):
        box((-13.6 + i * 0.8, 0.09, 0), (0.79, 0.06, 6.2), "wood")
    for z in (-2.6, 2.6):
        box((0, -0.1, z), (28, 0.3, 0.3), "bark")
    for z in (-3.0, 3.0):
        box((0, 0.82, z), (28, 0.12, 0.12), "wood")
        for i in range(12):
            box((-13.2 + i * 2.4, 0.45, z), (0.14, 0.75, 0.14), "bark")
    for x in (-5.0, 5.0):
        for z in (-2.4, 2.4):
            cylinder((x, -1.8, z), 0.22, 3.6, "bark", sides=8)
        box((x, -0.35, 0), (0.3, 0.3, 5.4), "bark")
    export("bridge")


# --- the bureau (BUR), floor at y = 0, inside 6.0 x 2.3 x 2.6; matches BUREAU_* in game/sim/rules.hpp ------
def bureau():
    # the container itself: seen from inside only
    box((0, -0.05, 0), (6.2, 0.1, 2.8), "bark", bevel=False)
    for i in range(10):
        box((-2.7 + i * 0.6, 0.002, 0), (0.585, 0.012, 2.6), "wood" if i % 2 else "paper", bevel=False)
    box((0, 2.35, 0), (6.2, 0.1, 2.8), "white", bevel=False)
    for z in (-1.35, 1.35):
        s = -1 if z > 0 else 1                                          # towards the room
        box((0, 1.15, z), (6.2, 2.4, 0.1), "white", bevel=False)
        box((0, 0.48, z + s * 0.055), (6.0, 0.96, 0.03), "green", bevel=False)
        box((0, 0.98, z + s * 0.06), (6.0, 0.05, 0.05), "red", bevel=False)
        box((0, 0.05, z + s * 0.065), (6.0, 0.1, 0.05), "bark", bevel=False)
        for i in range(15):
            box((-2.8 + i * 0.4, 1.65, z + s * 0.055), (0.07, 1.3, 0.03), "paper", bevel=False)
    for x in (-3.05, 3.05):
        s = -1 if x > 0 else 1
        box((x, 1.15, 0), (0.1, 2.4, 2.8), "white", bevel=False)
        box((x + s * 0.055, 0.48, 0), (0.03, 0.96, 2.6), "green", bevel=False)
        box((x + s * 0.06, 0.98, 0), (0.05, 0.05, 2.6), "red", bevel=False)
    for x in (-1.5, 0.0, 1.5):
        box((x, 2.27, 0), (0.08, 0.08, 2.6), "metal", bevel=False)
    export("bureau")

    # desk
    box((-2.42, 0.48, 0), (0.86, 0.05, 1.7), "wood")
    for z in (-0.62, 0.62):
        box((-2.42, 0.23, z), (0.76, 0.46, 0.38), "bark")
        for y in (0.13, 0.33):
            box((-2.03, y, z), (0.03, 0.17, 0.32), "wood")
            box((-2.01, y, z), (0.03, 0.03, 0.1), "mustard")
    # computer: tube monitor on its case, screen at x = -2.27
    box((-2.52, 0.555, 0), (0.6, 0.11, 0.66), "paper")
    for z in (-0.2, -0.05, 0.1):
        box((-2.215, 0.56, z), (0.02, 0.02, 0.1), "black", bevel=False)
    box((-2.215, 0.56, 0.25), (0.03, 0.04, 0.05), "red", bevel=False)
    box((-2.56, 0.84, 0), (0.48, 0.48, 0.5), "paper")
    box((-2.76, 0.86, 0), (0.24, 0.34, 0.38), "paper")
    for y in (0.655, 1.045):
        box((-2.29, y, 0), (0.1, 0.06, 0.58), "paper")
    for z in (-0.255, 0.255):
        box((-2.29, 0.85, z), (0.1, 0.44, 0.07), "paper")
    ball((-2.24, 0.655, 0.23), (0.03, 0.03, 0.03), "green", detail=1)
    box((-2.09, 0.52, 0.0), (0.18, 0.035, 0.52), "paper", (0, 0, 0.1))
    for row in range(3):
        for k in range(9):
            box((-2.14 + row * 0.05, 0.545 - row * 0.005, -0.2 + k * 0.05), (0.035, 0.02, 0.036), "concrete_dark", bevel=False)
    # telephone, lamp, tea, papers
    box((-2.2, 0.545, -0.6), (0.2, 0.09, 0.2), "red")
    cylinder((-2.17, 0.6, -0.6), 0.06, 0.03, "white", sides=10)
    rod((-2.26, 0.605, -0.72), (-2.26, 0.605, -0.48), 0.022, "black", 6)
    for z in (-0.72, -0.48):
        ball((-2.26, 0.605, z), (0.06, 0.06, 0.06), "black", detail=1)
    cylinder((-2.55, 0.52, 0.62), 0.08, 0.03, "mustard", sides=10)
    rod((-2.55, 0.52, 0.62), (-2.55, 0.86, 0.62), 0.012, "mustard", 6)
    cylinder((-2.5, 0.87, 0.62), 0.12, 0.1, "green", sides=10, top=0.05)
    cylinder((-2.12, 0.545, 0.5), 0.032, 0.09, "orange", sides=8)
    cylinder((-2.12, 0.52, 0.5), 0.05, 0.03, "metal", sides=8)
    for k in range(4):
        box((-2.25, 0.512 + k * 0.012, 0.74), (0.24, 0.018, 0.17), "white" if k % 2 else "paper", (0, 0.1 * k, 0), bevel=False)
    for z in (-0.62, 0.62):                                             # the desk stands on the floor boards
        box((-2.42, 0.01, z), (0.7, 0.03, 0.3), "bark")
    box((-2.42, 0.02, 0), (0.1, 0.02, 1.3), "bark")
    export("bureau_desk")

    # stool
    cylinder((0, 0.3, 0), 0.17, 0.05, "red", sides=12)
    for a in range(4):
        q = a * math.pi / 2 + 0.78
        rod((math.cos(q) * 0.1, 0.29, math.sin(q) * 0.1), (math.cos(q) * 0.17, 0, math.sin(q) * 0.17), 0.016, "metal_dark", 6)
    export("bureau_stool")

    # west wall: the great onion in its frame between two banners
    box((-2.98, 1.72, 0), (0.04, 0.84, 0.7), "mustard")
    box((-2.965, 1.72, 0), (0.04, 0.74, 0.6), "paper", bevel=False)
    ball((-2.95, 1.7, 0), (0.1, 0.36, 0.42), "onion")
    cylinder((-2.95, 1.94, 0), 0.06, 0.16, "onion_dark", top=0.0, sides=8)
    for dz, w in ((-0.1, 0.24), (0.0, 0.3), (0.1, 0.24)):
        box((-2.905, 1.7, dz), (0.02, w, 0.016), "onion_dark", bevel=False)
    for z in (-0.82, 0.82):
        box((-2.98, 1.62, z), (0.03, 1.1, 0.4), "red")
        box((-2.965, 1.16, z), (0.03, 0.05, 0.4), "mustard", bevel=False)
        ball((-2.965, 1.74, z), (0.04, 0.15, 0.17), "mustard", detail=1)
        box((-2.97, 1.5, z), (0.03, 0.03, 0.26), "mustard", (0.7, 0, 0), bevel=False)
        box((-2.97, 1.5, z), (0.03, 0.03, 0.26), "mustard", (-0.7, 0, 0), bevel=False)
        rod((-2.96, 2.17, z - 0.24), (-2.96, 2.17, z + 0.24), 0.018, "wood", 6)
    box((-2.99, 1.72, 0), (0.02, 0.06, 1.5), "wood", bevel=False)
    export("bureau_banners")

    # north wall: the carpet every home has, and a map with pins
    box((-0.5, 1.5, -1.275), (1.9, 1.05, 0.03), "red")
    box((-0.5, 1.5, -1.262), (1.72, 0.88, 0.02), "mustard", bevel=False)
    box((-0.5, 1.5, -1.256), (1.62, 0.78, 0.02), "blue", bevel=False)
    box((-0.5, 1.5, -1.25), (1.44, 0.6, 0.02), "red", bevel=False)
    for x in (-0.96, -0.5, -0.04):
        box((x, 1.5, -1.244), (0.3, 0.3, 0.02), "mustard", (0, 0, math.pi / 4), bevel=False)
        box((x, 1.5, -1.238), (0.2, 0.2, 0.02), "blue", (0, 0, math.pi / 4), bevel=False)
        box((x, 1.5, -1.232), (0.09, 0.09, 0.02), "white", (0, 0, math.pi / 4), bevel=False)
    for i in range(20):
        for x in (-1.46, 0.46):
            box((x, 1.02 + i * 0.05, -1.272), (0.06, 0.016, 0.01), "white", bevel=False)
    export("bureau_carpet")

    box((0, 1.5, 0), (1.05, 0.8, 0.03), "wood")
    box((0, 1.5, 0.012), (0.97, 0.72, 0.02), "water", bevel=False)
    for p, k, colour in (((-0.2, 1.56), (0.46, 0.34), "leaf"), ((0.18, 1.66), (0.4, 0.2), "white"), ((0.2, 1.36), (0.42, 0.24), "sand")):
        ball((p[0], p[1], 0.02), (k[0], k[1], 0.03), colour, detail=1)
    for x, y in ((-0.25, 1.6), (0.15, 1.7), (0.22, 1.36)):
        ball((x, y, 0.04), (0.04, 0.04, 0.04), "red", detail=1)
    export("bureau_map")

    # filing cabinet with folders; origin at the back of its foot, faces +Z
    box((0, 0.5, 0.2), (0.9, 1.0, 0.36), "metal")
    for y in (0.2, 0.5, 0.8):
        for x in (-0.22, 0.22):
            box((x, y, 0.385), (0.4, 0.26, 0.02), "concrete", bevel=False)
            box((x, y + 0.03, 0.4), (0.14, 0.03, 0.03), "metal_dark", bevel=False)
    for i in range(7):
        box((-0.36 + i * 0.095, 1.13, 0.2), (0.08, 0.28, 0.24), ("red", "green", "blue", "mustard")[i % 4], (0, 0, 0.02 * (i % 3)))
    cylinder((0.36, 1.06, 0.2), 0.08, 0.13, "rust", top=0.1, sides=8)
    for i in range(6):
        a = i * math.tau / 6
        rod((0.36, 1.1, 0.2), (0.36 + math.cos(a) * 0.09, 1.38, 0.2 + math.sin(a) * 0.09), 0.018, "pine_light", 5)
    export("bureau_cabinet")

    # table with samovar, same origin rule
    box((0, 0.42, 0.24), (0.8, 0.05, 0.46), "wood")
    for x in (-0.35, 0.35):
        for z in (0.06, 0.42):
            box((x, 0.2, z), (0.06, 0.42, 0.06), "bark")
    box((0, 0.447, 0.24), (0.6, 0.012, 0.46), "white", bevel=False)
    cylinder((0, 0.49, 0.24), 0.1, 0.08, "mustard", sides=12)
    ball((0, 0.66, 0.24), (0.27, 0.34, 0.27), "mustard")
    cylinder((0, 0.85, 0.24), 0.07, 0.09, "mustard", sides=10)
    ball((0, 0.94, 0.24), (0.15, 0.12, 0.15), "white")
    rod((0, 0.58, 0.32), (0, 0.58, 0.44), 0.016, "metal_dark", 6)
    for x in (-0.15, 0.15):
        ball((x, 0.7, 0.24), (0.07, 0.09, 0.05), "black", detail=1)
    for x in (-0.24, 0.24):
        cylinder((x, 0.49, 0.32), 0.032, 0.09, "orange", sides=8)
    ball((-0.27, 0.48, 0.15), (0.12, 0.1, 0.12), "onion")
    export("bureau_table")

    # window with curtains over a radiator, faces -Z
    box((0, 1.5, 0), (1.1, 0.8, 0.05), "white")
    box((0, 1.5, -0.02), (0.98, 0.68, 0.03), "glass", bevel=False)
    box((0, 1.5, -0.03), (0.04, 0.7, 0.04), "white", bevel=False)
    box((0, 1.6, -0.03), (1.0, 0.04, 0.04), "white", bevel=False)
    box((0, 1.08, -0.07), (1.24, 0.05, 0.2), "white")
    rod((-0.85, 1.98, -0.07), (0.85, 1.98, -0.07), 0.02, "wood", 6)
    for s in (-1, 1):
        for k in range(4):
            box((s * (0.5 + k * 0.085), 1.51, -0.07), (0.08, 0.94, 0.05 + 0.03 * (k % 2)), "red")
    box((0, 0.98, -0.02), (0.1, 0.25, 0.04), "white", bevel=False)
    for k in range(9):
        box((-0.44 + k * 0.11, 0.5, -0.08), (0.08, 0.62, 0.12), "white")
    for y in (0.28, 0.72):
        rod((-0.5, y, -0.08), (0.5, y, -0.08), 0.03, "white", 6)
    box((0, 0.85, -0.03), (0.06, 0.2, 0.05), "white", bevel=False)
    export("bureau_window")

    # the door, padded, chained and locked; faces -X
    box((0, 0.88, 0), (0.06, 1.8, 1.0), "bark")
    box((-0.02, 0.86, 0), (0.06, 1.68, 0.86), "rust")
    for y in (0.3, 0.7, 1.1, 1.5):
        for z in (-0.3, 0.0, 0.3):
            ball((-0.05, y, z), (0.03, 0.04, 0.04), "mustard", detail=1)
    box((-0.05, 0.85, -0.36), (0.05, 0.16, 0.07), "metal")
    rod((-0.07, 0.88, -0.36), (-0.07, 0.88, -0.24), 0.016, "metal", 6)
    for k in range(9):
        ball((-0.07, 0.92 - 0.1 * math.sin(k * math.pi / 8), -0.46 + k * 0.1), (0.05, 0.05, 0.16), "metal_dark", detail=1)
    box((-0.09, 0.74, -0.06), (0.05, 0.13, 0.13), "mustard")
    box((-0.03, 1.98, 0), (0.05, 0.16, 0.6), "red")
    box((-0.01, 1.84, 0), (0.05, 0.16, 0.3), "bark", bevel=False)
    export("bureau_door")

    rod((0, 0, 0), (0, -0.2, 0), 0.012, "black", 5)
    cylinder((0, -0.25, 0), 0.2, 0.12, "green", sides=14, top=0.05)
    ball((0, -0.3, 0), (0.12, 0.1, 0.12), "lamp")
    export("bureau_lamp")

    # the lit tube, 0.44 x 0.33, faces +X; the text itself is drawn by the HUD when a rat sits down
    box((-0.01, 0, 0), (0.02, 0.33, 0.44), "black", bevel=False)
    for row, (z0, w) in enumerate(((0.0, 0.36), (0.06, 0.24), (0.04, 0.28), (0.08, 0.2), (0.03, 0.3), (0.1, 0.16))):
        box((0.001, 0.12 - row * 0.045, z0), (0.004, 0.016, w), "leaf", bevel=False)
    export("bureau_screen")


def site_base():
    # the same container from outside, long side along X, door to the north
    box((0, 1.15, 0), (4.6, 1.9, 2.1), "blue")
    for z in (-1.07, 1.07):
        for i in range(15):
            if z < 0 and 10 < i < 14:
                continue
            box((-2.1 + i * 0.3, 1.15, z), (0.12, 1.7, 0.06), "blue", bevel=False)
    for x in (-2.33, 2.33):
        for i in range(6):
            box((x, 1.15, -0.8 + i * 0.32), (0.06, 1.7, 0.12), "blue", bevel=False)
    for y in (0.22, 2.1):
        for z in (-1.06, 1.06):
            box((0, y, z), (4.76, 0.14, 0.14), "metal_dark")
        for x in (-2.32, 2.32):
            box((x, y, 0), (0.14, 0.14, 2.26), "metal_dark")
    for x in (-1.7, 1.7):
        box((x, 0.05, 0), (0.3, 0.3, 2.2), "bark")
    box((1.6, 0.98, -1.08), (0.7, 1.5, 0.08), "rust")
    ball((1.35, 0.95, -1.13), (0.07, 0.07, 0.07), "mustard", detail=1)
    box((1.6, 0.08, -1.4), (0.8, 0.2, 0.62), "wood")
    box((-1.62, 1.3, -1.1), (1.0, 0.75, 0.1), "white")
    box((-1.62, 1.3, -1.14), (0.86, 0.61, 0.06), "glass", bevel=False)
    box((-1.62, 1.3, -1.16), (0.05, 0.7, 0.05), "white", bevel=False)
    onion((1.6, 2.42, -0.9), 0.5)
    box((1.6, 2.15, -0.9), (0.3, 0.12, 0.2), "bark")
    cylinder((-1.7, 2.45, 0.5), 0.09, 0.8, "metal", sides=8)
    cylinder((-1.7, 2.88, 0.5), 0.17, 0.1, "metal_dark", sides=8, top=0.03)
    rod((1.9, 2.0, 0.7), (1.9, 3.7, 0.7), 0.03, "metal_dark", 6)
    for y in (3.2, 3.5):
        rod((1.55, y, 0.7), (2.25, y, 0.7), 0.018, "metal_dark", 5)
    export("site_office")

    box((0, 0.1, 0), (9.9, 0.2, 4.2), "concrete_dark")
    for x in (-4.95, 4.95):
        for z in (-2.1, 2.1):
            box((x, 0.13, z), (0.28, 0.26, 0.28), "mustard")
    export("foundation_long")

    # Scaffold, one storey (2.2) per module. Origin at the foot, x = 0 towards the wall, door in the middle at
    # z = 0. Up the outer lane to the landing at y 1.1, back along the inner lane to the landing at y 2.2.
    lanes, half, top = (0.46, 1.4), 1.1, 2.2
    for x in (0.03, 0.93, 1.83):
        for z in (0.58, 2.28, 3.17):
            if x < 0.5 and z < 1:
                continue
            rod((x, -0.4, z), (x, top + 0.02, z), 0.035, "metal", 6)
    for x in (0.93, 1.83):
        rod((x, -0.4, -0.54), (x, top + 0.02, -0.54), 0.035, "metal", 6)
    angle = math.atan2(half, 1.7)
    length = math.hypot(half, 1.7)
    for x, y0, turn in ((lanes[1], 0.0, 1), (lanes[0], half, -1)):
        # plank with its upper face on the line from landing to landing
        cy = y0 + half / 2 - 0.03 / math.cos(angle)
        box((x, cy, 1.4), (0.86, 0.06, length + 0.06), "wood", (-turn * angle, 0, 0), bevel=False)
        for k in range(6):
            t = (k + 0.7) / 6.4
            z = 0.55 + 1.7 * t if turn > 0 else 2.25 - 1.7 * t
            box((x, y0 + half * t + 0.004, z), (0.8, 0.02, 0.05), "bark", (-turn * angle, 0, 0), bevel=False)
    box((0.93, half - 0.04, 2.72), (1.86, 0.08, 0.98), "wood")
    box((0.93, top - 0.04, 0), (1.86, 0.08, 1.14), "wood")
    for x, z0, z1, y in ((0.03, 2.28, 3.17, half), (0.93, 2.28, 3.17, half - 0.1), (0.93, -0.54, 0.58, top - 0.1), (1.83, -0.54, 0.58, top - 0.1)):
        rod((x, y - 0.05, z0), (x, y - 0.05, z1), 0.03, "metal", 6)
    for h in (0.35, 0.7):                                                # railings
        rod((1.83, half + h, 2.28), (1.83, half + h, 3.17), 0.02, "mustard", 5)
        rod((0.03, half + h, 3.17), (1.83, half + h, 3.17), 0.02, "mustard", 5)
        rod((0.03, half + h, 2.28), (0.03, half + h, 3.17), 0.02, "mustard", 5)
        rod((1.83, h, 0.58), (1.83, half + h, 2.28), 0.02, "mustard", 5)
        rod((1.83, top + h, -0.54), (1.83, top + h, 0.58), 0.02, "mustard", 5)
        rod((0.03, top + h, -0.54), (1.83, top + h, -0.54), 0.02, "mustard", 5)
    for x, z in ((1.83, 0.58), (1.83, -0.54), (0.93, -0.54), (0.05, -0.54)):
        rod((x, top - 0.06, z), (x, top + 0.72, z), 0.025, "metal", 6)
    export("scaffold")


def far_lands():
    # snowy pine
    cylinder((0, 0.35, 0), 0.2, 2.3, "bark", top=0.13, sides=8)
    for i, (y, r1, h) in enumerate(((1.7, 1.15, 1.4), (2.6, 0.95, 1.3), (3.4, 0.72, 1.2), (4.1, 0.46, 1.1))):
        cylinder((0, y, 0), r1, h, "pine", (0, i * 0.4, 0), sides=9, top=0.05)
        cylinder((0, y + 0.17, 0), r1 * 0.82, h * 0.86, "white", (0, i * 0.4 + 0.2, 0), sides=9, top=0.04)
    export("pine_snow")

    ball((0, 0.05, 0), (2.4, 0.8, 1.5), "white", (0, 0.3, 0), detail=2)
    ball((0.8, 0.0, 0.4), (1.5, 0.55, 1.1), "white", detail=1)
    export("snowdrift")

    # saxaul: more root than tree
    rod((0, -0.3, 0), (0.12, 0.7, 0.05), 0.13, "bark", 7)
    for a, b, r in (((0.12, 0.65, 0.05), (0.75, 1.5, 0.25), 0.08), ((0.1, 0.6, 0.05), (-0.55, 1.35, -0.2), 0.09), ((0.12, 0.65, 0.05), (0.1, 1.8, -0.45), 0.07),
                    ((0.75, 1.5, 0.25), (1.15, 1.7, 0.1), 0.045), ((-0.55, 1.35, -0.2), (-0.7, 1.95, 0.1), 0.05), ((-0.4, 1.17, -0.15), (-1.0, 1.4, -0.4), 0.045)):
        rod(a, b, r, "bark", 6)
    for p, k in (((1.1, 1.75, 0.1), 0.6), ((-0.7, 2.0, 0.1), 0.7), ((0.1, 1.9, -0.45), 0.65), ((-1.0, 1.45, -0.4), 0.45)):
        ball(p, (k, k * 0.55, k), "olive", detail=1)
    export("saxaul")

    # feather grass
    for i in range(9):
        a, d = i * math.tau / 9, 0.13
        cylinder((math.cos(a) * d, 0.24, math.sin(a) * d), 0.03, 0.56, "paper", (math.sin(a) * 0.45, 0, -math.cos(a) * 0.45), sides=4, top=0.0)
    ball((0, 0.05, 0), (0.36, 0.14, 0.36), "onion_dark", detail=1)
    export("hay")


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sections = [rat, items, panels, yard_sources, mold_and_crane, scenery, vehicles, nature, beacon, bureau, site_base, far_lands]
    chosen = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    for section in sections:
        if not chosen or section.__name__ in chosen:
            section()
    for f in floating:
        print("FLOATING", f)
    if floating:
        raise SystemExit(f"{len(floating)} parts do not touch the rest of their model")
    for f in os.listdir(OUT):
        if not chosen and f.endswith(".glb") and f[:-4] not in written:
            os.remove(os.path.join(OUT, f))
    print("models written:", len([f for f in os.listdir(OUT) if f.endswith(".glb")]))


main()
