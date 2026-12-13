#!/usr/bin/env python3
"""Fit the GoldenEye held sniper mesh into Perfect Dark's chr rest space.

The KAR-98's first-person mesh is GE's `gun/sniperrifle`; its held/floor
mesh is GE's `prop/chrsniperrifle` (in `dumps/`, a snapshot of the game's
asset dump) fitted into `PchrsniperrifleZ`'s rest space by
`models-custom/fit-to-pd-dump.py` (preset `gechr`: the GE chr dump is the
GE view dump with axes permuted (x, -z, y), verified vertex-for-vertex, so
its forward is -Y, up +Z, side +X).

Run from anywhere, after a game asset dump exists for the reference:

    python3 models-custom/kar98/make-pack.py

Writes `model-packs/kar98/xbla/PdKar98Chr.obj/.mtl`, replacing the PD
mesh dump that shipped there until 2026-12-13 (a verbatim
`PchrsniperrifleZ` dump, so a body held the stock PD sniper in third
person while the first-person hand held the GE one).
"""

import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(ROOT))
SOURCE = os.path.join(ROOT, "dumps", "chrsniperrifle.obj")
REF = os.path.join(REPO, "build", "model-dumps", "pd-n64", "PchrsniperrifleZ.obj")
FIT = os.path.join(REPO, "models-custom", "fit-to-pd-dump.py")
PACK = os.path.join(REPO, "model-packs", "kar98", "xbla")
OUT = os.path.join(PACK, "PdKar98Chr.obj")


def main():
    for path, what in ((SOURCE, "GE chr source (dumps/chrsniperrifle.obj)"),
                       (REF, "PD chr reference dump (run the game's asset dump)"),
                       (FIT, "fit-to-pd-dump.py")):
        if not os.path.isfile(path):
            sys.exit(f"make-pack: missing {what}: {path}")

    cmd = [sys.executable, FIT, "--preset", "gechr", SOURCE, REF, OUT,
           "--textures", os.path.join(PACK, "textures")]
    print("+", " ".join(cmd))
    result = subprocess.run(cmd)
    if result.returncode != 0:
        sys.exit(f"make-pack: the fit failed ({result.returncode})")
    print(f"make-pack: wrote {OUT} (+ .mtl)")


if __name__ == "__main__":
    main()
