#!/usr/bin/env python3
"""Build the DMR-392's Blender working file from the pristine sniper dumps.

Run from anywhere, with `-- --force` to replace a file that already exists:

    blender -b --python make-blends.py

The .blend holds one gun: its first-person view mesh, its held/floor mesh and
its LOD, in three named collections whose objects are `DMR-392-view`,
`DMR-392-held` and `DMR-392-lod` - the names export-edited.py looks for. Only
the view collection is visible on open; unhide another in the Outliner to work
on it. The stock OBJs are in `dumps/` and their MTLs point at the canonical PNGs
under build/texture-dumps/pd-xbla/, so the materials load without textures
being copied here.

This writes the *starting* file. `DMR-392.blend` is the fork's edited mesh, the
one the shipped models are exported from, so re-running this script over it
throws that edit away - which is why it refuses without --force.
"""

import os
import sys

import bpy

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, "DMR-392.blend")

# Collection label, object name, and the stock dump it is built from.
MODELS = (
    ("DMR-392 view", "DMR-392-view", "dumps/GsniperrifleZ.obj"),
    ("DMR-392 held", "DMR-392-held", "dumps/PchrsniperrifleZ.obj"),
    ("DMR-392 LOD", "DMR-392-lod", "dumps/GsniperlodZ.obj"),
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

    # Start with the view mesh alone on screen. The other two are there
    # to switch to in the Outliner without re-importing anything.
    collection.hide_viewport = index != 0
    collection.hide_render = index != 0

bpy.ops.wm.save_as_mainfile(filepath=OUT)
print("wrote", OUT)
