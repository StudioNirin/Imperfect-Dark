#!/usr/bin/env python3
"""Fit a GoldenEye sniper dump into a Perfect Dark model's rest space, in
dump coordinates (no Blender axis conversion to reason through).

The DB-Shotgun's `fit-to-pd.py` fits a Blender export by bbox in Blender
world space. These sources are GE mesh dumps, whose axes are known exactly
(the GE chr and view dumps are the same mesh: chr = (viewX, -viewZ, viewY),
verified vertex-for-vertex), so the fit is a plain similarity transform in
dump space, the same maths: rotate the source's forward/up/side onto the
reference's, scale by the long-axis extents, align bbox centres.

Presets (source basis -> reference basis, all in dump coordinates):
  gechr    GE prop/chrsniperrifle -> PD PchrsniperrifleZ (held):
           forward -Y -> -X, up +Z -> +Z, side +X -> -Y.
           R*(x,y,z) = (y, -x, z).
  view     a PD-space view mesh (the hunting rifle's edited view export,
           already in G* axes) -> PD PchrsniperrifleZ (held):
           forward +Z -> -X, up +Y -> +Z, side +X -> -Y.
           R*(x,y,z) = (-z, -x, y).
  viewlod  the same view mesh -> PD GsniperlodZ (distant view):
           forward +Z -> +Z, up +Y -> +Y, side +X -> +X (identity).

Output is one `node0` group (the PD chr/lod models' own), faces/UVs/
materials verbatim, normals rotated. The MTL is the source's with its
pictures repointed into the pack's textures/ folder.

Usage:
    python3 fit-to-pd-dump.py --preset gechr SRC REF OUT --textures DIR
"""

import os
import sys

PRESETS = {
    "gechr": lambda x, y, z: (y, -x, z),
    "view": lambda x, y, z: (-z, -x, y),
    "viewlod": lambda x, y, z: (x, y, z),
}


def load_obj(path):
    verts, norms, faces, materials = [], [], [], []
    mtllib = ""
    group = ""
    material = ""
    for line in open(path, encoding="utf-8", errors="replace"):
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "mtllib":
            mtllib = parts[1]
        elif parts[0] == "v":
            verts.append(tuple(float(v) for v in parts[1:4]))
        elif parts[0] == "vn":
            norms.append(tuple(float(v) for v in parts[1:4]))
        elif parts[0] == "g":
            group = parts[1] if len(parts) > 1 else ""
        elif parts[0] == "usemtl":
            material = parts[1]
        elif parts[0] == "f":
            faces.append((group, material, line.rstrip("\n")))
    return mtllib, verts, norms, faces


def bbox(verts):
    lo = [min(v[i] for v in verts) for i in range(3)]
    hi = [max(v[i] for v in verts) for i in range(3)]
    return lo, hi


def main():
    args = sys.argv[1:]
    preset = args[args.index("--preset") + 1] if "--preset" in args else None
    textures = args[args.index("--textures") + 1] if "--textures" in args else None
    rest = [a for a in args if a not in (preset, textures)
            and a not in ("--preset", "--textures")]
    if preset not in PRESETS or len(rest) != 3 or not textures:
        sys.exit("usage: fit-to-pd-dump.py --preset gechr|view|viewlod SRC REF OUT --textures DIR")
    src, ref, out = rest
    rotate = PRESETS[preset]

    _, sverts, snorms, faces = load_obj(src)
    _, rverts, _, _ = load_obj(ref)
    slo, shi = bbox(sverts)
    rlo, rhi = bbox(rverts)
    ssize = [shi[i] - slo[i] for i in range(3)]
    rsize = [rhi[i] - rlo[i] for i in range(3)]

    # Long-axis extents through the preset rotation, for the scale.
    rot_lo = [min(rotate(*v)[i] for v in sverts) for i in range(3)]
    rot_hi = [max(rotate(*v)[i] for v in sverts) for i in range(3)]
    saxis = max(range(3), key=lambda i: rot_hi[i] - rot_lo[i])
    scale = rsize[saxis] / (rot_hi[saxis] - rot_lo[saxis])

    sctr = [(slo[i] + shi[i]) / 2 for i in range(3)]
    rctr = [(rlo[i] + rhi[i]) / 2 for i in range(3)]
    rc = rotate(*[c * scale for c in sctr])
    t = [rctr[i] - rc[i] for i in range(3)]

    def move(v):
        r = rotate(*[c * scale for c in v])
        return tuple(r[i] + t[i] for i in range(3))

    def turn(v):
        r = rotate(*v)
        n = max(1e-12, (r[0] ** 2 + r[1] ** 2 + r[2] ** 2) ** 0.5)
        return tuple(c / n for c in r)

    print(f"fit-to-pd-dump: preset {preset}, scale {scale:.6f}, "
          f"src bbox {[round(x,1) for x in slo]}..{[round(x,1) for x in shi]}, "
          f"ref bbox {[round(x,1) for x in rlo]}..{[round(x,1) for x in rhi]}")

    name = os.path.splitext(os.path.basename(out))[0]
    with open(out, "w") as f:
        f.write(f"mtllib {name}.mtl\n")
        for v in sverts:
            m = move(v)
            f.write("v %.6f %.6f %.6f\n" % m)
        # UV lines ride along verbatim from the source.
        intmp = open(src, encoding="utf-8", errors="replace").read().splitlines()
        for line in intmp:
            if line.startswith("vt "):
                f.write(line + "\n")
        for n in snorms:
            r = turn(n)
            f.write("vn %.6f %.6f %.6f\n" % r)
        f.write("g node0\n")
        last_material = object()
        for group, material, line in faces:
            if material != last_material:
                f.write(f"usemtl {material}\n")
                last_material = material
            f.write(line + "\n")

    # The MTL: source materials, pictures repointed into the pack's folder.
    src_mtl = os.path.splitext(src)[0] + ".mtl"
    mtl_src = open(src_mtl, encoding="utf-8", errors="replace").read().splitlines()
    out_mtl = os.path.splitext(out)[0] + ".mtl"
    named = []
    with open(out_mtl, "w") as f:
        for line in mtl_src:
            if line.startswith("map_Kd ") or line.startswith("map_d "):
                key, _, value = line.partition(" ")
                rel = "textures/" + os.path.basename(value.strip())
                named.append(rel)
                f.write(f"{key} {rel}\n")
            else:
                f.write(line + "\n")
    missing = [r for r in dict.fromkeys(named)
               if not os.path.isfile(os.path.join(os.path.dirname(os.path.abspath(out)), r))]
    if missing:
        sys.exit(f"fit-to-pd-dump: {len(missing)} picture(s) do not resolve in the pack, first {missing[0]}")
    print(f"fit-to-pd-dump: wrote {out} (+ .mtl), {len(sverts)} verts, {len(faces)} faces")


if __name__ == "__main__":
    main()
