#!/usr/bin/env python3
"""Build the hunting rifle's Blender working file from the pristine GE sniper dump.

Run from anywhere, with `-- --force` to replace a file that already exists:

    blender -b --python make-blends.py

The .blend holds one gun: the GoldenEye XBLA sniper rifle's first-person view
mesh, in a collection named `Hunting-Rifle view` whose object is
`Hunting-Rifle-view` - the name export-edited.py looks for. The stock OBJ is in
`dumps/` and its MTL points at the canonical PNG under
build/texture-dumps/ge-xbla/new/gun/sniperrifle/, so the material loads without
textures being copied here.

This writes the *starting* file. `Hunting-Rifle.blend` is the fork's edited
mesh, the one the shipped model is exported from, so re-running this script
over it throws that edit away - which is why it refuses without --force.
"""

import os
import sys

import bpy

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, "Hunting-Rifle.blend")

# Collection label, object name, and the stock dump it is built from.
MODELS = (
    ("Hunting-Rifle view", "Hunting-Rifle-view", "dumps/sniperrifle.obj"),
)

if os.path.exists(OUT) and "--force" not in sys.argv:
    sys.exit(f"refusing to overwrite {OUT}: it holds the edited mesh (pass -- --force)")

bpy.ops.wm.read_factory_settings(use_empty=True)
# Re-running this script replaces the file; do not leave a .blend1 behind.
bpy.context.preferences.filepaths.save_version = 0
scene_collection = bpy.context.scene.collection

for index, (label, objname, filename) in enumerate(MODELS):
    collection = bpy.data.collections.new(label)
    scene_collection.children.link(collection)

    before = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=os.path.join(ROOT, filename))
    imported = [obj for obj in bpy.data.objects if obj not in before]

    for obj in imported:
        for old_collection in list(obj.users_collection):
            old_collection.objects.unlink(obj)
        collection.objects.link(obj)
        if len(imported) == 1:
            obj.name = objname

    collection.hide_viewport = index != 0
    collection.hide_render = index != 0

bpy.ops.wm.save_as_mainfile(filepath=OUT)
print("wrote", OUT)