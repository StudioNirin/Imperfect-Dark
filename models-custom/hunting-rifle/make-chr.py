#!/usr/bin/env python3
"""Fit the hunting rifle's edited view mesh into its held and LOD spaces.

The pack shipped only the first-person mesh (`PdHuntingRifleZ`): the GE
dump has no held or LOD mesh of its own, so the held alias resolved to
stock `FILE_PCHRSNIPERRIFLE` and a body held the PD sniper in third
person (2026-12-13). The edited view mesh is the scope-less body in G*
axes already, so both missing spaces are fits of it, by
`models-custom/fit-to-pd-dump.py`:

  preset `view`    -> `PchrsniperrifleZ` rest space  -> PdHuntingRifleChr
  preset `viewlod` -> `GsniperlodZ` rest space       -> PdHuntingRifleLod

(the KAR-98's Lod is its view geometry the same way). Run from anywhere,
after a game asset dump exists for the references:

    python3 models-custom/hunting-rifle/make-chr.py
"""

import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(ROOT))
SOURCE = os.path.join(REPO, "model-packs", "hunting-rifle", "xbla", "PdHuntingRifleZ.obj")
FIT = os.path.join(REPO, "models-custom", "fit-to-pd-dump.py")
PACK = os.path.join(REPO, "model-packs", "hunting-rifle", "xbla")
DUMPS = os.path.join(REPO, "build", "model-dumps", "pd-n64")

JOBS = (
    ("view", "PchrsniperrifleZ.obj", "PdHuntingRifleChr.obj"),
    ("viewlod", "GsniperlodZ.obj", "PdHuntingRifleLod.obj"),
)


def main():
    for path, what in ((SOURCE, "the shipped view mesh (run make-pack.py first)"),
                       (FIT, "fit-to-pd-dump.py")):
        if not os.path.isfile(path):
            sys.exit(f"make-chr: missing {what}: {path}")

    for preset, refname, outname in JOBS:
        ref = os.path.join(DUMPS, refname)
        if not os.path.isfile(ref):
            sys.exit(f"make-chr: missing PD reference dump {ref} (run the game's asset dump)")
        out = os.path.join(PACK, outname)
        cmd = [sys.executable, FIT, "--preset", preset, SOURCE, ref, out,
               "--textures", os.path.join(PACK, "textures")]
        print("+", " ".join(cmd))
        result = subprocess.run(cmd)
        if result.returncode != 0:
            sys.exit(f"make-chr: the {preset} fit failed ({result.returncode})")
        print(f"make-chr: wrote {outname} (+ .mtl)")


if __name__ == "__main__":
    main()
