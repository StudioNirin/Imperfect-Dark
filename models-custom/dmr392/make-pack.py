#!/usr/bin/env python3
"""Write the shipped pack's OBJs from the working exports, minus hidden parts.

Run from anywhere, after export-edited.py and restore-groups.py:

    python3 make-pack.py

A pack mesh has no per-part toggle. The release's own meshes get their toggled
pieces from xblamesh.c's build (the "toggled piece" rules), but a pack's file is
drawn group by group, one group per node, and the runtime part visibility the
N64 models switch (hand->unk0a6c, bgunSetPartVisible()) is never read on that
path. So a part the weapon's row keeps hidden draws all the time.

The sniper's spare magazine is exactly that: MODELPART_SNIPERRIFLE_MAGAZINE2
(0x29), hidden by invpartvisibility_sniperrifle and gunviscmds_sniperrifle,
shown for a moment by invanim_sniperrifle_reload. In the XBLA mesh it is the
part2 group, parked off to the side of the body (x 211..232 against the body's
93), which is what "floats there" was. The .blend and the working exports keep
it - a future engine fix could switch it again - and only the shipped pack
drops it, here.

The group's faces go, and then the vertices, UVs and normals nothing else uses,
because the pack loader measures a model's bbox from the OBJ's vertices: a
dropped group left behind would still stretch the box out to where the magazine
floats, and a dropped gun's falling tick reads that box.
"""

import os
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.abspath(os.path.join(ROOT, "..", "..", "model-packs", "dmr392", "xbla"))

# Pack file name, working export, groups to drop (the game hides these).
PARTS = (
    ("PdDmr392Z", "DMR-392-view", ("part2",)),
    ("PdDmr392Chr", "DMR-392-held", ()),
    ("PdDmr392Lod", "DMR-392-lod", ("part2",)),
)


def read_obj(path):
    """(mtllib, verts, uvs, normals, faces) with faces as (group, material, corners)."""
    verts, uvs, normals, faces = [], [], [], []
    group = material = ""
    mtllib = ""
    for line in open(path, "r", encoding="utf-8", errors="replace"):
        parts = line.split()
        if not parts:
            continue
        tag = parts[0]
        if tag == "mtllib":
            mtllib = parts[1]
        elif tag == "v":
            verts.append(tuple(parts[1:4]))
        elif tag == "vt":
            uvs.append(tuple(parts[1:3]))
        elif tag == "vn":
            normals.append(tuple(parts[1:4]))
        elif tag == "g":
            group = parts[1]
        elif tag == "usemtl":
            material = parts[1]
        elif tag == "f":
            corners = []
            for corner in parts[1:]:
                fields = (corner.split("/") + ["", "", ""])[:3]
                corners.append(tuple(int(f) if f else 0 for f in fields))
            faces.append((group, material, corners))
    return mtllib, verts, uvs, normals, faces


def write_obj(path, mtllib, verts, uvs, normals, faces):
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(f"mtllib {mtllib}\n")
        for v in verts:
            handle.write("v " + " ".join(v) + "\n")
        for vt in uvs:
            handle.write("vt " + " ".join(vt) + "\n")
        for vn in normals:
            handle.write("vn " + " ".join(vn) + "\n")
        last_group = last_material = object()
        for group, material, corners in faces:
            if group != last_group:
                handle.write(f"g {group}\n")
                last_group = group
            if material != last_material:
                handle.write(f"usemtl {material}\n")
                last_material = material
            handle.write("f " + " ".join(
                "/".join(str(i) if i else "" for i in corner) for corner in corners) + "\n")


def compact(verts, uvs, normals, faces):
    """Drop the faces, then everything only they used, renumbering what is left."""
    used_v = sorted({c[0] for _, _, corners in faces for c in corners if c[0]})
    used_t = sorted({c[1] for _, _, corners in faces for c in corners if c[1]})
    used_n = sorted({c[2] for _, _, corners in faces for c in corners if c[2]})
    map_v = {old: new for new, old in enumerate(used_v, 1)}
    map_t = {old: new for new, old in enumerate(used_t, 1)}
    map_n = {old: new for new, old in enumerate(used_n, 1)}
    new_faces = [(g, m, [(map_v.get(a, 0), map_t.get(b, 0), map_n.get(c, 0))
                         for a, b, c in corners]) for g, m, corners in faces]
    return ([verts[i - 1] for i in used_v], [uvs[i - 1] for i in used_t],
            [normals[i - 1] for i in used_n], new_faces)


def main():
    os.makedirs(PACK, exist_ok=True)
    for name, stem, drop in PARTS:
        src = os.path.join(ROOT, stem + ".obj")
        if not os.path.isfile(src):
            sys.exit(f"make-pack: {src} is missing (run restore-groups.py first)")
        mtllib, verts, uvs, normals, faces = read_obj(src)
        before = len(faces)
        faces = [(g, m, c) for g, m, c in faces if g not in drop]
        verts, uvs, normals, faces = compact(verts, uvs, normals, faces)
        out = os.path.join(PACK, name + ".obj")
        write_obj(out, name + ".mtl", verts, uvs, normals, faces)
        print(f"make-pack: {name}.obj, {len(faces)} faces (was {before}"
              f"{', dropped ' + ', '.join(drop) if drop else ''}), "
              f"{len(verts)} vertices, mtllib {name}.mtl (was {mtllib})")


if __name__ == "__main__":
    main()