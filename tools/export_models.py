# Exports the models that are made by hand in Blender: art/**/*.blend -> assets/models/*.glb (ART-05). Run:
#   blender --background --factory-startup --python tools/export_models.py
# or only some of the files:
#   blender --background --factory-startup --python tools/export_models.py -- mobile_crane wheel
#
# In a .blend every empty without a parent is one model: its name is the name of the .glb, its origin and axes are
# those of the model, and all meshes below it are the model's parts. Where the empty stands does not matter, so the
# file can show the thing put together. The collection "preview" is not exported.
import glob
import os
import sys

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_assets  # noqa: E402  the check for floating parts and the glTF export are shared


def show_everything(layer):
    """What was hidden while working on it still belongs to the model."""
    layer.exclude = layer.hide_viewport = layer.collection.hide_viewport = False
    for child in layer.children:
        show_everything(child)


def export_file(path):
    bpy.ops.wm.open_mainfile(filepath=path)
    show_everything(bpy.context.view_layer.layer_collection)
    for o in bpy.context.scene.objects:
        o.hide_viewport = False
        o.hide_set(False)
    bpy.context.view_layer.update()
    preview = bpy.data.collections.get("preview")
    skipped = set(preview.all_objects) if preview else set()
    roots = [o for o in bpy.context.scene.objects if o.type == "EMPTY" and not o.parent and o not in skipped]
    stray = [o.name for o in bpy.context.scene.objects if o.type == "MESH" and not o.parent and o not in skipped]
    if stray or not roots:
        raise SystemExit(f"{path}: meshes that belong to no model: {stray}" if stray else f"{path}: no models")
    models = []
    for root in roots:                       # copies with modifiers applied, before anything is exported
        into = root.matrix_world.inverted()
        depsgraph = bpy.context.evaluated_depsgraph_get()
        parts = []
        for o in sorted((o for o in root.children_recursive if o.type in {"MESH", "CURVE"}), key=lambda o: o.name):
            shape = o.evaluated_get(depsgraph)
            mesh = bpy.data.meshes.new_from_object(shape, preserve_all_data_layers=True, depsgraph=depsgraph)
            if mesh.materials and mesh.polygons:
                parts.append((mesh, into @ shape.matrix_world))
            else:
                raise SystemExit(f"{path}: {o.name} has no material or no faces")
        if not parts:
            raise SystemExit(f"{path}: {root.name} has no parts")
        models.append((root.name, parts))
    names = [name for name, _ in models]
    drawn = bpy.context.scene
    scene = bpy.data.scenes.new("export")
    bpy.context.window.scene = scene
    bpy.data.scenes.remove(drawn)            # the glTF exporter would take what is selected there as well
    for name, parts in models:
        for mesh, matrix in parts:
            o = bpy.data.objects.new("part", mesh)
            scene.collection.objects.link(o)
            o.matrix_world = matrix
            make_assets.parts.append(o)
        make_assets.export(name)
    print("exported", os.path.basename(path), names)


def main():
    files = sorted(glob.glob(os.path.join(make_assets.ART, "**", "*.blend"), recursive=True))
    chosen = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    known = [os.path.basename(f)[:-6] for f in files]
    if unknown := [c for c in chosen if c not in known]:
        raise SystemExit(f"no such file: {unknown}; there are {known}")
    for path, name in zip(files, known):
        if not chosen or name in chosen:
            export_file(path)
    if make_assets.floating:
        raise SystemExit("\n".join(["parts that do not touch the rest of their model:"] + make_assets.floating))


main()
