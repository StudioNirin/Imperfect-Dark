#!/usr/bin/env python3
"""Show exactly one part of DMR-392.blend, so it can be edited on its own.

The three collections sit in the same file but only one is meant to be visible
at a time: the view and LOD meshes are in the same space and nearly coincide,
so showing both makes the edit hard to see. `make-blends.py` leaves the view on
and the other two disabled in viewports and renders, which is what the monitor
and camera icons on a collection row in the Outliner are showing.

Run it on the open file, or on the file from a shell:

    blender -b DMR-392.blend --python show-part.py -- held
    blender DMR-392.blend --python show-part.py -- view      (from Blender's
                                                              Scripting > Run)

Parts: view, held, lod, all. The choice is saved into the .blend, so the next
open shows the same part. Nothing about the meshes is touched.
"""

import sys

import bpy

PARTS = {
    "view": "DMR-392 view",
    "held": "DMR-392 held",
    "lod": "DMR-392 LOD",
    "all": None,
}

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if len(argv) != 1 or argv[0] not in PARTS:
    sys.exit(f"usage: blender -b DMR-392.blend --python show-part.py -- {'|'.join(PARTS)}")

wanted = PARTS[argv[0]]

for collection in bpy.data.collections:
    if collection.name not in PARTS.values():
        continue
    show = wanted is None or collection.name == wanted
    collection.hide_viewport = not show
    collection.hide_render = not show

bpy.ops.wm.save_mainfile()
print("show-part:", argv[0], "->", wanted or "all three collections")