#!/usr/bin/env python3
"""Export the three meshes from DMR-392.blend as raw OBJs for restore-groups.py.

Run from anywhere:

    blender -b --python export-edited.py

The raw OBJs land in work/ with the -raw suffix. They carry the edited geometry
and UVs but not the dump's group or material names, which is why
restore-groups.py has to put those back. The exporter's default axes are the
inverse of the OBJ importer's, so the vertices come out in the dump's space.

One object is exported at a time by hiding the other two collections rather
than by selecting: an object in a hidden collection is skipped by the exporter,
and selection in a background session is not dependable (a leftover selection
silently put two meshes in one file). Each export is checked against the
object's own vertex count, so a wrong file stops the run here instead of
reaching restore-groups.py, which would refuse it anyway.
"""

import os
import sys

import bpy

ROOT = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.join(ROOT, "work")
os.makedirs(WORK, exist_ok=True)

bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "DMR-392.blend"))

# (object name, collection it lives in, the stock dump it is checked against)
MESHES = (
    ("DMR-392-view", "DMR-392 view", "GsniperrifleZ"),
    ("DMR-392-held", "DMR-392 held", "PchrsniperrifleZ"),
    ("DMR-392-lod", "DMR-392 LOD", "GsniperlodZ"),
)

collections = {c.name: c for c in bpy.data.collections}
for _, collection_name, _ in MESHES:
    if collection_name not in collections:
        sys.exit(f"export-edited: no collection {collection_name!r} in the .blend")

for outname, collection_name, dumpname in MESHES:
    # Show the target's collection alone: the exporter skips hidden ones.
    for name, collection in collections.items():
        collection.hide_viewport = name != collection_name
        collection.hide_render = name != collection_name

    obj = bpy.data.objects[outname]
    path = os.path.join(WORK, outname + "-raw.obj")
    bpy.ops.wm.obj_export(filepath=path, export_selected_objects=False,
                          export_materials=True, export_uv=True,
                          export_normals=True)

    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        written = sum(1 for line in handle if line.startswith("v "))
    expected = len(obj.data.vertices)
    if written != expected:
        sys.exit(f"export-edited: {outname}-raw.obj has {written} vertices, "
                 f"the object has {expected}: something else was exported too")

    print(f"exported {path} from {dumpname}: {written} vertices")

print("export-edited: all three meshes written to work/")