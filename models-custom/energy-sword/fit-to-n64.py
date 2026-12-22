#!/usr/bin/env python3
"""Fit the edited XBLA knife meshes into the N64 knife spaces, as a pack.

Run from anywhere, with Python 3 and Pillow installed:

    python3 fit-to-n64.py

The working exports (`Energy-Sword-view.obj` and `Energy-Sword-held.obj`,
from export-edited.py and restore-groups.py) are in the XBLA dump's space.
A pack built straight from them floats in the hand: the XBLA mesh is
skinned and the pack build draws it rigid under the GUNDL node's matrix,
which is not the space the release mesh is authored in. The DB-Shotgun
avoids this by fitting its mesh into the PD (N64) spaces instead, where
the dump added the list node's rest offset and the pack loader takes it
off again, symmetrically. This does the same for the knife.

The transform is derived once from the pristine XBLA and N64 dumps, not
from the edited exports. Rotating the longest axis onto the reference's
longest axis and the thinnest axis onto the reference's thinnest axis,
scaling uniformly by the thinnest sizes, and aligning the grip end and the
other two axes' centres keeps the grip where the stock knife's grip is,
even when the blade is stretched. The two knife meshes share face order,
so the blade-face set is computed from the pristine view dump: faces whose
mean x sits past 150, at the guard ring, so the blue starts at the hilt.
The same face indices are applied to the held mesh and the LOD. Blade
faces get the `energy_blade` material, whose picture is the stock picture
recoloured bright blue while preserving its luminance shading. Everything
else keeps the stock material.

Outputs `model-packs/energy-sword/n64/` as `PdEnergySwordZ`,
`PdEnergySwordChr` and `PdEnergySwordLod`, with the pictures under
`textures/`. The LOD uses the N64 LOD reference because its alias hosts
`FILE_GKNIFELOD`, even though the XBLA LOD dump is geometrically
identical to the view dump. The `n64/` pack is drawn by the pack loader in
both looks, like the DB-Shotgun's.
"""

import os
import shutil
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(ROOT, "..", ".."))
PACK = os.path.join(REPO, "model-packs", "energy-sword", "n64")
TEXTURES = os.path.join(PACK, "textures")

# (pack name, working export, pristine XBLA source, N64 reference, forward axis, forward sign)
# Forward is the tip direction: +x for the view, -z for the held mesh, in
# both the XBLA source and the N64 reference.
PARTS = (
    ("PdEnergySwordZ", "Energy-Sword-view", "dumps/GknifeZ.obj", "dumps/GknifeZ-n64.obj", 0, 1),
    ("PdEnergySwordChr", "Energy-Sword-held", "dumps/PchrknifeZ.obj", "dumps/PchrknifeZ-n64.obj", 2, -1),
    ("PdEnergySwordLod", "Energy-Sword-view", "dumps/GknifelodZ.obj", "dumps/GknifelodZ-n64.obj", 0, 1),
)

BLADE_AXIS = 0        # the pristine view dump's long axis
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


def fit_transform(src_verts, ref_verts, axis, sign):
    slo, shi = bbox(src_verts)
    rlo, rhi = bbox(ref_verts)
    s_forward = [0.0, 0.0, 0.0]
    s_forward[axis] = float(sign)
    r_forward = list(s_forward)
    # Up is the thinnest axis, sign + in both meshes (the y axis).
    s_up = (0.0, 1.0, 0.0)
    r_up = (0.0, 1.0, 0.0)
    rotation = mat_mul(basis(r_forward, r_up), mat_transpose(basis(s_forward, s_up)))
    # Scale by the thinnest axis, not the longest: only the blade was
    # stretched, so a longest-size fit would shrink the grip too.
    thin = 1
    scale = (rhi[thin] - rlo[thin]) / (shi[thin] - slo[thin])
    # Align the grip end (the long-axis end opposite the forward/tip end)
    # with the reference's, and the other two axes by their centres.
    s_grip = slo[axis] if s_forward[axis] > 0 else shi[axis]
    r_grip = rlo[axis] if r_forward[axis] > 0 else rhi[axis]
    grip_point = [0.0, 0.0, 0.0]
    grip_point[axis] = s_grip
    rotated_grip = mat_vec(rotation, tuple(grip_point))
    rotated_centre = mat_vec(rotation, tuple((slo[j] + shi[j]) * 0.5 for j in range(3)))
    offset = [0.0, 0.0, 0.0]
    for i in range(3):
        if i == axis:
            offset[i] = r_grip - rotated_grip[i] * scale
        else:
            offset[i] = (rlo[i] + rhi[i]) * 0.5 - rotated_centre[i] * scale
    return rotation, scale, offset


def blade_faces(verts, faces):
    return {i for i, (corners, _) in enumerate(faces)
            if sum(verts[int(c.split("/")[0]) - 1][BLADE_AXIS] for c in corners) / len(corners) > BLADE_THRESHOLD}


def make_blue_texture(src_png, out_png):
    """Recolour the whole stock picture bright blue, preserving shading.

    The material split selects the blade faces, so the picture does not
    need to know which UV band they use. Luminance is kept as a blue
    ramp, and alpha is preserved.
    """
    from PIL import Image

    im = Image.open(src_png).convert("RGBA")
    px = im.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            lum = (r + g + b) / 3.0 / 255.0
            px[x, y] = (round(40 + 40 * lum), round(150 + 60 * lum), 255, a)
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

    # The blade set and every transform come from the pristine dumps, so
    # editing the working exports cannot move the cut or the grip fit.
    pristine_view_verts, _, _, pristine_view_faces = parse_obj(read_lines(os.path.join(ROOT, "dumps/GknifeZ.obj")))
    blades = blade_faces(pristine_view_verts, pristine_view_faces)
    print(f"fit-to-n64: {len(blades)} blade faces of {len(pristine_view_faces)}")

    transforms = {}
    source_vertex_counts = {}
    source_face_signatures = {}
    for name, stem, source, ref, axis, sign in PARTS:
        source_verts, _, _, source_faces = parse_obj(read_lines(os.path.join(ROOT, source)))
        ref_verts, _, _, _ = parse_obj(read_lines(os.path.join(ROOT, ref)))
        source_vertex_counts[name] = len(source_verts)
        source_face_signatures[name] = [tuple(int(c.split("/")[0]) for c in corners)
                                        for corners, _ in source_faces]
        transforms[name] = fit_transform(source_verts, ref_verts, axis, sign)

    if source_face_signatures["PdEnergySwordZ"] != source_face_signatures["PdEnergySwordChr"]:
        sys.exit("fit-to-n64: view and held meshes have different face order; "
                 "the shared blade-face indices would be wrong")

    # One blue picture per stock picture, generated once.
    blue_for = {}
    for name, stem, source, ref, axis, sign in PARTS:
        pictures = material_pictures(read_lines(os.path.join(ROOT, stem + ".mtl")))
        if len(pictures) != 1:
            sys.exit(f"fit-to-n64: {stem}.mtl must have exactly one picture for the blade material")
        _, picture = pictures[0]
        if picture in blue_for:
            continue
        src = os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture)
        if not os.path.isfile(src):
            sys.exit(f"fit-to-n64: canonical picture {src} is missing")
        blue = picture[:-4] + "_blade.png" if picture.endswith(".png") else picture + "_blade"
        make_blue_texture(src, os.path.join(TEXTURES, blue))
        blue_for[picture] = blue
        print(f"fit-to-n64: {picture} -> {blue}")

    for name, stem, source, ref, axis, sign in PARTS:
        src_path = os.path.join(ROOT, stem + ".obj")
        if not os.path.isfile(src_path):
            sys.exit(f"fit-to-n64: {src_path} is missing "
                     "(run export-edited.py and restore-groups.py first)")
        verts, uvs, normals, faces = parse_obj(read_lines(src_path))
        face_signature = [tuple(int(c.split("/")[0]) for c in corners)
                          for corners, _ in faces]
        if len(verts) != source_vertex_counts[name] or face_signature != source_face_signatures[name]:
            sys.exit(f"fit-to-n64: {stem}.obj changed vertex or face order; "
                     "keep the dump's topology and face order")
        rotation, scale, offset = transforms[name]
        print(f"fit-to-n64: {name} scale {scale:.4f} offset {[round(x, 1) for x in offset]} from {source} to {ref}")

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
            handle.write(f"map_Kd textures/{blue_for[pictures[0][1]]}\n\n")
        print(f"fit-to-n64: {name}.obj/.mtl, {len(faces)} faces")


if __name__ == "__main__":
    main()
