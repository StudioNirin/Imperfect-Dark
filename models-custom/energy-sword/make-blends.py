#!/usr/bin/env python3
"""Build the Energy Sword's Blender working file from the pristine XBLA knife dumps.

Run from anywhere, with `-- --force` to replace a file that already exists:

    blender -b --python make-blends.py

The .blend holds the combat knife's XBLA meshes: its first-person view mesh
and its held/floor mesh, in two named collections whose objects are
`Energy-Sword-view` and `Energy-Sword-held` - the names export-edited.py looks
for. Only the view collection is visible on open; unhide the other in the
Outliner to work on it. The stock OBJs are in `dumps/` and their MTLs point at
the canonical PNGs under build/texture-dumps/pd-xbla/, so the materials load
without textures being copied here.

There is no third collection: the XBLA `GknifelodZ` dump is geometrically
identical to `GknifeZ` (same 1500 vertices and 728 faces), so the LOD reuses
the view edit. The held mesh has the same faces in a different rest space
(header scale 100, against the view's 1000), so it is edited separately.

This writes the *starting* file. `Energy-Sword.blend` is the fork's edited
mesh, the one the shipped models are exported from, so re-running this script
over it throws that edit away - which is why it refuses without --force.
"""

import os
import sys

import bpy

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, "Energy-Sword.blend")

# Collection label, object name, and the stock dump it is built from.
MODELS = (
    ("Energy-Sword view", "Energy-Sword-view", "dumps/GknifeZ.obj"),
    ("Energy-Sword held", "Energy-Sword-held", "dumps/PchrknifeZ.obj"),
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

    # Start with the view mesh alone on screen. The held mesh is there
    # to switch to in the Outliner without re-importing anything.
    collection.hide_viewport = index != 0
    collection.hide_render = index != 0

bpy.ops.wm.save_as_mainfile(filepath=OUT)
print("wrote", OUT)
