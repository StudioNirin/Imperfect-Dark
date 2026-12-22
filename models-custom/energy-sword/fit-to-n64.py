#!/usr/bin/env python3
"""Fit the edited XBLA knife meshes into the N64 knife spaces, as a pack.

Run from anywhere:

    python3 fit-to-n64.py

The working exports (`Energy-Sword-view.obj` and `Energy-Sword-held.obj`,
from export-edited.py and restore-groups.py) are in the XBLA dump's space.
A pack built straight from them floats in the hand: the XBLA mesh is
skinned and the pack build draws it rigid under the GUNDL node's matrix,
which is not the space the release mesh is authored in. The DB-Shotgun
avoids this by fitting its mesh into the PD (N64) spaces instead, where
the dump added the list node's rest offset and the pack loader takes it
off again, symmetrically. This does the same for the knife.

Each mesh is fitted by one similarity transform: rotate its longest axis
onto the reference's longest axis, its thinnest axis onto the reference's
thinnest axis, scale uniformly by the thinnest sizes (only the blade was
stretched, so a longest-size fit would shrink the grip), and align the
grip end and the other two axes' centres. The two knife meshes share face
order, so the
blade-face set (view faces whose mean x sits past 150, at the guard ring,
so the blue starts at the hilt) is computed once and applied to the held
mesh by face index. Blade
faces get the `energy_blade` material, a bright-blue picture generated
from the stock texture; everything else keeps the stock material.

Outputs `model-packs/energy-sword/n64/` as `PdEnergySwordZ`,
`PdEnergySwordChr` and `PdEnergySwordLod` (the LOD from the view fit, as
the XBLA `GknifelodZ` dump is geometrically identical to `GknifeZ`), with
the pictures under `textures/`. The `n64/` pack is drawn by the pack
loader in both looks, like the DB-Shotgun's.
"""

import os
import shutil
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(ROOT, "..", ".."))
PACK = os.path.join(REPO, "model-packs", "energy-sword", "n64")
TEXTURES = os.path.join(PACK, "textures")

# (pack name, working export, N64 reference dump, forward axis, forward sign)
# Forward is the tip direction: +x for the view, -z for the held mesh, in
# both the XBLA source and the N64 reference.
PARTS = (
    ("PdEnergySwordZ", "Energy-Sword-view", "dumps/GknifeZ-n64.obj", 0, 1),
    ("PdEnergySwordChr", "Energy-Sword-held", "dumps/PchrknifeZ-n64.obj", 2, -1),
    ("PdEnergySwordLod", "Energy-Sword-view", "dumps/GknifeZ-n64.obj", 0, 1),
)

BLADE_AXIS = 0        # the view dump's long axis
# Face-mean x past the guard: the handle runs to x ~120, the guard ring to
# ~150, and the blade cross-section starts there. A face-mean cut paints
# the ring blue too, so the blue starts at the hilt, not halfway up.
BLADE_THRESHOLD = 150.0


def read_lines(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read().splitlines()


def parse_obj(lines):
    """Return (verts, uvs, normals, faces) with faces as (corners, material)."""
    verts, uvs, normals, faces = [], [], [], []
    material = ""
    for line in lines:
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "v":
            verts.append(tuple(float(x) for x in parts[1:4]))
        elif parts[0] == "vt":
            uvs.append(tuple(float(x) for x in parts[1:3]))
        elif parts[0] == "vn":
            normals.append(tuple(float(x) for x in parts[1:4]))
        elif parts[0] == "usemtl":
            material = parts[1]
        elif parts[0] == "f":
            faces.append((tuple(parts[1:]), material))
    return verts, uvs, normals, faces


def bbox(verts):
    lo = tuple(min(v[i] for v in verts) for i in range(3))
    hi = tuple(max(v[i] for v in verts) for i in range(3))
    return lo, hi


def basis(forward, up):
    """3x3 matrix whose columns are right, up and forward (right = up x forward)."""
    def cross(a, b):
        return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])

    def norm(v):
        n = sum(x * x for x in v) ** 0.5
        return tuple(x / n for x in v)

    right = norm(cross(up, forward))
    return (right, norm(up), norm(forward))  # columns


def mat_vec(m, v):
    return tuple(sum(m[c][r] * v[c] for c in range(3)) for r in range(3))


def mat_transpose(m):
    return tuple(tuple(m[c][r] for c in range(3)) for r in range(3))


def mat_mul(a, b):
    return tuple(tuple(sum(a[r][k] * b[k][c] for k in range(3)) for c in range(3)) for r in range(3))


def principal(lo, hi, want):
    sizes = [hi[i] - lo[i] for i in range(3)]
    axis = sorted(range(3), key=lambda i: sizes[i])[want]
    sign = 1 if abs(hi[axis]) > abs(lo[axis]) else -1
    forward = [0.0, 0.0, 0.0]
    forward[axis] = float(sign)
    return axis, tuple(forward)


def fit_transform(src_verts, ref_verts, axis, sign):
    slo, shi = bbox(src_verts)
    rlo, rhi = bbox(ref_verts)
    s_axis = r_axis = axis
    s_forward = [0.0, 0.0, 0.0]
    s_forward[axis] = float(sign)
    r_forward = list(s_forward)
    # Up is the thinnest axis, sign + in both meshes (the y axis).
    s_up = (0.0, 1.0, 0.0)
    r_up = (0.0, 1.0, 0.0)
    rotation = mat_mul(basis(r_forward, r_up), mat_transpose(basis(s_forward, s_up)))
    # Scale by the thinnest axis, not the longest: only the blade was
    # stretched, so a longest-size fit would shrink the grip too. Align the
    # grip end (the long-axis end nearer the origin in the source) with the
    # reference's, and the other two axes by their centres, so the grip
    # lands where the stock knife's grip is.
    thin = 1
    scale = (rhi[thin] - rlo[thin]) / (shi[thin] - slo[thin])
    # Offset in rotated source space: centre the thin and depth axes, and
    # put the source's grip end on the reference's grip end. The grip end
    # is the long-axis end opposite the forward (tip) end.
    s_grip = slo[s_axis] if s_forward[s_axis] > 0 else shi[s_axis]
    r_grip = rlo[r_axis] if r_forward[r_axis] > 0 else rhi[r_axis]
    # A point on the source grip end, rotated, sits at rotated coordinate
    # along the reference long axis; solve the offset from that.
    grip_point = [0.0, 0.0, 0.0]
    grip_point[s_axis] = s_grip
    rotated_grip = mat_vec(rotation, tuple(grip_point))
    offset = [0.0, 0.0, 0.0]
    for i in range(3):
        if i == r_axis:
            offset[i] = r_grip - rotated_grip[i] * scale
        else:
            offset[i] = (rlo[i] + rhi[i]) * 0.5 - mat_vec(rotation, tuple((slo[j] + shi[j]) * 0.5 for j in range(3)))[i] * scale
    return rotation, scale, offset


def blade_faces(verts, faces):
    return {i for i, (corners, _) in enumerate(faces)
            if sum(verts[int(c.split("/")[0]) - 1][BLADE_AXIS] for c in corners) / len(corners) > BLADE_THRESHOLD}


def make_blue_texture(src_png, out_png):
    """Recolour the blade's UV region of the stock texture bright blue.

    The blade's faces use v >= 0.567 of the texture (OBJ v, bottom-up), the
    handle's v <= 0.53. Painting by v band only, keeping the shading
    gradient, so the blade still reads as a blade. The guard's faces span
    both bands and stay on the stock material, so they are not tinted.
    """
    from PIL import Image

    im = Image.open(src_png).convert("RGBA")
    px = im.load()
    w, h = im.size
    for y in range(h):
        v = 1.0 - (y + 0.5) / h
        if v < 0.567:
            continue
        # Feather the cut at the band edge.
        t = min(1.0, max(0.0, (v - 0.567) / 0.03))
        for x in range(w):
            r, g, b, a = px[x, y]
            lum = (r + g + b) / 3.0 / 255.0
            blue = (round(40 + 40 * lum), round(150 + 60 * lum), 255)
            px[x, y] = (round(r * (1 - t) + blue[0] * t),
                        round(g * (1 - t) + blue[1] * t),
                        round(b * (1 - t) + blue[2] * t), a)
    im.save(out_png)


def material_pictures(mtl_lines):
    pairs = []
    current = None
    for line in mtl_lines:
        if line.startswith("newmtl "):
            current = line[7:].strip()
        elif line.startswith("map_Kd ") and current:
            pairs.append((current, os.path.basename(line[7:].strip())))
    return pairs


def main():
    os.makedirs(TEXTURES, exist_ok=True)

    # The blade set comes from the view mesh, whose face order the held
    # mesh shares.
    view_verts, _, _, view_faces = parse_obj(read_lines(os.path.join(ROOT, "Energy-Sword-view.obj")))
    blades = blade_faces(view_verts, view_faces)
    print(f"fit-to-n64: {len(blades)} blade faces of {len(view_faces)}")

    # One blue picture per stock picture, generated once.
    blue_for = {}
    for name, stem, _, _, _ in PARTS:
        if stem in blue_for:
            continue
        for _, picture in material_pictures(read_lines(os.path.join(ROOT, stem + ".mtl"))):
            if picture in blue_for:
                continue
            src = os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture)
            if not os.path.isfile(src):
                sys.exit(f"fit-to-n64: canonical picture {src} is missing")
            blue = picture[:-4] + "_blade.png" if picture.endswith(".png") else picture + "_blade"
            make_blue_texture(src, os.path.join(TEXTURES, blue))
            blue_for[picture] = blue
            print(f"fit-to-n64: {picture} -> {blue}")

    for name, stem, ref, axis, sign in PARTS:
        src_path = os.path.join(ROOT, stem + ".obj")
        if not os.path.isfile(src_path):
            sys.exit(f"fit-to-n64: {src_path} is missing "
                     "(run export-edited.py and restore-groups.py first)")
        verts, uvs, normals, faces = parse_obj(read_lines(src_path))
        ref_verts, _, _, _ = parse_obj(read_lines(os.path.join(ROOT, ref)))
        rotation, scale, offset = fit_transform(verts, ref_verts, axis, sign)
        print(f"fit-to-n64: {name} scale {scale:.4f} offset {[round(x, 1) for x in offset]} from {stem} to {ref}")

        out_obj = os.path.join(PACK, name + ".obj")
        with open(out_obj, "w", encoding="utf-8") as handle:
            handle.write(f"mtllib {name}.mtl\n")
            handle.write("g node0\n")
            for v in verts:
                moved = mat_vec(rotation, v)
                fitted = tuple(moved[i] * scale + offset[i] for i in range(3))
                handle.write("v %.4f %.4f %.4f\n" % fitted)
            for uv in uvs:
                handle.write("vt %.6f %.6f\n" % uv)
            for n in normals:
                handle.write("vn %.6f %.6f %.6f\n" % n)
            last_material = None
            for i, (corners, material) in enumerate(faces):
                wanted = "energy_blade" if i in blades else material
                if wanted != last_material:
                    handle.write(f"usemtl {wanted}\n")
                    last_material = wanted
                handle.write("f " + " ".join(corners) + "\n")

        out_mtl = os.path.join(PACK, name + ".mtl")
        pictures = material_pictures(read_lines(os.path.join(ROOT, stem + ".mtl")))
        with open(out_mtl, "w", encoding="utf-8") as handle:
            handle.write("# Perfect Dark model materials\n")
            for material, picture in pictures:
                handle.write(f"newmtl {material}\nKd 1 1 1\nmap_Kd textures/{picture}\n\n")
                shutil.copyfile(os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture),
                                os.path.join(TEXTURES, picture))
            handle.write("newmtl energy_blade\nKd 1 1 1\n")
            for picture in dict.fromkeys(p for _, p in pictures):
                handle.write(f"map_Kd textures/{blue_for[picture]}\n\n")
        print(f"fit-to-n64: {name}.obj/.mtl, {len(faces)} faces")


if __name__ == "__main__":
    main()
