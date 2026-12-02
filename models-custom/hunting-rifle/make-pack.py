#!/usr/bin/env python3
"""Write the shipped pack's OBJ from the working export.

Run from anywhere, after export-edited.py and restore-groups.py:

    python3 make-pack.py

The GE sniper mesh is a single part0 group (the scope is part of the body,
not a separate group), so nothing is dropped here - the hunting rifle's
scope-removed edit is a vertex edit inside part0. The pack lands in
model-packs/hunting-rifle/xbla/ as PdHuntingRifleZ, with the PNG under
textures/. The build embeds that folder (tools/modelpack/embed.py), so nothing
is installed and no model pack is selected.
"""

import os
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.abspath(os.path.join(ROOT, "..", "..", "model-packs", "hunting-rifle", "xbla"))

# Pack file name, working export, groups to drop (none: one part0 group).
PARTS = (
    ("PdHuntingRifleZ", "Hunting-Rifle-view", ()),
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


# The GE XBLA mesh is in the GoldenEye file's own units, ~6.4x the PD
# sniper's; the pack path draws rigid meshes at scale 1.0, so the verts are
# scaled down here to the PD sniper's size (the same factor the KAR-98's
# pack uses).
GE_MESH_SCALE = 0.22


def write_obj(path, mtllib, verts, uvs, normals, faces):
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(f"mtllib {mtllib}\n")
        for v in verts:
            handle.write("v %.6f %.6f %.6f\n" % (float(v[0]) * GE_MESH_SCALE,
                                                  float(v[1]) * GE_MESH_SCALE,
                                                  float(v[2]) * GE_MESH_SCALE))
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

        # the pack's MTL: the working export's, with its picture repointed
        # into the pack's own textures/ folder
        import shutil
        src_mtl = os.path.join(ROOT, stem + ".mtl")
        if not os.path.isfile(src_mtl):
            sys.exit(f"make-pack: {src_mtl} is missing (run restore-groups.py first)")
        mtl = open(src_mtl, "r", encoding="utf-8").read()
        pictures = [line.split()[-1].split("/")[-1]
                    for line in mtl.splitlines() if line.startswith("map_Kd ")]
        texdir = os.path.join(PACK, "textures")
        os.makedirs(texdir, exist_ok=True)
        for picture in pictures:
            src_png = os.path.abspath(os.path.join(ROOT, "..", "..", "build",
                                                   "texture-dumps", "ge-xbla", "new", "gun",
                                                   "sniperrifle", picture))
            if not os.path.isfile(src_png):
                sys.exit(f"make-pack: missing picture {src_png}")
            shutil.copy(src_png, os.path.join(texdir, picture))
        lines = []
        for line in mtl.splitlines():
            if line.startswith("map_Kd "):
                lines.append("map_Kd textures/" + line.split()[-1].split("/")[-1])
            elif line.startswith("map_d "):
                lines.append("map_d textures/" + line.split()[-1].split("/")[-1])
            else:
                lines.append(line)
        mtl_path = os.path.join(PACK, name + ".mtl")
        with open(mtl_path, "w", encoding="utf-8") as handle:
            handle.write("\n".join(lines) + "\n")
        print(f"make-pack: {len(pictures)} picture(s) copied into textures/")


if __name__ == "__main__":
    main()