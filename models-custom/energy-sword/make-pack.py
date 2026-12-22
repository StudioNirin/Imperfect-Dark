#!/usr/bin/env python3
"""Write the shipped Energy Sword pack from the working exports.

Run from anywhere, after export-edited.py and restore-groups.py:

    python3 make-pack.py

The pack lands in `model-packs/energy-sword/xbla/` as `PdEnergySwordZ`,
`PdEnergySwordChr` and `PdEnergySwordLod`. The LOD is the view export again:
the XBLA `GknifelodZ` dump is geometrically identical to `GknifeZ`, so there
is no separate LOD edit to pack. No group is dropped: the knife mesh is a
single `part0`, and `gunviscmds_knife` only hides the left hand.

Unlike the DMR-392's make-pack.py, this one also writes the MTLs and copies
the pictures: the working MTLs point at the canonical set under
`build/texture-dumps/pd-xbla/`, and a pack must be self-contained, with
`map_Kd textures/<name>.png`. The pictures are copied, not re-encoded, so
the bytes in the pack are the bytes the dump used. The view and held meshes
name the same picture bytes under two record names, `xbla_154d` and
`xbla_0fa7`, and each pack MTL keeps the record name its working export
used.
"""

import os
import shutil
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(ROOT, "..", ".."))
PACK = os.path.join(REPO, "model-packs", "energy-sword", "xbla")
TEXTURES = os.path.join(PACK, "textures")

# Pack file name, working export stem. The LOD reuses the view export.
PARTS = (
    ("PdEnergySwordZ", "Energy-Sword-view"),
    ("PdEnergySwordChr", "Energy-Sword-held"),
    ("PdEnergySwordLod", "Energy-Sword-view"),
)


def read_lines(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read().splitlines()


def main():
    os.makedirs(TEXTURES, exist_ok=True)
    for name, stem in PARTS:
        src_obj = os.path.join(ROOT, stem + ".obj")
        src_mtl = os.path.join(ROOT, stem + ".mtl")
        if not os.path.isfile(src_obj) or not os.path.isfile(src_mtl):
            sys.exit(f"make-pack: {stem} is missing "
                     "(run export-edited.py and restore-groups.py first)")

        out_obj = os.path.join(PACK, name + ".obj")
        lines = read_lines(src_obj)
        if not any(line.startswith("f ") for line in lines):
            sys.exit(f"make-pack: no faces in {src_obj}")
        if not any(line.startswith("g part0") for line in lines):
            sys.exit(f"make-pack: {src_obj} has no 'g part0' group; "
                     "restore-groups.py did not put the dump's group back")
        with open(out_obj, "w", encoding="utf-8") as handle:
            handle.write(f"mtllib {name}.mtl\n")
            for line in lines:
                if not line.startswith("mtllib "):
                    handle.write(line + "\n")

        # MTL: keep the material names, repoint the pictures at the pack's
        # own copies, and copy each picture from the canonical set.
        out_mtl = os.path.join(PACK, name + ".mtl")
        with open(out_mtl, "w", encoding="utf-8") as handle:
            for line in read_lines(src_mtl):
                if line.startswith("map_Kd "):
                    picture = os.path.basename(line[7:].strip())
                    src = os.path.join(REPO, "build", "texture-dumps",
                                       "pd-xbla", picture)
                    if not os.path.isfile(src):
                        sys.exit(f"make-pack: canonical picture {src} is missing; "
                                 "the dump MTL no longer resolves")
                    shutil.copyfile(src, os.path.join(TEXTURES, picture))
                    handle.write(f"map_Kd textures/{picture}\n")
                else:
                    handle.write(line + "\n")
        print(f"make-pack: {name}.obj/.mtl from {stem}")


if __name__ == "__main__":
    main()
