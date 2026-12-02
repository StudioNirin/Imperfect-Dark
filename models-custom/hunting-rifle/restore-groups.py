#!/usr/bin/env python3
"""Put a dumped model's groups and materials back after a Blender edit.

Blender's OBJ round trip keeps the geometry but drops the ``g partN`` lines and
renames or reorders the ``usemtl`` lines. In a Perfect Dark XBLA mesh those
groups are the model's parts and the game indexes the group table by number,
so a re-imported mesh has to keep the dump's group boundaries and material
names even if the vertices changed.

What is copied from the dump: the group and material of every face, by face
index, and the material names and picture names in the MTL. What is taken from
the Blender export: the v/vt/vn/f lines, so vertex edits survive. This needs
the same face count as the dump; moving vertices is fine, changing topology
is not (work out the new group boundaries by hand in that case).

Usage (from this folder):
    python3 restore-groups.py work/DMR-392-view-raw.obj --original "$PWD/dumps/GsniperrifleZ.obj" \
            --mtl "$PWD/dumps/GsniperrifleZ.mtl" --out DMR-392-view

The MTL paths are written relative to the output MTL and point at the one
canonical set of PNGs under build/texture-dumps/pd-xbla/, which --textures can
repoint elsewhere - the pack's copies, for instance. Every path is checked
at the end: an MTL with a broken picture path loads untextured and says nothing.
"""

import argparse
import os
import sys


def read_lines(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read().splitlines()


def face_structure(lines):
    """One (group, material) pair per face, in face order."""
    group = None
    material = None
    result = []
    for line in lines:
        if line.startswith("g "):
            group = line[2:].strip()
        elif line.startswith("usemtl "):
            material = line[7:].strip()
        elif line.startswith("f "):
            result.append((group, material))
    return result


def geometry(lines):
    return [line for line in lines
            if line.startswith(("v ", "vt ", "vn ", "f "))]


def material_pictures(lines):
    """(material name, picture filename) pairs from a dump MTL."""
    pairs = []
    current = None
    for line in lines:
        if line.startswith("newmtl "):
            current = line[7:].strip()
        elif line.startswith("map_Kd ") and current:
            pairs.append((current, os.path.basename(line[7:].strip())))
    return pairs


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("input", help="OBJ exported from Blender")
    parser.add_argument("--original", required=True,
                        help="dumped OBJ to take the group and material boundaries from")
    parser.add_argument("--mtl", help="dumped MTL (default: the original's .mtl)")
    parser.add_argument("--textures", default="../../build/texture-dumps/pd-xbla",
                        help="folder holding the canonical picture PNGs")
    parser.add_argument("--out", help="output prefix (default: <input stem>-game)")
    args = parser.parse_args()

    def local(path):
        if os.path.isabs(path):
            return path
        beside = os.path.join(os.path.dirname(os.path.abspath(args.input)), path)
        return beside if os.path.exists(beside) else os.path.abspath(path)

    original_path = local(args.original)
    mtl_path = args.mtl or os.path.splitext(original_path)[0] + ".mtl"
    mtl_path = local(mtl_path)
    structure = face_structure(read_lines(original_path))
    geo = geometry(read_lines(local(args.input)))

    faces = [line for line in geo if line.startswith("f ")]
    if len(faces) != len(structure):
        sys.exit(f"restore-groups: {len(faces)} faces in the export, "
                 f"{len(structure)} in the dump; topology changes need manual group boundaries")

    prefix = args.out or os.path.splitext(os.path.basename(args.input))[0] + "-game"
    out_obj = prefix + ".obj"
    out_mtl = prefix + ".mtl"
    texdir = os.path.abspath(local(args.textures))

    lines = [f"mtllib {os.path.basename(out_mtl)}"]
    lastgroup = object()
    lastmaterial = object()
    structure_iter = iter(structure)
    for line in geo:
        if line.startswith("f "):
            group, material = next(structure_iter)
            if group != lastgroup:
                lines.append(f"g {group}")
                lastgroup = group
            if material != lastmaterial:
                lines.append(f"usemtl {material}")
                lastmaterial = material
        lines.append(line)

    with open(out_obj, "w", encoding="utf-8") as handle:
        handle.write("\n".join(lines) + "\n")

    pictures = material_pictures(read_lines(mtl_path))
    canon = {name for name, _ in pictures}
    with open(out_mtl, "w", encoding="utf-8") as handle:
        handle.write("# Perfect Dark model materials\n")
        for name, picture in pictures:
            path = os.path.relpath(os.path.join(texdir, picture),
                                   os.path.dirname(os.path.abspath(out_mtl)))
            handle.write(f"newmtl {name}\nKd 1 1 1\nmap_Kd {path}\n\n")

    unresolved = []
    for _, picture in pictures:
        if not os.path.isfile(os.path.join(texdir, picture)):
            unresolved.append(picture)
    if unresolved:
        sys.exit("restore-groups: missing pictures: " + ", ".join(unresolved))
    print(f"restore-groups: {out_obj}, {out_mtl}, {len(faces)} faces, {len(canon)} materials")


if __name__ == "__main__":
    main()
